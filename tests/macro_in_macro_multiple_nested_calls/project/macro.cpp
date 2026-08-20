#include <stdio.h>

#define NESTED_CALL_4_BASE(x) ((x) + 1)

#define NESTED_CALL_4_L3(x) \
    ( NESTED_CALL_4_BASE((x)))

#define NESTED_CALL_4_L2(x) \
    ( NESTED_CALL_4_L3((x)) )

#define NESTED_CALL_4_L1(x) \
    ( NESTED_CALL_4_L2((x))) \

#define NESTED_CALL_4(x) \
    ( NESTED_CALL_4_L1((x)) ) \

int main() {
    int result = NESTED_CALL_4(10);  // (((10) + 1)) = 11
    printf("NESTED_CALL_4 = %d\n", result);
    return 0;
}
