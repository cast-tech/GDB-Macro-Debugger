#include <stdio.h>
#include <string.h>

/* ==========================================================
   1. Nested arithmetic logging
   ---------------------------------------------------------- */

#define LOG_MUL(x,y) do { \
    int _prod = (x)*(y); \
    printf("LOG_MUL: %d * %d = %d\n", (x), (y), _prod); \
} while(0)

#define LOG_ADD(a,b) do { \
    int _res = (a) + (b); \
    printf("LOG_ADD: %d + %d = %d\n", (a), (b), _res); \
    LOG_MUL(_res, 2); \
} while(0)

/* ==========================================================
   2. Nested string and length
   ---------------------------------------------------------- */

#define PRINT_LEN(s) do { \
    size_t len = strlen(s); \
    printf("Length: %zu\n", len); \
} while(0)

#define PRINT_MSG(msg) do { \
    printf("Message: %s\n", msg); \
    PRINT_LEN(msg); \
} while(0)

/* ==========================================================
   3. Conditional printing macros
   ---------------------------------------------------------- */

#define PRINT_INT(x) do { \
    printf("INT: %d\n", x); \
} while(0)

#define PRINT_DOUBLE_FMT(x) do { \
    printf("DOUBLE: %.2f\n", (double)(x)); \
} while(0)

#define CHECK_AND_PRINT(n) do { \
    if ((n) > 5) { \
        PRINT_INT(n); \
    } else { \
        PRINT_DOUBLE_FMT(n); \
    } \
} while(0)

/* ==========================================================
   4. Nested OUTER → INNER → DEEPER
   ---------------------------------------------------------- */

#define DEEPER(c) do { \
    printf("DEEPER: %d\n", c); \
} while(0)

#define INNER(b) do { \
    printf("INNER: %d\n", b); \
    DEEPER(b*2); \
} while(0)

#define OUTER(a) do { \
    printf("OUTER: %d\n", a); \
    INNER(a+1); \
} while(0)

/* ==========================================================
   5. Array logging
   ---------------------------------------------------------- */

#define SUM_ARRAY(a,len) do { \
    int _sum = 0; \
    for (int i = 0; i < (len); i++) { \
        _sum += a[i]; \
    } \
    printf("SUM=%d\n", _sum); \
} while(0)

#define LOG_ARRAY(arr, n) do { \
    for (int i = 0; i < (n); i++) { \
        printf("arr[%d]=%d\n", i, arr[i]); \
    } \
    SUM_ARRAY(arr, n); \
} while(0)

/* ==========================================================
   6. Math macros
   ---------------------------------------------------------- */

#define DOUBLE_INT(y) do { \
    printf("DOUBLE=%d\n", (y)*2); \
} while(0)

#define SQUARE_AND_DOUBLE(x) do { \
    int sq = (x)*(x); \
    printf("SQUARE=%d\n", sq); \
    DOUBLE_INT(sq); \
} while(0)

/* ==========================================================
   7. String greeting macros
   ---------------------------------------------------------- */

#define LENGTH_CHECK(str) do { \
    size_t l = strlen(str); \
    printf("Length of '%s'=%zu\n", str, l); \
} while(0)

#define GREET(name) do { \
    printf("Hello, %s!\n", name); \
    LENGTH_CHECK(name); \
} while(0)

/* ==========================================================
   8. COMPUTE → COMPUTE_SQUARE
   ---------------------------------------------------------- */

#define COMPUTE_SQUARE(y) do { \
    int sq = (y)*(y); \
    printf("COMPUTE_SQUARE=%d\n", sq); \
} while(0)

#define COMPUTE(x) do { \
    int val = (x) + 10; \
    printf("COMPUTE val=%d\n", val); \
    COMPUTE_SQUARE(val); \
} while(0)

/* ==========================================================
   9. CONDITIONAL_PRINT → PRINT_EVEN/PRINT_ODD
   ---------------------------------------------------------- */

#define PRINT_EVEN(x) do { \
    printf("%d is even\n", x); \
    DOUBLE_INT(x); \
} while(0)

#define PRINT_ODD(x) do { \
    printf("%d is odd\n", x); \
} while(0)

#define CONDITIONAL_PRINT(a) do { \
    if ((a)%2 == 0) { \
        PRINT_EVEN(a); \
    } else { \
        PRINT_ODD(a); \
    } \
} while(0)

/* ==========================================================
   10. PROCESS → STEP1 → STEP1_EXTRA and STEP2 → STEP2_EXTRA
   ---------------------------------------------------------- */

#define STEP1_EXTRA(x) do { \
    printf("STEP1_EXTRA=%d\n", x); \
} while(0)

#define STEP1(v) do { \
    printf("STEP1=%d\n", v); \
    STEP1_EXTRA(v+1); \
} while(0)

#define STEP2_EXTRA(y) do { \
    printf("STEP2_EXTRA=%d\n", y); \
} while(0)

#define STEP2(v) do { \
    printf("STEP2=%d\n", v); \
    STEP2_EXTRA(v+2); \
} while(0)

#define PROCESS(val) do { \
    STEP1(val); \
    STEP2(val*2); \
} while(0)

/* ==========================================================
   MAIN FUNCTION
   ---------------------------------------------------------- */

int main(void) {
    LOG_ADD(3, 4);
    PRINT_MSG("hello world");
    CHECK_AND_PRINT(6);
    OUTER(5);
    int arr[] = {1, 2, 3};
    LOG_ARRAY(arr, 3);
    SQUARE_AND_DOUBLE(7);
    GREET("Alice");
    COMPUTE(3);
    CONDITIONAL_PRINT(4);
    PROCESS(10);
    return 0;
}
