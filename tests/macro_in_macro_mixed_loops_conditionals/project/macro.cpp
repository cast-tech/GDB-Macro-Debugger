#include <iostream>

#define PRINT_SUM_B(a,b) \
    do { \
        int s = (a) + (b); \
        std::cout << "[PRINT_SUM_B] Sum = " << s << std::endl; \
    } while(0)

#define COMPLEX_FLOW(arr, count, x, y) \
    do { \
        for(int i = 0; i < 2; ++i) { \
            if((x + i) > (y)) { \
                PRINT_SUM_B((x + i), (y)); \
            } else { \
                PRINT_SUM_B((y), (x + i)); \
            } \
            arr[(count)] = (x + i); \
            ++(count); \
        } \
        std::cout << "[COMPLEX_FLOW] Array size = " << (count) << std::endl; \
    } while(0)

int main() {
    int data[100];   // fixed-size array instead of vector
    int count = 0;   // keeps track of used elements

    COMPLEX_FLOW(data, count, 3, 5);
    COMPLEX_FLOW(data, count, 1, 2);

    std::cout << "[MAIN] Final elements: ";
    for(int i = 0; i < count; ++i)
        std::cout << data[i] << " ";
    std::cout << std::endl;

    return 0;
}

