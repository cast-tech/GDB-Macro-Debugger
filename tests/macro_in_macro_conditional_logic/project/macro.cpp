#include <stdio.h>

#define DEBUG_ENABLED 1

#define DEBUG_OUTPUT(msg) \
    fprintf(stderr, "DEBUG: %s\n", msg);

#define DEBUG_CONDITIONAL_LOG(msg) \
    do {                           \
        if (DEBUG_ENABLED)         \
            DEBUG_OUTPUT(msg);     \
    } while (0)

int main() {
    DEBUG_CONDITIONAL_LOG("Something happened");
    return 0;
}

