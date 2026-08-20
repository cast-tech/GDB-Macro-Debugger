#ifndef MACROS_C_H
#define MACROS_C_H

#include "macros_d.h"

#define MACRO_C()     \
    do {              \
        std::cout << "C start\n"; \
        PRINT_D();    \
        std::cout << "C end\n"; \
    } while(0)

int foo() {
    int x = 5;
    std::cout << x;
    MACRO_C();
    return 1;
}

#endif

