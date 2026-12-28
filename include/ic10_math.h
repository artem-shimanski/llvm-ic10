/* SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception */
/* Functions of math.h that are single instructions on the chip, for languages
 * that have no C library there. */
#ifndef IC10_MATH_H
#define IC10_MATH_H

double sin(double);
double cos(double);
double tan(double);
double asin(double);
double acos(double);
double atan(double);
double atan2(double y, double x);
double exp(double);
double log(double);
double pow(double base, double exponent);

#endif
