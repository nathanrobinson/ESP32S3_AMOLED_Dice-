#include "input_sensors.h"
#include "dice_rng.h"
#include "display_ui.h"
#include "power_mgmt.h"
#include <Wire.h>
#include <TouchDrvFT6X36.hpp>
#include <SensorQMI8658.hpp>

namespace
{
    TouchDrvFT6X36 touch;
    SensorQMI8658 qmi;

    bool touchActive = false;
    uint32_t lastTouchPoll = 0;
    uint32_t lastTouchDebounce = 0;

    // Secret gesture window state
    bool holdWindowArmed = false;
    uint32_t holdStartTime = 0;
    int16_t touchDownX = 0;
    int16_t touchDownY = 0;
    uint8_t holdShakeCount = 0;
    uint32_t lastHoldShakeTime = 0;

    // IMU shake tracking
    uint32_t lastImuPoll = 0;
    uint32_t lastShakeTrigger = 0;
    float prevAx = 0.0f, prevAy = 0.0f, prevAz = 1.0f;
    bool hasPrevAcc = false;

    constexpr uint32_t HOLD_WINDOW_MS = 3000;
    constexpr uint32_t HOLD_SHAKE_DEBOUNCE_MS = 260;

    void handleMenuTouch(int16_t x, int16_t y)
    {
        int16_t mx = 12, my = 60;

        // 1. Dice Count Buttons (1..6)
        int16_t cntW = 46, cntH = 38, cntGap = 7;
        int16_t cntStartX = mx + 14;
        int16_t row1Y = my + 26;
        if (y >= row1Y && y <= row1Y + cntH)
        {
            for (uint8_t i = 1; i <= MAX_DICE; i++)
            {
                int16_t bx = cntStartX + (i - 1) * (cntW + cntGap);
                if (x >= bx && x <= bx + cntW)
                {
                    appState.diceCount = i;
                    if (appState.selectedSlot >= appState.diceCount)
                    {
                        appState.selectedSlot = appState.diceCount - 1;
                    }
                    randomizeAllDice();
                    renderFrame();
                    return;
                }
            }
        }

        // 2. Die Slot Selectors (#1..#6) and "SET ALL"
        int16_t slotW = 41, slotH = 48, slotGap = 4;
        int16_t slotStartX = mx + 12;
        int16_t row2Y = my + 90;
        if (y >= row2Y && y <= row2Y + slotH)
        {
            for (uint8_t i = 0; i < appState.diceCount; i++)
            {
                int16_t bx = slotStartX + i * (slotW + slotGap);
                if (x >= bx && x <= bx + slotW)
                {
                    appState.selectedSlot = i;
                    appState.matchAllMode = false;
                    renderFrame();
                    return;
                }
            }
            int16_t allX = slotStartX + MAX_DICE * (slotW + slotGap);
            if (x >= allX && x <= allX + 52)
            {
                appState.matchAllMode = !appState.matchAllMode;
                renderFrame();
                return;
            }
        }

        // 3. Face Count Buttons (D4..D100)
        int16_t typeW = 74, typeH = 48, typeGap = 7;
        int16_t gridX = mx + 14;
        int16_t gridY = my + 168;
        for (uint8_t i = 0; i < NUM_DICE_TYPES; i++)
        {
            uint8_t col = i % 4;
            uint8_t row = i / 4;
            int16_t bx = gridX + col * (typeW + typeGap);
            int16_t by = gridY + row * (typeH + 8);
            if (x >= bx && x <= bx + typeW && y >= by && y <= by + typeH)
            {
                if (appState.matchAllMode)
                {
                    for (uint8_t s = 0; s < MAX_DICE; s++)
                    {
                        appState.dieTypeIndices[s] = i;
                    }
                }
                else
                {
                    appState.dieTypeIndices[appState.selectedSlot] = i;
                    if (appState.selectedSlot + 1 < appState.diceCount)
                    {
                        appState.selectedSlot++;
                    }
                }
                randomizeAllDice();
                renderFrame();
                return;
            }
        }

        // 4. "APPLY & ROLL" Button
        int16_t doneY = my + 314, doneH = 50;
        if (y >= doneY && y <= doneY + doneH)
        {
            appState.menuOpen = false;
            triggerRoll(false);
            return;
        }
    }

    void onTouchDown(int16_t x, int16_t y)
    {
        recordUserActivity();
        touchDownX = x;
        touchDownY = y;

        // Top-right MENU toggle responds immediately
        if (x >= (LCD_WIDTH - 115) && y <= 60)
        {
            holdWindowArmed = false;
            appState.menuOpen = !appState.menuOpen;
            renderFrame();
            return;
        }

        if (appState.menuOpen)
        {
            holdWindowArmed = false;
            handleMenuTouch(x, y);
            return;
        }

        if (!appState.isRolling)
        {
            holdWindowArmed = true;
            holdStartTime = millis();
            holdShakeCount = 0;
            lastHoldShakeTime = 0;
        }
    }

    void onTouchUp()
    {
        recordUserActivity();
        if (!holdWindowArmed || appState.menuOpen || appState.isRolling)
            return;

        uint32_t elapsed = millis() - holdStartTime;

        // Quick tap (< 450ms) with no shakes -> immediate normal roll
        if (elapsed < 450 && holdShakeCount == 0)
        {
            holdWindowArmed = false;
            triggerRoll(false);
        }
        // If elapsed >= 450ms or shakes started, keep holdWindowArmed open until 3.0s
        // so FT3168 capacitive drop-offs during shaking never cancel the gesture!
    }
}

void initInputSensors()
{
    pinMode(TP_INT, INPUT_PULLUP);
    touch.setPins(-1, TP_INT);
    if (!touch.begin(Wire, 0x38, IIC_SDA, IIC_SCL))
    {
        Serial.println("Warning: Touch controller init failed!");
    }

    if (qmi.begin(Wire, QMI8658_L_SLAVE_ADDRESS, IIC_SDA, IIC_SCL) ||
        qmi.begin(Wire, QMI8658_H_SLAVE_ADDRESS, IIC_SDA, IIC_SCL))
    {
        qmi.configAccelerometer(
            SensorQMI8658::ACC_RANGE_4G,
            SensorQMI8658::ACC_ODR_250Hz,
            SensorQMI8658::LPF_MODE_0);
        qmi.configGyroscope(
            SensorQMI8658::GYR_RANGE_512DPS,
            SensorQMI8658::GYR_ODR_112_1Hz,
            SensorQMI8658::LPF_MODE_0);
        qmi.enableAccelerometer();
        qmi.enableGyroscope();
        appState.imuReady = true;
    }
    else
    {
        Serial.println("Warning: QMI8658 IMU init failed!");
    }
}

void pollTouchInput()
{
    uint32_t now = millis();

    // Evaluate the 3-second hold window once 3000ms have elapsed
    if (holdWindowArmed && !appState.menuOpen && !appState.isRolling)
    {
        if (now - holdStartTime >= HOLD_WINDOW_MS)
        {
            bool secretSuccess = (holdShakeCount >= 3 && holdShakeCount <= 6);
            holdWindowArmed = false;
            holdShakeCount = 0;
            lastShakeTrigger = now;
            // Always roll at 3.0s: max roll if 3-6 shakes, normal random roll otherwise
            triggerRoll(secretSuccess);
            return;
        }
    }

    if (digitalRead(TP_INT) == LOW || (now - lastTouchPoll >= 15))
    {
        lastTouchPoll = now;
        int16_t tx[2], ty[2];
        uint8_t touched = touch.getPoint(tx, ty, 2);

        if (touched > 0)
        {
            if (!touchActive && (now - lastTouchDebounce > 100))
            {
                touchActive = true;
                lastTouchDebounce = now;
                onTouchDown(tx[0], ty[0]);
            }
        }
        else
        {
            if (touchActive)
            {
                touchActive = false;
                lastTouchDebounce = now;
                onTouchUp();
            }
        }
    }
}

void pollImuShake()
{
    if (!appState.imuReady)
        return;

    uint32_t now = millis();
    if (now - lastImuPoll < 10)
        return;
    lastImuPoll = now;

    float ax = 0, ay = 0, az = 0;
    float gx = 0, gy = 0, gz = 0;

    if (qmi.getAccelerometer(ax, ay, az))
    {
        qmi.getGyroscope(gx, gy, gz);
        harvestImuEntropy(ax, ay, az, gx, gy, gz);

        if (!hasPrevAcc)
        {
            prevAx = ax;
            prevAy = ay;
            prevAz = az;
            hasPrevAcc = true;
            return;
        }

        float dx = ax - prevAx;
        float dy = ay - prevAy;
        float dz = az - prevAz;
        float jerk = sqrtf(dx * dx + dy * dy + dz * dz);

        prevAx = ax;
        prevAy = ay;
        prevAz = az;

        float magnitude = sqrtf(ax * ax + ay * ay + az * az);
        float netG = fabsf(magnitude - 1.0f);

        if (appState.menuOpen || appState.isRolling)
            return;

        // Sensitive threshold while the 3-second hold window is armed
        float jerkThresh = holdWindowArmed ? 0.38f : SHAKE_JERK_THRESHOLD;
        float magThresh = holdWindowArmed ? 0.28f : SHAKE_MAG_THRESHOLD;

        bool shakeDetected = (jerk > jerkThresh || netG > magThresh);
        if (!shakeDetected)
            return;

        if (holdWindowArmed)
        {
            if (now - lastHoldShakeTime >= HOLD_SHAKE_DEBOUNCE_MS)
            {
                lastHoldShakeTime = now;
                if (holdShakeCount < 10)
                {
                    holdShakeCount++;
                }
            }
        }
        else if (now - lastShakeTrigger >= 1200)
        {
            lastShakeTrigger = now;
            triggerRoll(false);
        }
    }
}

void powerDownImu()
{
    if (appState.imuReady)
    {
        qmi.powerDown();
    }
}