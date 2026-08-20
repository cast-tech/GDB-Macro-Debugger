#include <iostream>

#define macro2(x, z) \
     std::cout << x; \
     std::cout << z;

#define macro1(x, y) \
    std::cout << y;\
    x(7, y);

int main() {
    int a = 66;
    macro1(macro2, a);
}

