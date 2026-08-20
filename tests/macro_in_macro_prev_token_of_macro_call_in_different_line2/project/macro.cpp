#include <stdio.h>

#define START_TIMER() \
    printf("Timer started\n");

#define END_TIMER() \
    printf("Timer ended\n");

#define RUN_WITH_TIMING(code_block) \
    do {                             \
        START_TIMER();              \
        code_block;                 \
        END_TIMER();                \
    } while (0)

int main() {
    RUN_WITH_TIMING(
        for (int i = 0; i < 3; ++i) {
            printf("i = %d\n", i);
        }
    );
    return 0;
}

