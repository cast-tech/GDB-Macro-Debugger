#include <stdio.h>

#define SQUARE(x) {                                    \
    int _val = (x);                                    \
    printf("SQUARE(%s) = %d\n", x, _val * _val);       \
} 

int main() {
    int x = -20;

    if (x > 0 && x < 10) {
        SQUARE(x); 
    } else if (x == 10) {
        SQUARE(x); 
    } else  {
        SQUARE(x); // Executes this
    }

    return 0;
}

