#pragma once

#include <Arduino.h>

// ============================================================================
// Waveshare ESP32-S3-Touch-AMOLED-1.8 Pin Definitions
// ============================================================================
constexpr uint8_t LCD_SDIO0 = 4;
constexpr uint8_t LCD_SDIO1 = 5;
constexpr uint8_t LCD_SDIO2 = 6;
constexpr uint8_t LCD_SDIO3 = 7;
constexpr uint8_t LCD_SCLK = 11;
constexpr uint8_t LCD_CS = 12;
constexpr int16_t LCD_WIDTH = 368;
constexpr int16_t LCD_HEIGHT = 448;

constexpr uint8_t IIC_SDA = 15;
constexpr uint8_t IIC_SCL = 14;
constexpr uint8_t TP_INT = 21;
constexpr uint8_t BOOT_BTN = 0;
constexpr uint8_t BAT_ADC = 1; // Onboard 2:1 voltage divider on GPIO 1

// TCA9554 I/O Expander Registers & Pins
constexpr uint8_t TCA9554_ADDR = 0x20;
constexpr uint8_t TCA9554_REG_OUT = 0x01;
constexpr uint8_t TCA9554_REG_CFG = 0x03;
constexpr uint8_t EXIO_LCD_RESET = 1;
constexpr uint8_t EXIO_TP_RESET = 2;

// ============================================================================
// UI Color Palette (RGB565)
// ============================================================================
constexpr uint16_t COL_BG = 0x0841;          // Deep Charcoal
constexpr uint16_t COL_HEADER = 0x10A2;      // Slate Bar
constexpr uint16_t COL_CARD = 0x18E3;        // Card Fill
constexpr uint16_t COL_CARD_ACTIVE = 0x2268; // Highlighted Die
constexpr uint16_t COL_BORDER = 0x39E7;      // Subtle Border
constexpr uint16_t COL_ACCENT = 0x05BF;      // Electric Cyan
constexpr uint16_t COL_ACCENT_DARK = 0x0330; // Dark Cyan
constexpr uint16_t COL_GOLD = 0xFEA0;        // Critical / High Roll
constexpr uint16_t COL_CRIMSON = 0xE8E4;     // Nat 1 / Low Roll
constexpr uint16_t COL_GREEN = 0x07E0;       // Healthy Battery
constexpr uint16_t COL_TEXT = 0xFFFF;        // Pure White
constexpr uint16_t COL_MUTED = 0x9CD3;       // Muted Gray

// ============================================================================
// Dice & Timing Constants
// ============================================================================
constexpr uint8_t DICE_TYPES[] = {4, 6, 8, 10, 12, 20, 100};
constexpr uint8_t NUM_DICE_TYPES = sizeof(DICE_TYPES) / sizeof(DICE_TYPES[0]);
constexpr uint8_t MAX_DICE = 6;

constexpr unsigned long ROLL_DURATION_MS = 1150;
constexpr uint32_t AUTO_SLEEP_MS = 180000; // 3 minutes idle timeout

constexpr float SHAKE_MAG_THRESHOLD = 0.55f;
constexpr float SHAKE_JERK_THRESHOLD = 0.75f;

// ============================================================================
// Shared Application State
// ============================================================================
struct DiceAppState
{
    uint8_t diceCount = 2;
    uint8_t dieTypeIndices[MAX_DICE] = {1, 1, 1, 1, 1, 1}; // Default: D6
    uint8_t selectedSlot = 0;
    bool matchAllMode = false;

    uint8_t diceValues[MAX_DICE] = {1, 1, 1, 1, 1, 1};
    int16_t diceOffsetX[MAX_DICE] = {0};
    int16_t diceOffsetY[MAX_DICE] = {0};
    float diceAngle[MAX_DICE] = {0.0f};

    // 3D Euler orientation & spin velocities
    float rotX[MAX_DICE] = {0.0f};
    float rotY[MAX_DICE] = {0.0f};
    float rotZ[MAX_DICE] = {0.0f};
    float velX[MAX_DICE] = {0.0f};
    float velY[MAX_DICE] = {0.0f};
    float velZ[MAX_DICE] = {0.0f};

    bool isRolling = false;
    bool forceMaxRoll = false;
    bool menuOpen = false;
    bool imuReady = false;

    float batteryVoltage = 4.20f;
    uint8_t batteryPercent = 100;
};

extern DiceAppState appState;