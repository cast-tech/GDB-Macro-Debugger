#include <stdio.h>

#define BREAK_IF_TRUE(cond) do { \
    if (cond) { \
        printf("Breaking...\n"); \
        break; \
    } \
    printf("No break, so we get here\n"); \
    int a = 8; \
    int b = 10; \
    int c = 30; \
    printf("%d %d %d\n", a, b, c); \
} while (0)

int main() {
    int flag = 0; 
    BREAK_IF_TRUE(flag);  
    return 0;
}


