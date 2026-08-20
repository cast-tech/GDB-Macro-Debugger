#include <iostream>

// Multiline helper macro 1
#define PRINT_SQUARE(x)             \
    do {                             \
        std::cout << "Square of "    \
                  << x << " is "    \
                  << ((x)*(x))      \
                  << std::endl;     \
    } while(0)

// Multiline helper macro 2
#define PRINT_CUBE(x)               \
    do {                             \
        std::cout << "Cube of "      \
                  << x << " is "    \
                  << ((x)*(x)*(x))  \
                  << std::endl;     \
    } while(0)

// Main multiline macro calling the other two
#define PRINT_SQUARE_AND_CUBE(x)    \
    do {                             \
        std::cout << "Number: "      \
                  << x               \
                  << std::endl;      \
        PRINT_SQUARE(x);             \
        PRINT_CUBE(x);               \
    } while(0)

int main() {
    int n = 4;
    PRINT_SQUARE_AND_CUBE(n);

    n = 6;
    
    (n);

    return 0;
}

