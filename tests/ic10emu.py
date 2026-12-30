#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
"""A small IC10 emulator for testing compiler output.

Covers what the compiler emits plus basic device access. Unknown instructions
are errors. Bit operations follow https://github.com/Ryex/ic10emu: operands are
taken modulo 2^53, `srl` looks at 54 bits.
"""
import math
import struct
import sys

INF = math.inf
NAN = math.nan


class Fault(Exception):
    pass


def to_long(x):
    if x != x or abs(x) == INF:
        return 0
    return int(math.fmod(x, 2.0**53))


def from_long(v):
    v &= (1 << 54) - 1
    if v >> 53:
        v -= 1 << 54
    return float(v)


def div(a, b):
    if b == 0:
        if a == 0 or a != a:
            return NAN
        return math.copysign(INF, a) * math.copysign(1.0, b)
    if abs(a) == INF and abs(b) == INF:
        return NAN
    return a / b


def mod(a, b):
    if a != a or b != b or b == 0 or abs(a) == INF:
        return NAN
    if abs(b) == INF:
        return a
    r = math.fmod(a, b)
    return r + b if r < 0 else r


def power(a, b):
    try:
        return math.pow(a, b)
    except OverflowError:
        return INF
    except ValueError:
        return NAN if a else INF


def guarded(f):
    def g(x):
        try:
            return f(x)
        except OverflowError:
            return INF
        except ValueError:
            return NAN
    return g


def rounding(f):
    return lambda x: x if x != x or abs(x) == INF else math.copysign(float(f(x)), x)


def log(x):
    return -INF if x == 0 else math.log(x)


BINARY = {
    "add": lambda a, b: a + b,
    "sub": lambda a, b: a - b,
    "mul": lambda a, b: a * b,
    "div": div,
    "mod": mod,
    "pow": power,
    "atan2": math.atan2,
    "min": lambda a, b: NAN if a != a or b != b else min(a, b),
    "max": lambda a, b: NAN if a != a or b != b else max(a, b),
    "and": lambda a, b: from_long(to_long(a) & to_long(b)),
    "or": lambda a, b: from_long(to_long(a) | to_long(b)),
    "xor": lambda a, b: from_long(to_long(a) ^ to_long(b)),
    "nor": lambda a, b: from_long(~(to_long(a) | to_long(b))),
    "sll": lambda a, b: from_long(to_long(a) << int(b)),
    "sra": lambda a, b: from_long(to_long(a) >> int(b)),
    "srl": lambda a, b: from_long((to_long(a) & ((1 << 54) - 1)) >> int(b)),
}
UNARY = {
    "move": lambda a: a,
    "abs": abs,
    "sqrt": guarded(math.sqrt),
    "exp": guarded(math.exp),
    "log": guarded(log),
    "floor": rounding(math.floor),
    "ceil": rounding(math.ceil),
    "round": rounding(round),
    "trunc": rounding(math.trunc),
    "sin": guarded(math.sin),
    "cos": guarded(math.cos),
    "tan": guarded(math.tan),
    "asin": guarded(math.asin),
    "acos": guarded(math.acos),
    "atan": math.atan,
    "not": lambda a: from_long(~to_long(a)),
    "snan": lambda a: float(a != a),
    "snanz": lambda a: float(a == a),
}
COMPARE = {
    "eq": lambda a, b: a == b,
    "ne": lambda a, b: a != b,
    "lt": lambda a, b: a < b,
    "le": lambda a, b: a <= b,
    "gt": lambda a, b: a > b,
    "ge": lambda a, b: a >= b,
}


class Chip:
    """`devices` maps a port to {logic type: value}. Every write is also
    appended to `log` as (port, type, value)."""

    def __init__(self, text, devices=None, garbage=True):
        self.lines = [l.split("#")[0].split() for l in text.splitlines()]
        self.devices = devices or {}
        # Registers and stack survive a restart, so nothing may rely on zeros.
        self.regs = [12345.678 if garbage else 0.0] * 18
        self.stack = [-98765.4321 if garbage else 0.0] * 512
        self.pc = 0
        self.steps = 0
        self.log = []

    def reg(self, name):
        if name == "sp":
            return 16
        if name == "ra":
            return 17
        if name[0] == "r" and name[1:].isdigit() and int(name[1:]) < 16:
            return int(name[1:])
        raise Fault(f"not a register: {name}")

    def val(self, name):
        if name == "pinf":
            return INF
        if name == "ninf":
            return -INF
        if name[0] in "rs":
            return self.regs[self.reg(name)]
        if any(c not in "-0123456789." for c in name):
            raise Fault(f"not a number: {name}")
        return float(name)

    def cell(self, x):
        if x != int(x) or not 0 <= x < 512:
            raise Fault(f"stack address {x}")
        return int(x)

    def step(self):
        """Runs one line. Returns "yield" when the chip gives up the tick."""
        if not 0 <= self.pc < len(self.lines):
            raise Fault(f"ran past the end: line {self.pc}")
        op, *a = self.lines[self.pc]
        self.pc += 1
        self.steps += 1
        r, v = self.regs, self.val

        def expect(n):
            if len(a) != n:
                raise Fault(f"{op} takes {n} operands")

        if op in BINARY:
            expect(3)
            r[self.reg(a[0])] = float(BINARY[op](v(a[1]), v(a[2])))
        elif op in UNARY:
            expect(2)
            r[self.reg(a[0])] = float(UNARY[op](v(a[1])))
        elif op == "select":
            expect(4)
            r[self.reg(a[0])] = v(a[2]) if v(a[1]) != 0 else v(a[3])
        elif op == "clamp":
            expect(4)
            x, low, high = v(a[1]), v(a[2]), v(a[3])
            if not low <= high:
                raise Fault("the limits of clamp are in the wrong order")
            r[self.reg(a[0])] = low if x < low else high if x > high else x
        elif op[0] == "s" and op[1:] in COMPARE:
            expect(3)
            r[self.reg(a[0])] = float(COMPARE[op[1:]](v(a[1]), v(a[2])))
        elif op == "j":
            expect(1)
            self.pc = int(v(a[0]))
        elif op == "jal":
            expect(1)
            r[17], self.pc = float(self.pc), int(v(a[0]))
        elif op == "bnan":
            expect(2)
            if v(a[0]) != v(a[0]):
                self.pc = int(v(a[1]))
        elif op[0] == "b" and op[1:] in COMPARE:
            expect(3)
            if COMPARE[op[1:]](v(a[0]), v(a[1])):
                self.pc = int(v(a[2]))
        elif op[0] == "b" and op[-1] == "z" and op[1:-1] in COMPARE:
            expect(2)
            if COMPARE[op[1:-1]](v(a[0]), 0):
                self.pc = int(v(a[1]))
        elif op == "get":
            expect(3)
            if a[1] != "db":
                raise Fault("get from another device")
            r[self.reg(a[0])] = self.stack[self.cell(v(a[2]))]
        elif op == "poke":
            expect(2)
            self.stack[self.cell(v(a[0]))] = v(a[1])
        elif op == "push":
            expect(1)
            self.stack[self.cell(r[16])] = v(a[0])
            r[16] += 1
        elif op == "pop":
            expect(1)
            r[16] -= 1
            r[self.reg(a[0])] = self.stack[self.cell(r[16])]
        elif op == "clr":
            expect(1)
            self.stack = [0.0] * 512
        elif op == "l":
            expect(3)
            try:
                r[self.reg(a[0])] = float(self.devices[a[1]][a[2]])
            except KeyError:
                raise Fault(f"cannot read {a[1]} {a[2]}")
        elif op == "s":
            expect(3)
            self.log.append((a[0], a[1], v(a[2])))
            self.devices.setdefault(a[0], {})[a[1]] = v(a[2])
        elif op == "yield":
            expect(0)
            return "yield"
        elif op == "sleep":
            expect(1)
            return "yield"
        else:
            raise Fault(f"unknown instruction {op}")
        return None

    def finished(self):
        """True on the idle loop that ends main: `yield` and a jump to it."""
        return (self.lines[self.pc] == ["yield"]
                and self.pc + 1 < len(self.lines)
                and self.lines[self.pc + 1] == ["j", str(self.pc)])

    def run(self, limit=1_000_000):
        """Runs until main returns."""
        try:
            while not (self.pc < len(self.lines) and self.finished()):
                self.step()
                if self.steps > limit:
                    raise Fault("too many steps")
        except Fault as e:
            text = " ".join(self.lines[self.pc - 1]) if self.pc else ""
            raise Fault(f"line {self.pc - 1} `{text}`: {e}") from None
        return self.log

    def tick(self):
        """Runs until the next yield, at most 128 lines."""
        for _ in range(128):
            if self.step():
                return


if __name__ == "__main__":
    chip = Chip(open(sys.argv[1]).read())
    for port, kind, value in chip.run():
        print(port, kind, value)
