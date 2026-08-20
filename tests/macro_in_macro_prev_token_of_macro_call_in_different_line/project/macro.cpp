#include <stdio.h>

#define BASE_CONSTANT() (42)

#define DEBUG_RETURN_CONSTANT() \
    (                           \
        BASE_CONSTANT()         \
    )

int main() {
    int x = DEBUG_RETURN_CONSTANT();
    printf("DEBUG_RETURN_CONSTANT = %d\n", x);
    return 0;
}

