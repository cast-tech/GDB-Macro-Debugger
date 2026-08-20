#include <stdio.h>

#define PRINT_VAR(x) printf(#x " = %d\n", x)

int main() {
    int score = 42;
    PRINT_VAR(score); // expands to: printf("score = %d\n", score);
    return 0;
}
