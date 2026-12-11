#include "dice_rng.h"
#include "display_ui.h"
#include "power_mgmt.h"
#include <esp_random.h>
#include <esp_timer.h>
#include <bootloader_random.h>

DiceAppState appState;

namespace
{
    uint32_t imuEntropyPool = 0;
    unsigned long rollStartTime = 0;
    unsigned long lastFrameTime = 0;
    unsigned long lastNumberShuffleTime = 0;

    inline uint32_t rotl32(uint32_t x, uint8_t r)
    {
        return (x << r) | (x >> (32 - r));
    }

    float randSignedFloat(float minAbs, float maxAbs)
    {
        float mag = minAbs + ((float)(esp_random() % 1000) / 1000.0f) * (maxAbs - minAbs);
        return (esp_random() & 1) ? mag : -mag;
    }

    float wrapAnglePi(float a)
    {
        while (a > PI)
            a -= 2.0f * PI;
        while (a < -PI)
            a += 2.0f * PI;
        return a;
    }
}

void initDiceRng()
{
    bootloader_random_enable();
    imuEntropyPool = esp_random() ^ (uint32_t)esp_timer_get_time();
    randomizeAllDice();
}

void harvestImuEntropy(float ax, float ay, float az, float gx, float gy, float gz)
{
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

uint8_t rollTrueRandom(uint8_t sides)
{
    uint32_t range = (uint32_t)sides;
    uint32_t limit = UINT32_MAX - (UINT32_MAX % range);
    uint32_t r;
    do
    {
        imuEntropyPool = rotl32(imuEntropyPool, 7) ^ (uint32_t)esp_timer_get_time();
        r = esp_random() ^ imuEntropyPool;
    } while (r >= limit);
    return (uint8_t)((r % range) + 1);
}

void randomizeAllDice()
{
    for (uint8_t i = 0; i < appState.diceCount; i++)
    {
        uint8_t sides = DICE_TYPES[appState.dieTypeIndices[i]];
        appState.diceValues[i] = rollTrueRandom(sides);
        appState.rotX[i] = 0.0f;
        appState.rotY[i] = 0.0f;
        appState.rotZ[i] = 0.0f;
    }
}

void triggerRoll(bool forceMax)
{
    if (appState.menuOpen)
        return;
    recordUserActivity();
    appState.forceMaxRoll = forceMax;
    appState.isRolling = true;
    rollStartTime = millis();
    lastFrameTime = rollStartTime;
    lastNumberShuffleTime = 0;

    // Assign random 3D tumbling spin rates for each die
    for (uint8_t i = 0; i < appState.diceCount; i++)
    {
        appState.velX[i] = randSignedFloat(9.0f, 15.0f);
        appState.velY[i] = randSignedFloat(9.0f, 15.0f);
        appState.velZ[i] = randSignedFloat(6.0f, 12.0f);
    }
}

void updateRollAnimation()
{
    if (!appState.isRolling)
        return;

    unsigned long now = millis();
    unsigned long elapsed = now - rollStartTime;

    if (elapsed >= ROLL_DURATION_MS)
    {
        appState.isRolling = false;
        for (uint8_t i = 0; i < MAX_DICE; i++)
        {
            appState.diceOffsetX[i] = 0;
            appState.diceOffsetY[i] = 0;
            appState.diceAngle[i] = 0.0f;
            appState.rotX[i] = 0.0f;
            appState.rotY[i] = 0.0f;
            appState.rotZ[i] = 0.0f;
        }
        if (appState.forceMaxRoll)
        {
            for (uint8_t i = 0; i < appState.diceCount; i++)
            {
                appState.diceValues[i] = DICE_TYPES[appState.dieTypeIndices[i]];
            }
            appState.forceMaxRoll = false;
        }
        else
        {
            randomizeAllDice();
        }
        renderFrame();
        return;
    }

    // Target ~60 FPS smooth 3D rotation
    if (now - lastFrameTime < 16)
        return;
    float dt = (now - lastFrameTime) / 1000.0f;
    lastFrameTime = now;

    float progress = (float)elapsed / (float)ROLL_DURATION_MS;
    float damping = 1.0f - progress;

    // Shuffle displayed face values periodically during the tumble
    uint32_t shuffleInterval = 45 + (uint32_t)(160.0f * progress * progress);
    bool shuffleValues = (now - lastNumberShuffleTime >= shuffleInterval);
    if (shuffleValues)
    {
        lastNumberShuffleTime = now;
    }

    for (uint8_t i = 0; i < appState.diceCount; i++)
    {
        if (shuffleValues)
        {
            uint8_t sides = DICE_TYPES[appState.dieTypeIndices[i]];
            appState.diceValues[i] = rollTrueRandom(sides);
        }

        // Advance 3D rotation angles with quadratic ease-out deceleration
        float speedScale = damping * damping;
        appState.rotX[i] = wrapAnglePi(appState.rotX[i] + appState.velX[i] * speedScale * dt);
        appState.rotY[i] = wrapAnglePi(appState.rotY[i] + appState.velY[i] * speedScale * dt);
        appState.rotZ[i] = wrapAnglePi(appState.rotZ[i] + appState.velZ[i] * speedScale * dt);

        // Smoothly align face forward during the final 25% of the roll
        if (progress > 0.75f)
        {
            float settle = (progress - 0.75f) / 0.25f;
            float keep = 1.0f - (settle * settle);
            appState.rotX[i] *= keep;
            appState.rotY[i] *= keep;
            appState.rotZ[i] *= keep;
        }

        // Subtle table bounce arc
        float bounce = fabsf(sinf(progress * PI * 3.0f)) * damping * 14.0f;
        appState.diceOffsetY[i] = -(int16_t)bounce;
        appState.diceOffsetX[i] = (int16_t)(sinf(progress * PI * 4.0f + i) * damping * 6.0f);
    }

    renderFrame();
}

void buildHeaderLabel(char *out, size_t len)
{
    bool allSame = true;
    for (uint8_t i = 1; i < appState.diceCount; i++)
    {
        if (appState.dieTypeIndices[i] != appState.dieTypeIndices[0])
        {
            allSame = false;
            break;
        }
    }

    if (allSame)
    {
        snprintf(out, len, "%d x D%d", appState.diceCount, DICE_TYPES[appState.dieTypeIndices[0]]);
        return;
    }

    out[0] = '\0';
    size_t pos = 0;
    for (uint8_t t = 0; t < NUM_DICE_TYPES; t++)
    {
        uint8_t count = 0;
        for (uint8_t i = 0; i < appState.diceCount; i++)
        {
            if (appState.dieTypeIndices[i] == t)
                count++;
        }
        if (count > 0)
        {
            int written = 0;
            if (pos > 0 && pos < len - 1)
            {
                out[pos++] = '+';
                out[pos] = '\0';
            }
            if (count > 1)
            {
                written = snprintf(out + pos, len - pos, "%dD%d", count, DICE_TYPES[t]);
            }
            else
            {
                written = snprintf(out + pos, len - pos, "D%d", DICE_TYPES[t]);
            }
            if (written > 0)
                pos += written;
            if (pos >= len - 4)
                break;
        }
    }
}