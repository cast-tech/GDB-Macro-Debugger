#include <stdio.h>

#define PRINT_COUNT(c)                          \
do {                                            \
    printf("Count: %d\n", c);                   \
} while(0)

int main() {
    int c = 0;
    while (c < 3) {
        PRINT_COUNT(c);
        c++;
    }
    return 0;
}