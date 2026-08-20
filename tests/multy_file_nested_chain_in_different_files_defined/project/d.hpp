#ifndef D_HPP
#define D_HPP

#include "e.hpp"

#define MACRO_D() \
    std::cout << "Inside MACRO_D (from d.hpp)" << std::endl; \
    MACRO_E()

#endif

