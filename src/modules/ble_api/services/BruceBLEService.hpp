#ifndef BRUCE_BLE_SERVICE_H
#define BRUCE_BLE_SERVICE_H
#if !defined(LITE_VERSION)
#include <NimBLEDevice.h>
#include <NimBLEServer.h>

class BruceBLEService {
protected:
    NimBLEService *pService = nullptr;
    // Server the service was registered on. Other BLE tools (spam, sniffer, BadBLE, ...) call
    // NimBLEDevice::deinit() on their own, which frees this server and every characteristic on it
    // while the BLE API is still marked as enabled; stackAlive() lets the services notice that
    // instead of dereferencing freed characteristics from their background tasks.
    NimBLEServer *ownerServer = nullptr;
    uint16_t mtu = 23; // default MTU size

    bool stackAlive() const {
        return ownerServer != nullptr && NimBLEDevice::isInitialized() &&
               NimBLEDevice::getServer() == ownerServer;
    }

public:
    virtual ~BruceBLEService() = default;
    virtual void setup(NimBLEServer *pServer) = 0;
    virtual void end() = 0;
    void setMTU(int new_mtu) { mtu = new_mtu; }
};
#endif
#endif // BRUCE_BLE_SERVICE_H
