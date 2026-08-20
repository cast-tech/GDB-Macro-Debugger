#include <iostream>

#define macro2(x) \
     std::cout << x; 

#define macro3(x) \
     std::cout << x; 

#define macro1(x, y, z) \
    std::cout << x; \
        y; \
        y; \
        z;

int main() {
    macro1(66, macro3(88), macro2(41));
}
