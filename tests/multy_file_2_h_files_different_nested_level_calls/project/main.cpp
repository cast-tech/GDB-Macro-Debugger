#include "macros1.h"
#include "macros2.h"

int main() {
    int x = 3, y = 5;

    // Simple macro from macros1.h
    PRINT_VAL(x);

    // Complex macro from macros1.h
    COMPLEX_OPERATION(x, y);

    // Macro from macros2.h that calls macros1.h
    DOUBLE_AND_PRINT(y);

    // Complex chain macro from macros2.h
    COMPLEX_CHAIN(x, y);

    return 0;
}

