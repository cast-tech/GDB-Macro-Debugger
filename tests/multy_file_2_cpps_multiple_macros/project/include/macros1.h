#ifndef MACROS1_H
#define MACROS1_H

#include <iostream>

// Multiline macros
#define SQUARE(x) do { \
    std::cout << "SQUARE(" << x << ") = " << ((x) * (x)) << "\n"; \
} while(0)

#define DOUBLE(x) do { \
    std::cout << "DOUBLE(" << x << ") = " << ((x) + (x)) << "\n"; \
} while(0)

#define GREET(name) do { \
    std::cout << "Hello from macros1, " << name << "!\n"; \
} while(0)

#endif // MACROS1_H

