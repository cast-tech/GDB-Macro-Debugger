#ifndef MACROS_B_H
#define MACROS_B_H

#include <iostream>

#define INNER_B(Y)             \
    std::cout << "INNER_B="    \
              << (Y) << "\n"; \

#define OUTER_B(Z)              \
    do {                        \
        std::cout << "OUTER_B\n";\
        INNER_B(Z + 10);        \
    } while(0)

#endif

