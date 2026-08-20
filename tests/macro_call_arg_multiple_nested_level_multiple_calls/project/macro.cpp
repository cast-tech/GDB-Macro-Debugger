#include <iostream>

#define macro8(x) \
    std::cout << 101; \
    std::cout << x;

#define macro7(x) \
    std::cout << 99; \
    macro8(x); \
    std::cout << x;

#define macro5(x) \
    std::cout << 99; \
    std::cout << x;

#define macro4(x) \
    std::cout << "ayoo"; \
    macro5(x); \
    std::cout << x; \
    std::cout << x; 

#define macro3(x) \
     std::cout << x; \
     macro7(x); \
     macro4(x); \
     std::cout << x; 

#define macro1(x, y) \
    y; \
    std::cout << x;

int main() {
    macro1(66, macro3(88));
}
