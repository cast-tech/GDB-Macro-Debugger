#ifndef B_HPP
#define B_HPP

#include "c.hpp"

#define MACRO_B() \
    std::cout << "Inside MACRO_B (from b.hpp)" << std::endl; \
    MACRO_C()

#endif

