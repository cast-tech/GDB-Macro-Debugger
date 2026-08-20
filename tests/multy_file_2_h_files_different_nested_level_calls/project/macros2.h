#ifndef MACROS2_H
#define MACROS2_H

#include "macros1.h"

// Macro that calls macro from macros1.h
#define DOUBLE_AND_PRINT(x)          \
    do {                             \
        int val = 2 * (x);          \
        PRINT_VAL(val);              \
    } while(0)

// Macro that calls multiple macros from macros1.h
#define COMPLEX_CHAIN(a, b)          \
    do {                             \
        COMPLEX_OPERATION(a, b);     \
        int sum = (a) + (b);         \
        PRINT_VAL(sum);              \
        DOUBLE_AND_PRINT(sum);       \
    } while(0)

#endif

