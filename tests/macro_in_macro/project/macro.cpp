#include <iostream>
#include <stdio.h>

#define SQUARE(x)       \
    ((x) * (x));        \
    std::cout << "\n";  \


int getVal(int x) {
    std::cout << "getVal called\n";
    return 5;
}

#define PRINT_SQUARE_AND_DOUBLE(y)                      \
    do {                                                \
        int sq = SQUARE(y);                             \
        printf("Square of %d is %d\n", (y), sq);        \
        printf("Double of square is %d\n", 2 * sq);     \
    } while (0)

int main() {
    int a = 4;
    PRINT_SQUARE_AND_DOUBLE(a);

    return 0;
}
