#include "macros.h"
#include <iostream>

#define MACRO_LOCAL(U, V)   \
    std::cout << "U=" << U; \
    std::cout << ", V=" << V << "\n";

#define MACRO_E()                  \
    std::cout << "E internal\n";    \
    std::cout << "E works\n";

#define PRINT_D() \
    std::cout << "PRINT_D!\n";

#define MACRO_C()     \
do {              \
    std::cout << "C start\n"; \
    PRINT_D();    \
    std::cout << "C end\n"; \
} while(0)

#define OUTER_B(Z)              \
    do {                        \
        std::cout << "OUTER_B\n";\
        INNER_B(Z + 10);        \
        MACRO_E(); \
        MACRO_LOCAL(1, 2); \
    } while(0)

int main() {
    OUTER_B(5);
    return 0;
}
