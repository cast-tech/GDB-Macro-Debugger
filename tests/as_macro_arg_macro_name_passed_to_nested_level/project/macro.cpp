#include <iostream>

#define A(x) \
    std::cout << x;

#define B(x) \
    std::cout << x;

#define D(X, y) \
    std::cout << 99; \
    X(y); \
    std::cout << y;

#define C(X, y, Z) \
    std::cout << 21; \
    X(y); \
    std::cout << y; \
    D(X, y); \
    Z(y);

#define SUM(X, Y, c) \
    std::cout << c; \
    C(X, c, Y); \
    Y(c);

int main() {
    int c = 77;
    SUM(A, B, c);
    return 0;
}

