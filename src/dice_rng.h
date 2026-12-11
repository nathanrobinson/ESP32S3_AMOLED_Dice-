#pragma once

#include "config.h"

void initDiceRng();
void harvestImuEntropy(float ax, float ay, float az, float gx, float gy, float gz);
uint8_t rollTrueRandom(uint8_t sides);
void randomizeAllDice();

void triggerRoll(bool forceMax = false);
void updateRollAnimation();
void buildHeaderLabel(char *out, size_t len);
