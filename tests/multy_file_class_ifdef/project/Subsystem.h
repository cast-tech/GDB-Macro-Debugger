// Subsystem.h
#pragma once

class NetworkLink {
public:
    bool isConnected;
    int packetLoss;

    NetworkLink();
    // A simulated backup action function
    void emergencyReset(); 
};
