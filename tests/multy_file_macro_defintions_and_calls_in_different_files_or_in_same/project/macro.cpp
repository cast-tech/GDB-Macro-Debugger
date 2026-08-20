#include "include/macros_a.h"
#include "include/macros_b.h"
#include "include/macros_c.h"
#include "include/macros_e.h"

// // local macro
#define MACRO_LOCAL(U, V)   \
    std::cout << "U=" << U; \
    std::cout << ", V=" << V << "\n";

int main() {
    MACRO_A("hello from big test");
    OUTER_B(5);
    MACRO_LOCAL(1, 2);
    MACRO_C();
    MACRO_E();
    return 0;
}


