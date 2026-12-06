#if !defined(LITE_VERSION)
#include "BatteryService.hpp"
#include "ArduinoJson.h"
#include <NimBLEDevice.h>
#include <NimBLEUtils.h>
#include <WiFi.h>
#include <globals.h>

BatteryService::BatteryService() : BruceBLEService() {}

BatteryService::~BatteryService() {}

void BatteryService::taskEntry(void *params) { static_cast<BatteryService *>(params)->runTask(); }

void BatteryService::runTask() {
    while (!stopRequested) {
        // Update battery every minute; end() wakes the task early through the notification.
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(60000));
        if (stopRequested) break;
        if (!stackAlive()) continue; // another BLE tool tore the stack down under us
        uint8_t val = getBattery();
        NimBLECharacteristic *chr = battery_char;
        if (stopRequested || chr == nullptr || !stackAlive()) continue;
        chr->setValue(&val, 1);
    }
    taskRunning = false;
    // Park until end() deletes us: self-deleting here would let end() notify a freed handle.
    for (;;) vTaskDelay(portMAX_DELAY);
}

void BatteryService::setup(BLEServer *pServer) {
    if (battery_task_handle != nullptr) end(); // never run two update tasks

    ownerServer = pServer;
    pService = pServer->createService(BLEUUID((uint16_t)0x180F));

    battery_char = pService->createCharacteristic(
        (uint16_t)0x2A19, // Battery Level
        NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY
    );

    const uint8_t batLevel = getBattery();
    battery_char->setValue(&batLevel, 1); // initial value

    pService->start();
    pServer->getAdvertising()->addServiceUUID(pService->getUUID());

    stopRequested = false;
    taskRunning = true;
    // getBattery() goes through the fuel-gauge driver and the I2C HAL; 2KB was too tight for it.
    if (xTaskCreate(taskEntry, "battery_ble_handler", 3072, this, tskIDLE_PRIORITY, &battery_task_handle) !=
        pdPASS) {
        battery_task_handle = nullptr;
        taskRunning = false;
    }
}

void BatteryService::end() {
    if (battery_task_handle != nullptr) {
        stopRequested = true;
        xTaskNotifyGive(battery_task_handle);
        const unsigned long start = millis();
        while (taskRunning && millis() - start < 3000) vTaskDelay(pdMS_TO_TICKS(10));
        if (!taskRunning) {
            vTaskDelete(battery_task_handle); // parked, holds no lock
        } else {
            // Stuck inside a gauge read: deleting it now would leave the I2C/gauge locks taken
            // forever. It exits on its own once the read returns (stopRequested stays set).
            log_w("battery BLE task did not stop in time");
        }
        battery_task_handle = nullptr;
    }
    battery_char = nullptr;
    pService = nullptr;
    ownerServer = nullptr;
}
#endif
