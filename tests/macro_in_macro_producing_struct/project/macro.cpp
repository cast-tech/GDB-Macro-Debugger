#include <stdio.h>

typedef struct {
    int a;
    int b;
} Pair;

#define MAKE_PAIR_INTERNAL(x, y)  \
    (Pair){ (x), (y) }

#define MAKE_PAIR(x, y)           \
    ( MAKE_PAIR_INTERNAL((x), (y)) )

int main() {
    Pair p = MAKE_PAIR(10, 20);
    printf("a = %d, b = %d\n", p.a, p.b);
    return 0;
}
