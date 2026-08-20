#include <stdio.h>

#define ACCUMULATE(total, val)  \
do {                             \
    total += val;               \
} while(0)

int main() {
    int sum = 0;
    for (int i = 1; i <= 5; ++i)
        ACCUMULATE(sum, i);  // adds 1+2+3+4+5

    printf("sum: %d\n", sum);
}

