#ifndef MACROS2_H
#define MACROS2_H

#include <iostream>

// Multiline macros calling other macros
#define CALC_SUM(x,y) do { \
    int sum = (x) + (y); \
    std::cout << "SUM(" << x << "," << y << ") = " << sum << "\n"; \
} while(0)

#define GREET_AND_CALC(name,x,y) do { \
    std::cout << "Greetings, " << name << "!\n"; \
    CALC_SUM(x,y); \
} while(0)

#endif // MACROS2_H


