#include <stdio.h>
#include <string.h>

#define PRINT_INT(x) { \
    printf("Line %d: int = %d\n", __LINE__, (x)); \
}

#define PRINT_DOUBLE(y) { \
    printf("Line %d: double = %.2f\n", __LINE__, (double)(y)); \
    PRINT_INT((y) * 2); \
}

#define PRINT_STRING(str) { \
    printf("Line %d: string = %s (len=%zu)\n", __LINE__, (str), strlen(str)); \
    PRINT_DOUBLE(strlen(str)); \
}

#define CALC_SQUARE(n) { \
    int _sq = (n) * (n); \
    printf("Line %d: square(%d) = %d\n", __LINE__, (n), _sq); \
    PRINT_STRING("calculated square"); \
}

#define LOG_VALUES(a, b) { \
    printf("Line %d: logging pair (%d, %d)\n", __LINE__, (a), (b)); \
    CALC_SQUARE((a) + (b)); \
    CALC_SQUARE((a) - (b)); \
}

#define DEBUG_ALL(val) { \
    LOG_VALUES((val), (val) + 10); \
    LOG_VALUES((val) * 2, (val) + 5); \
}

int main() {
    DEBUG_ALL(1);
    DEBUG_ALL(5);
    DEBUG_ALL(42);
    return 0;
}

