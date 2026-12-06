#include "powerSave.h"
#include "display.h"
#include "settings.h"
#include <esp_task_wdt.h>

// Arduino core: loopTask handle and whether it is subscribed to the task watchdog
extern TaskHandle_t loopTaskHandle;
extern bool loopTaskWDTEnabled;

// Which task-watchdog subscriptions sleepModeOn() removed, so sleepModeOff() restores exactly
// those. It used to enable all of them unconditionally on wake: this build only watches IDLE0
// (CONFIG_ESP_TASK_WDT_CHECK_IDLE_TASK_CPU1 is off and the loop WDT is never enabled), so after
// the first sleep/wake the loopTask was subscribed although Bruce's loop() blocks inside the menus
// for as long as the user stays there (the Arduino core only feeds it between loop() calls), and
// IDLE1 was watched although RF/NRF tools legitimately keep core 1 busy: the device panicked with
// a task-watchdog reset ~5s after waking up.
static bool wdtIdle0WasWatched = false;
static bool wdtIdle1WasWatched = false;
static bool wdtLoopWasWatched = false;

static bool wdtWatches(TaskHandle_t task) { return task != NULL && esp_task_wdt_status(task) == ESP_OK; }

/* Check if it's time to put the device to sleep */
#define SCREEN_OFF_DELAY 5000

void fadeOutScreen(int startValue) {
    for (int brightValue = startValue; brightValue >= 0; brightValue -= 1) {
        setBrightness(max(brightValue, 0), false);
        delay(5);
    }
    turnOffDisplay();
}

void checkPowerSaveTime() {
    if (bruceConfig.dimmerSet == 0) return;

    unsigned long elapsed = millis() - previousMillis;
    int startDimmerBright = bruceConfig.bright / 3;
    int dimmerSetMs = bruceConfig.dimmerSet * 1000;

    if (elapsed >= dimmerSetMs && !dimmer && !isSleeping) {
        dimmer = true;
        setBrightness(startDimmerBright, false);
    } else if (elapsed >= (dimmerSetMs + SCREEN_OFF_DELAY) && !isScreenOff && !isSleeping) {
        isScreenOff = true;
        fadeOutScreen(startDimmerBright);
    }
}

void sleepModeOn() {
    isSleeping = true;
    setCpuFrequencyMhz(80);

    int startDimmerBright = bruceConfig.bright / 3;

    fadeOutScreen(startDimmerBright);

    panelSleep(true); //  power down screen

    wdtIdle0WasWatched = wdtWatches(xTaskGetIdleTaskHandleForCore(0));
    if (wdtIdle0WasWatched) disableCore0WDT();
#if SOC_CPU_CORES_NUM > 1
    wdtIdle1WasWatched = wdtWatches(xTaskGetIdleTaskHandleForCore(1));
    if (wdtIdle1WasWatched) disableCore1WDT();
#endif
    wdtLoopWasWatched = loopTaskWDTEnabled;
    if (wdtLoopWasWatched) disableLoopWDT();
    delay(200);
}

void sleepModeOff() {
    isSleeping = false;
    setCpuFrequencyMhz(CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ);

    panelSleep(false); // wake the screen back up

    getBrightness();
    if (wdtIdle0WasWatched && !wdtWatches(xTaskGetIdleTaskHandleForCore(0))) enableCore0WDT();
#if SOC_CPU_CORES_NUM > 1
    if (wdtIdle1WasWatched && !wdtWatches(xTaskGetIdleTaskHandleForCore(1))) enableCore1WDT();
#endif
    if (wdtLoopWasWatched && !loopTaskWDTEnabled) {
        enableLoopWDT();
        feedLoopWDT();
    }
    wdtIdle0WasWatched = wdtIdle1WasWatched = wdtLoopWasWatched = false;
    delay(200);
}
