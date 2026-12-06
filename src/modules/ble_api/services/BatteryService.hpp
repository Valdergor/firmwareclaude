#pragma once
#if !defined(LITE_VERSION)
#include "BruceBLEService.hpp"
#include <NimBLEServer.h>

class BatteryService : public BruceBLEService {
    NimBLECharacteristic *battery_char = nullptr;
    TaskHandle_t battery_task_handle = nullptr;
    // Cooperative shutdown of the update task: it must not be deleted from outside while it is
    // inside getBattery() (that holds the fuel-gauge mutex and the shared I2C bus lock).
    volatile bool stopRequested = false;
    volatile bool taskRunning = false;

    static void taskEntry(void *params);
    void runTask();

public:
    BatteryService(/* args */);
    ~BatteryService() override;
    void setup(NimBLEServer *pServer) override;
    void end() override;
};
#endif
