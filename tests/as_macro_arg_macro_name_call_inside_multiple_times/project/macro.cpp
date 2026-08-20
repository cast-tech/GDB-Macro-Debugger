#include <iostream>

#define macro2(x, z) \
     std::cout << x; \
     std::cout << z;

#define macro3(x) \
    std::cout << 5;\

#define macro1(x, y) \
    std::cout << 6;\
    y(x); \
    x(4, 6); \
    x(99, 6); 

int main() {
    macro1(macro2, macro3);
}
