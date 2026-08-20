#include <stdio.h>

#define SQUARE(a)                                      \
do {                                                   \
    int _val = (a);                                    \
    printf("SQUARE(%s) = %d\n", a, _val * _val);      \
} while(0)

int main() {
    int a = 4;
    if (a > 0)
        SQUARE(a);

    if (a < 0)
        SQUARE(a);  // will not run

    return 0;
}

