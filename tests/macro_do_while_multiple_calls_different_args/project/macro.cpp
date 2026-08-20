#include <stdio.h>

#define PRINT_SQUARE(i)             \
do {                                \
    printf("%d^2 = %d\n", i, i*i);  \
} while(0)

#define PRINT_EVEN_ODD(i)                           \
do {                                                \
    i += 2;                                         \
    printf("%d is %s\n", i,                         \
        (i % 2 == 0 ? "Even" : "Odd"));             \
} while(0)

int main() {
    printf("Squares:\n");
    for (int i = 1; i <= 5; ++i)
        PRINT_SQUARE(3 + 3);

    printf("\nEven/Odd:\n");
    int a = 2;
    for (int i = 1; i <= 5; ++i) {
        PRINT_EVEN_ODD(i);
        PRINT_EVEN_ODD(a);
    }
    return 0;
}