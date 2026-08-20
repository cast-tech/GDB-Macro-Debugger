#include <stdio.h>

#define LOCATION(file, line) "File: " file ", Line: " #line

#define LOG_ERROR(msg) \
    do { \
        fprintf(stderr, "ERROR: %s\n", msg); \
        fprintf(stderr, "%s\n", LOCATION(__FILE__, __LINE__)); \
    } while (0)

int main() {
    LOG_ERROR("Something bad happened");
    return 0;
}

