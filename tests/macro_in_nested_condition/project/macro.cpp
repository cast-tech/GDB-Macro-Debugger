#include <stdio.h>

#define PRINT_SUM(a, b)                                   \
do {                                                      \
    int _x = (a);                                         \
    int _y = (b);                                         \
    printf("SUM(%s, %s) = %d\n", a, b, _x + _y);           \
} while (0)

int main() {
    int a = 5, b = 2;

    if (a > 0 &&
        a < 10) {
        if (b > 1 &&
            b < 3) {
            PRINT_SUM(a, b);  // executes this
        }
    }

    return 0;
}
