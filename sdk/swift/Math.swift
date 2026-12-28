// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Mathematics that is one instruction on the chip. Angles are in radians. The
// standard library has the rest: x.squareRoot(), x.rounded(.down), abs(x).

import IC10Math

@_transparent public func sin(_ x: Double) -> Double { IC10Math.sin(x) }
@_transparent public func cos(_ x: Double) -> Double { IC10Math.cos(x) }
@_transparent public func tan(_ x: Double) -> Double { IC10Math.tan(x) }
@_transparent public func asin(_ x: Double) -> Double { IC10Math.asin(x) }
@_transparent public func acos(_ x: Double) -> Double { IC10Math.acos(x) }
@_transparent public func atan(_ x: Double) -> Double { IC10Math.atan(x) }
@_transparent public func exp(_ x: Double) -> Double { IC10Math.exp(x) }
@_transparent public func log(_ x: Double) -> Double { IC10Math.log(x) }
@_transparent public func atan2(_ y: Double, _ x: Double) -> Double { IC10Math.atan2(y, x) }
@_transparent public func pow(_ x: Double, _ y: Double) -> Double { IC10Math.pow(x, y) }
