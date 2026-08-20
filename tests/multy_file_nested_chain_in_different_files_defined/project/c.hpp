#ifndef C_HPP
#define C_HPP

#include "d.hpp"

#define MACRO_C() \
    std::cout << "Inside MACRO_C (from c.hpp)" << std::endl; \
    MACRO_D()

#endif

