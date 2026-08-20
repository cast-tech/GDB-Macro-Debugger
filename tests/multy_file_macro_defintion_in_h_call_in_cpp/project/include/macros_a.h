#ifndef MACROS_A_H
#define MACROS_A_H

#include <iostream>

#define SUB_PRINT(MSG) \
    std::cout << "[SUB] " << MSG << std::endl;

#define MACRO_A(X)                           \
    do {                                      \
        std::cout << "MACRO_A: " << X << "\n";\
        SUB_PRINT("Inside");                \
    } while(0)

#endif

