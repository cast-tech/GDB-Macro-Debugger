#ifndef E_HPP
#define E_HPP

#include "f.hpp"

#define MACRO_E() \
    std::cout << "Inside MACRO_E (from e.hpp)" << std::endl; \
    MACRO_F()

#endif

