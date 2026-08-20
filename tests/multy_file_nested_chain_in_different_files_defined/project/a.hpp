#ifndef A_HPP
#define A_HPP

#include "b.hpp"

#define MACRO_A() \
    std::cout << "Inside MACRO_A (from a.hpp)" << std::endl; \
    MACRO_B()

#endif

