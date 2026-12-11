#include <Arduino.h>
#include <Wire.h>
#include <esp_task_wdt.h>
#include "config.h"
#include "power_mgmt.h"
#include "dice_rng.h"
#include "input_sensors.h"
#include "display_ui.h"

void setup() {
    Serial.begin(115200);

    initPowerManagement();

    // Initialize shared I2C bus at 100kHz with 50ms timeout
    Wire.begin(IIC_SDA, IIC_SCL);
    Wire.setClock(100000);
    Wire.setTimeOut(50);
    resetPeripheralsViaTCA9554();

    // Initialize hardware subsystems
    initDiceRng();
    initInputSensors();
    initDisplay();

    // Enable 5-second hardware Task Watchdog
    esp_task_wdt_config_t wdt_config = {
        .timeout_ms = 5000,
        .idle_core_mask = 0,
        .trigger_panic = true
    };
    esp_task_wdt_init(&wdt_config);
    esp_task_wdt_add(NULL);

    renderFrame();
}

void loop() {
    updatePowerManagement();
    pollTouchInput();
    pollImuShake();
    updateRollAnimation();

    esp_task_wdt_reset();
    delay(5);
}
