// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
// Mathematics that is one instruction on the chip. Angles are in radians, while
// devices use degrees. The standard library has the rest: x.squareRoot(),
// x.rounded(.down), abs(x), min(x, y).

import IC10Math

/// The sine of an angle in radians.
@_transparent public func sin(_ x: Double) -> Double { IC10Math.sin(x) }
/// The cosine of an angle in radians.
@_transparent public func cos(_ x: Double) -> Double { IC10Math.cos(x) }
/// The tangent of an angle in radians.
@_transparent public func tan(_ x: Double) -> Double { IC10Math.tan(x) }
/// The angle in radians, −π/2...π/2, that has this sine.
@_transparent public func asin(_ x: Double) -> Double { IC10Math.asin(x) }
/// The angle in radians, 0...π, that has this cosine.
@_transparent public func acos(_ x: Double) -> Double { IC10Math.acos(x) }
/// The angle in radians, −π/2...π/2, that has this tangent.
@_transparent public func atan(_ x: Double) -> Double { IC10Math.atan(x) }
/// e to the power of `x`.
@_transparent public func exp(_ x: Double) -> Double { IC10Math.exp(x) }
/// The natural logarithm.
@_transparent public func log(_ x: Double) -> Double { IC10Math.log(x) }
/// The angle in radians, −π...π, from the X axis to the point (`x`, `y`). Note the
/// order.
@_transparent public func atan2(_ y: Double, _ x: Double) -> Double { IC10Math.atan2(y, x) }
/// `x` to the power of `y`.
@_transparent public func pow(_ x: Double, _ y: Double) -> Double { IC10Math.pow(x, y) }
