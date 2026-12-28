#include "test.h"

struct Shape {
  virtual double area() const = 0;
  virtual double scale(double k) const { return area() * k; }
};
struct Square : Shape {
  double Side;
  Square(double Side) : Side(Side) {}
  double area() const override { return Side * Side; }
};
struct Circle : Shape {
  double Radius;
  Circle(double Radius) : Radius(Radius) {}
  double area() const override { return 3 * Radius * Radius; }
  double scale(double k) const override { return Radius * k; }
};

template <typename T, int N> struct Ring {
  T Items[N] = {};
  int Next = 0;
  void push(T V) { Items[Next++ % N] = V; }
  T sum() const {
    T S = 0;
    for (T V : Items)
      S += V;
    return S;
  }
};

__attribute__((noinline)) static double total(const Shape *const *S, int N) {
  double T = 0;
  for (int I = 0; I < N; ++I)
    T += S[I]->area() + S[I]->scale(2);
  return T;
}

extern "C" void test() {
  Square A(INT(0) % 100);
  Circle B(INT(1) % 100);
  const Shape *Shapes[] = {&A, &B, &A};
  OUT(total(Shapes, 3));
  Ring<int, 3> R;
  for (int I = 0; I < 5; ++I)
    R.push(INT(0) % 50 + I);
  OUT(R.sum());
  int Calls = 0;
  auto Count = [&](int By) { return Calls += By; };
  Count(2);
  OUT(Count(INT(1) % 10));
}
