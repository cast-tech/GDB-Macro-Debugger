#include <iostream>

#define macro4(x) \
    std::cout << "ayoo"; \
    std::cout << x; 

#define macro3(x) \
     std::cout << x; \
     macro4(x); \
     std::cout << x; 

#define macro1(x, y) \
    y; \
    y;\
    std::cout << x;

int main() {
    macro1(66, macro3(88));
}
