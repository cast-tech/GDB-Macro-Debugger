// main.cpp
#include <iostream>
#include "Core.h"
#include "Subsystem.h"

int main() {
    std::cout << "Starting System Controller...\n";

    NetworkLink netLink;

    // Simulate a problem occurring
    std::cout << "...Simulating network degradation...\n";
    netLink.packetLoss = 15;
    netLink.isConnected = false;


    std::cout << "\nPerforming status checks...\n";

    // THE REQUIREMENT: Using the complex macro inside an IF structure.
    // Because the macro is multiple statements, if it wasn't wrapped in do/while(0),
    // this specific if/else structure without braces would fail to compile.
    if (netLink.packetLoss < 5) {
        std::cout << "Network status stable.\n";
    }
    else {
        std::cout << "Warning: High packet loss detected.\n";
        
        // This macro contains an internal 'if' and two action statements.
        // We pass netLink.emergencyReset() as an argument to be called by the macro.
        CRITICAL_ACTION_CHECK(netLink.isConnected, "Network must be connected during high load!", netLink.emergencyReset());
    }

    std::cout << "\nSystem Controller shutting down.\n";
    return 0;
}
