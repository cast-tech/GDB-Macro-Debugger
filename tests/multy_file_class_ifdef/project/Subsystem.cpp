// Subsystem.cpp
#include "Subsystem.h"
#include <iostream>

NetworkLink::NetworkLink() : isConnected(true), packetLoss(0) {}

void NetworkLink::emergencyReset() {
    std::cout << "   [HARDWARE] Resetting network adapter hardware...\n";
    packetLoss = 0;
    isConnected = true;
}
