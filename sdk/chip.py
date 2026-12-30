#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
"""Runs IC10 text for runtime.c: the emulator from tests/ with its device access
sent over stdin and stdout. Started by the simulator, not by hand."""
import os
import re
import sys
import zlib

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)),
                                "..", "tests"))
from ic10emu import Chip, Fault

LINES_PER_TICK = 128
chip = None


def read_line():
    """The next line that is not about the stack. The simulator asks for cells
    when this or another chip reads the stack, so also within a tick."""
    while True:
        line = sys.stdin.readline()
        if not line.startswith("cell "):
            return line
        _, address, *value = line.split()
        try:
            cell = chip.cell(float.fromhex(address))
            if value:
                chip.stack[cell] = float.fromhex(value[0])
            print(chip.stack[cell].hex(), flush=True)
        except (Fault, ValueError, OverflowError) as e:
            print(f"! {e}", flush=True)

TOKEN = re.compile(r'HASH\("[^"]*"\)|#.*|[^\s#]+')


def ask(*words):
    print(*[w.hex() if isinstance(w, float) else w for w in words], flush=True)
    answer = read_line()
    if not answer:
        sys.exit()
    if answer.startswith("! "):
        raise Fault(answer[2:].strip())
    return float.fromhex(answer.strip())


class SimChip(Chip):
    def __init__(self, text):
        super().__init__("")
        self.lines = [[t for t in TOKEN.findall(l) if t[0] != "#"]
                      for l in text.splitlines()]

    def val(self, name):
        if name.startswith('HASH("'):
            crc = zlib.crc32(name[6:-2].encode())
            return float(crc - 2**32 if crc >> 31 else crc)
        return super().val(name)

    def device(self, name):
        """A port, with the number of dr0 filled in, or a ReferenceId."""
        if name[0] != "d":
            return self.val(name)
        number = re.fullmatch(r"d(r+\d+)", name)
        return f"d{self.val(number[1]):g}" if number else name

    def type(self, name):
        """A logic type: its name or, from a register, its number."""
        register = re.fullmatch(r"r+\d+", name)
        return f"{self.val(name):g}" if register else name

    def step(self):
        """Like Chip.step, but sleep returns its time in seconds."""
        if not 0 <= self.pc < len(self.lines):
            raise Fault(f"ran past the end: line {self.pc}")
        line = self.lines[self.pc]
        if not line:
            self.pc += 1
            return None
        op, *a = line
        v, dev, ty = self.val, self.device, self.type
        ops = {
            "l": (3, lambda: ask("get", dev(a[1]), "-", ty(a[2]))),
            "ls": (4, lambda: ask("get", dev(a[1]), v(a[2]), a[3])),
            "s": (3, lambda: ask("set", dev(a[0]), "-", ty(a[1]), v(a[2]))),
            "ss": (4, lambda: ask("set", dev(a[0]), v(a[1]), a[2], v(a[3]))),
            "sdse": (2, lambda: ask("connected", dev(a[1]))),
            "sdns": (2, lambda: 1 - ask("connected", dev(a[1]))),
            "bdse": (2, lambda: ask("connected", dev(a[0]))),
            "bdns": (2, lambda: 1 - ask("connected", dev(a[0]))),
            "lb": (4, lambda: ask("batchget", v(a[1]), "-", "-", a[2], a[3])),
            "lbn": (5, lambda: ask("batchget", v(a[1]), v(a[2]), "-", a[3],
                                   a[4])),
            "lbs": (5, lambda: ask("batchget", v(a[1]), "-", v(a[2]), a[3],
                                   a[4])),
            "sb": (3, lambda: ask("batchset", v(a[0]), "-", a[1], v(a[2]))),
            "sbn": (4, lambda: ask("batchset", v(a[0]), v(a[1]), a[2],
                                   v(a[3]))),
            "get": (3, lambda: self.stack[self.cell(v(a[2]))]
                    if a[1] == "db" else ask("stack", dev(a[1]), v(a[2]))),
            "getd": (3, lambda: ask("stack", v(a[1]), v(a[2]))),
            "put": (3, lambda: ask("stack", dev(a[0]), v(a[1]), v(a[2]))),
            "putd": (3, lambda: ask("stack", v(a[0]), v(a[1]), v(a[2]))),
            "rand": (1, lambda: ask("rand")),
            "sleep": (1, lambda: v(a[0])),
        }
        if op not in ops:
            return super().step()
        count, run = ops[op]
        if len(a) != count:
            raise Fault(f"{op} takes {count} operands")
        self.pc += 1
        self.steps += 1
        result = run()
        if op == "sleep":
            return result
        if op in ("bdse", "bdns"):
            if result:
                self.pc = int(v(a[1]))
        elif op not in ("s", "ss", "sb", "sbn", "put", "putd"):
            self.regs[self.reg(a[0])] = float(result)
        return None

    def tick(self):
        """Returns the message that ends the turn."""
        for lines in range(1, LINES_PER_TICK + 1):
            pc = self.pc
            try:
                result = self.step()
            except Fault as e:
                text = " ".join(self.lines[pc]) if pc < len(self.lines) else ""
                return f"fault line {pc} `{text}`: {e}"
            if result == "yield":
                return f"yield {lines}"
            if result is not None:
                return f"sleep {lines} {result.hex()}"
        return f"limit {LINES_PER_TICK}"


def problem(text):
    """Why the game's editor would not take the program."""
    lines = text.splitlines()
    size = sum(len(l.encode()) + 2 for l in lines) - 2
    if len(lines) > 128:
        return f"the program has {len(lines)} lines, the chip takes 128"
    if size > 4096:
        return f"the program has {size} bytes, the chip takes 4096"
    for i, l in enumerate(lines):
        if len(l) > 90:
            return f"line {i} has {len(l)} characters, the chip takes 90"
    return None


def main():
    global chip
    try:
        with open(sys.argv[1]) as f:
            text = f.read()
        bad = problem(text)
    except OSError as e:
        text, bad = "", str(e)
    chip = SimChip(text)
    while read_line():
        print(f"fault {bad}" if bad else chip.tick(), flush=True)


if __name__ == "__main__":
    main()
