#include "../include/macros1.h"
#include "../include/macros2.h"

// Macro defined and used in the same file
#define LOCAL_MACRO(x) do { \
    std::cout << "LOCAL_MACRO(" << x << ") = " << ((x) * 10) << "\n"; \
} while(0)

void testFileA() {
    std::cout << "---- testFileA ----\n";
    GREET("Alice");         // macro from macros1
    CALC_SUM(5, 7);         // macro from macros2
    LOCAL_MACRO(3);         // macro defined locally in this file
    GREET_AND_CALC("Alice",2,4); // macro from macros2 calling CALC_SUM
}

