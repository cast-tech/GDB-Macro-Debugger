#include <stdio.h>

#define PRINT_PAIR(i, j)                        \
do {                                            \
    printf("Pair: (%d, %d)\n", i, j);           \
} while(0)

int main() {
    for (int i = 0; i < 2; i++) {
        for (int j = 0; j < 2; j++) {
            PRINT_PAIR(i, j);
        }
    }
    return 0;
}


