#include <iostream>

#define macro2(x, z) \
     std::cout << x; \
     std::cout << z;

#define macro1(x) \
    std::cout << 6;\
    x; \

int main() {
    macro1(macro2(77, 88));
}
