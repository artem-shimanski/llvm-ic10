/* SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception */
/* Functions of math.h that are single instructions on the chip, for languages
 * that have no C library there, and for C, which has no math.h on the chip. Angles
 * are in radians, while devices use degrees. */
#ifndef IC10_MATH_H
#define IC10_MATH_H

/// Sine.
double sin(double);
/// Cosine.
double cos(double);
/// Tangent.
double tan(double);
/// Arcsine, from -pi/2 to pi/2.
double asin(double);
/// Arccosine, from 0 to pi.
double acos(double);
/// Arctangent, from -pi/2 to pi/2.
double atan(double);
/// The angle from the X axis to the point (x, y), from -pi to pi.
double atan2(double y, double x);
/// e to the power of the argument.
double exp(double);
/// Natural logarithm.
double log(double);
/// base to the power of exponent.
double pow(double base, double exponent);

#endif
