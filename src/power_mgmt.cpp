#include "power_mgmt.h"
#include "display_ui.h"
#include "input_sensors.h"
#include <Wire.h>
#include <esp_sleep.h>
#include <esp_task_wdt.h>

namespace
{
    uint32_t lastActivityTime = 0;
    uint32_t btnPressStart = 0;
    uint32_t lastBatteryPoll = 0;

    void readBatteryLevel(bool forceUpdate = false)
    {
        uint32_t mvSum = 0;
        for (uint8_t i = 0; i < 8; i++)
        {
            mvSum += analogReadMilliVolts(BAT_ADC);
        }
        // 2:1 resistor divider on Waveshare ESP32-S3-Touch-AMOLED-1.8
        float voltage = (mvSum / 8.0f) * 2.0f / 1000.0f;

        // Exponential smoothing to prevent jitter
        if (forceUpdate)
        {
            appState.batteryVoltage = voltage;
        }
        else
        {
            appState.batteryVoltage = (appState.batteryVoltage * 0.7f) + (voltage * 0.3f);
        }

        // Map 3.30V (0%) -> 4.18V (100%) LiPo discharge curve
        int pct = (int)((appState.batteryVoltage - 3.30f) / (4.18f - 3.30f) * 100.0f);
        pct = constrain(pct, 0, 100);

        if ((uint8_t)pct != appState.batteryPercent)
        {
            appState.batteryPercent = (uint8_t)pct;
            if (!appState.isRolling && !appState.menuOpen)
            {
                renderFrame();
            }
        }
    }
}

void initPowerManagement()
{
    pinMode(BOOT_BTN, INPUT_PULLUP);
    analogSetPinAttenuation(BAT_ADC, ADC_11db);
    lastActivityTime = millis();
    readBatteryLevel(true);
}

void resetPeripheralsViaTCA9554()
{
    uint8_t mask = (1 << EXIO_LCD_RESET) | (1 << EXIO_TP_RESET);

    Wire.beginTransmission(TCA9554_ADDR);
    Wire.write(TCA9554_REG_CFG);
    Wire.write((uint8_t)~mask);
    Wire.endTransmission();

    Wire.beginTransmission(TCA9554_ADDR);
    Wire.write(TCA9554_REG_OUT);
    Wire.write((uint8_t)0x00);
    Wire.endTransmission();
    delay(20);

    Wire.beginTransmission(TCA9554_ADDR);
    Wire.write(TCA9554_REG_OUT);
    Wire.write(mask);
    Wire.endTransmission();
    delay(150);
}

void recordUserActivity()
{
    lastActivityTime = millis();
}

void enterDeepSleep()
{
    showSleepScreen();
    delay(250);

    turnOffDisplay();
    powerDownImu();

    while (digitalRead(BOOT_BTN) == LOW)
    {
        esp_task_wdt_reset();
        delay(10);
    }
    delay(50);

    esp_sleep_enable_ext0_wakeup(GPIO_NUM_0, 0);
    esp_deep_sleep_start();
}

void updatePowerManagement()
{
    uint32_t now = millis();

    // Poll battery voltage every 5 seconds
    if (now - lastBatteryPoll >= 5000)
    {
        lastBatteryPoll = now;
        readBatteryLevel(false);
    }

    // Ignore BOOT button for the first 1.5 seconds after boot/upload
    if (now < 1500)
    {
        btnPressStart = 0;
        return;
    }

    // 1. BOOT button held for 600ms -> Deep Sleep
    if (digitalRead(BOOT_BTN) == LOW)
    {
        if (btnPressStart == 0)
        {
            btnPressStart = now;
        }
        else if (now - btnPressStart >= 600)
        {
            enterDeepSleep();
        }
    }
    else
    {
        btnPressStart = 0;
    }

    // 2. 3-minute idle auto-sleep
    if (!appState.isRolling && (now - lastActivityTime >= AUTO_SLEEP_MS))
    {
        enterDeepSleep();
    }
}