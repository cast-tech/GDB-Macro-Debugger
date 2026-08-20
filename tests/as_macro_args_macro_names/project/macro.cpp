#include <iostream>

#define macro2(x, z) \
     std::cout << x; \
     std::cout << z;

#define macro3(x) \
    std::cout << x;

#define macro1(x, y, z) \
    std::cout << z;\
    y(z); \
    x(z, 6); \

int main() {
    macro1(macro2, macro3, 88);
}
