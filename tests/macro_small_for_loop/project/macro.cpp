#include <stdio.h>

#define PRINT_INDEX(i)                          \
do {                                            \
    printf("Index: %d\n", i);                   \
} while(0)

int main() {
    for (int i = 0; i < 3; i++) {
        PRINT_INDEX(i);
    }
    return 0;
}
