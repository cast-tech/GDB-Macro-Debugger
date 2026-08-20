// main.cpp
#include <iostream>
#include "logger.h"

void calculate_something() {
    LOG_DEBUG("Entering calculation function");
    // ... complex math ...
}

int main() {
    std::cout << "Program Start.\n";

    LOG_DEBUG("Checking variables...");
    calculate_something();

    std::cout << "Program End.\n";
    return 0;
}
