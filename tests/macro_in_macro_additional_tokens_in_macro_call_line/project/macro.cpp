#include <stdio.h>

#define DEBUG_ENABLED_MACRO() get_debug_enabled()

static inline int get_debug_enabled(void) {
    return 1;  // could be made configurable at runtime
}

#define DEBUG_OUTPUT(msg)  \
    fprintf(stderr, "DEBUG: %s\n", msg);

#define DEBUG_CONDITIONAL_LOG(msg) \
    do {                           \
        if (DEBUG_ENABLED_MACRO()) \
            DEBUG_OUTPUT(msg);     \
    } while (0)

int main() {
    DEBUG_CONDITIONAL_LOG("Something happened");
    return 0;
}
