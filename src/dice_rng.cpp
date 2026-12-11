#include "dice_rng.h"
#include "display_ui.h"
#include "power_mgmt.h"
#include <esp_random.h>
#include <esp_timer.h>
#include <bootloader_random.h>

DiceAppState appState;

namespace {
    uint32_t imuEntropyPool = 0;
    unsigned long rollStartTime = 0;
    unsigned long lastStepTime = 0;

    inline uint32_t rotl32(uint32_t x, uint8_t r) {
        return (x << r) | (x >> (32 - r));
    }
}

void initDiceRng() {
    bootloader_random_enable();
    imuEntropyPool = esp_random() ^ (uint32_t)esp_timer_get_time();
    randomizeAllDice();
}

void harvestImuEntropy(float ax, float ay, float az, float gx, float gy, float gz) {
    uint32_t bax, bay, baz, bgx, bgy, bgz;
    memcpy(&bax, &ax, sizeof(float));
    memcpy(&bay, &ay, sizeof(float));
    memcpy(&baz, &az, sizeof(float));
    memcpy(&bgx, &gx, sizeof(float));
    memcpy(&bgy, &gy, sizeof(float));
    memcpy(&bgz, &gz, sizeof(float));

    uint32_t rawSample = bax ^ rotl32(bay, 7) ^ rotl32(baz, 13) ^
                         rotl32(bgx, 19) ^ rotl32(bgy, 23) ^ rotl32(bgz, 29) ^
                         (uint32_t)esp_timer_get_time();

    imuEntropyPool = rotl32(imuEntropyPool, 5) ^ rawSample;
}

uint8_t rollTrueRandom(uint8_t sides) {
    uint32_t range = (uint32_t)sides;
    uint32_t limit = UINT32_MAX - (UINT32_MAX % range);
    uint32_t r;
    do {
        imuEntropyPool = rotl32(imuEntropyPool, 7) ^ (uint32_t)esp_timer_get_time();
        r = esp_random() ^ imuEntropyPool;
    } while (r >= limit);
    return (uint8_t)((r % range) + 1);
}

void randomizeAllDice() {
    for (uint8_t i = 0; i < appState.diceCount; i++) {
        uint8_t sides = DICE_TYPES[appState.dieTypeIndices[i]];
        appState.diceValues[i] = rollTrueRandom(sides);
    }
}

void triggerRoll(bool forceMax) {
    if (appState.menuOpen) return;
    recordUserActivity();
    appState.forceMaxRoll = forceMax;
    appState.isRolling = true;
    rollStartTime = millis();
    lastStepTime = 0;
}

void updateRollAnimation() {
    if (!appState.isRolling) return;

    unsigned long now = millis();
    unsigned long elapsed = now - rollStartTime;

    if (elapsed >= ROLL_DURATION_MS) {
        appState.isRolling = false;
        for (uint8_t i = 0; i < MAX_DICE; i++) {
            appState.diceOffsetX[i] = 0;
            appState.diceOffsetY[i] = 0;
            appState.diceAngle[i] = 0.0f;
        }
        if (appState.forceMaxRoll) {
            for (uint8_t i = 0; i < appState.diceCount; i++) {
                appState.diceValues[i] = DICE_TYPES[appState.dieTypeIndices[i]];
            }
            appState.forceMaxRoll = false;
        } else {
            randomizeAllDice();
        }
        renderFrame();
        return;
    }

    float progress = (float)elapsed / (float)ROLL_DURATION_MS;
    uint32_t stepInterval = 35 + (uint32_t)(185.0f * progress * progress);

    if (now - lastStepTime >= stepInterval) {
        lastStepTime = now;
        float damping = 1.0f - progress;

        for (uint8_t i = 0; i < appState.diceCount; i++) {
            uint8_t sides = DICE_TYPES[appState.dieTypeIndices[i]];
            appState.diceValues[i] = rollTrueRandom(sides);

            int16_t maxShake = (int16_t)(16.0f * damping);
            if (maxShake > 0) {
                appState.diceOffsetX[i] = (int16_t)(esp_random() % (maxShake * 2 + 1)) - maxShake;
                appState.diceOffsetY[i] = (int16_t)(esp_random() % (maxShake * 2 + 1)) - maxShake;
            } else {
                appState.diceOffsetX[i] = 0;
                appState.diceOffsetY[i] = 0;
            }

            float maxAngle = 0.65f * damping;
            float randNorm = ((float)(esp_random() % 200) / 100.0f) - 1.0f;
            appState.diceAngle[i] = randNorm * maxAngle;
        }
        renderFrame();
    }
}

void buildHeaderLabel(char *out, size_t len) {
    bool allSame = true;
    for (uint8_t i = 1; i < appState.diceCount; i++) {
        if (appState.dieTypeIndices[i] != appState.dieTypeIndices[0]) {
            allSame = false;
            break;
        }
    }

    if (allSame) {
        snprintf(out, len, "%d x D%d", appState.diceCount, DICE_TYPES[appState.dieTypeIndices[0]]);
        return;
    }

    out[0] = '\0';
    size_t pos = 0;
    for (uint8_t t = 0; t < NUM_DICE_TYPES; t++) {
        uint8_t count = 0;
        for (uint8_t i = 0; i < appState.diceCount; i++) {
            if (appState.dieTypeIndices[i] == t) count++;
        }
        if (count > 0) {
            int written = 0;
            if (pos > 0 && pos < len - 1) {
                out[pos++] = '+';
                out[pos] = '\0';
            }
            if (count > 1) {
                written = snprintf(out + pos, len - pos, "%dD%d", count, DICE_TYPES[t]);
            } else {
                written = snprintf(out + pos, len - pos, "D%d", DICE_TYPES[t]);
            }
            if (written > 0) pos += written;
            if (pos >= len - 4) break;
        }
    }
}
