#include "../include/macros1.h"

// Macro defined far away from its usage in other file
#define FILEB_MACRO(x) do { \
    std::cout << "FILEB_MACRO(" << x << ") = " << ((x) + 100) << "\n"; \
} while(0)

void testFileB() {
    std::cout << "---- testFileB ----\n";
    GREET("Bob");           // macros1
    DOUBLE(6);              // macros1
    FILEB_MACRO(7);         // macro defined in same file
}

