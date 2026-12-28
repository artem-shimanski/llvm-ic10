#include "test.h"
static volatile signed char sc;
static volatile unsigned char uc;
static volatile short ss;
static volatile unsigned short us;
static volatile _Bool flag;
void test(void) {
  int a = INT(0), b = INT(1);
  OUT((signed char)a);
  OUT((unsigned char)a);
  OUT((short)a);
  OUT((unsigned short)a);
  sc = a, uc = a, ss = b, us = b, flag = a;
  OUT(sc);
  OUT(uc);
  OUT(ss);
  OUT(us);
  OUT(flag);
  uc += 200;
  ss *= 3;
  OUT(uc);
  OUT(ss);
}
