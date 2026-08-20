#include <stdio.h>

typedef struct {
    double real;
    double imag;
} Complex;

// Macro to print the complex number
#define PRINT_COMPLEX(c) do { \
    printf("Complex: %.2f + %.2fi\n", (c).real, (c).imag); \
} while (0)

int main() {
    Complex c = {1.0, 2.0};
    PRINT_COMPLEX(c);
    return 0;
}