#include <stdio.h>

#define SQUARE(x) {                                    \
    int _val = (x);                                    \
    printf("SQUARE(%s) = %d\n", x, _val * _val);       \
} 

int main() {
    int x = 5;

    if (x > 0 && x < 10) {
        SQUARE(x); // Executes this
    } else if (x == 10) {
        SQUARE(x);
    } else  {
        SQUARE(x);
    }

    return 0;
}

