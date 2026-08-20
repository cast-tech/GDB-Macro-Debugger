#include <stdio.h>

#define SQUARE(x) ((x) * (x))

#define DOUBLE_SQUARE(x) (2 * SQUARE(x))

int main() {
    int result = DOUBLE_SQUARE(4);  // 2 * (4 * 4) = 32
    printf("Result: %d\n", result);
    return 0;
}

