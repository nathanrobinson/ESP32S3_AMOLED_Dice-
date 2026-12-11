#include "display_ui.h"
#include "dice_rng.h"
#include <Arduino_GFX_Library.h>

namespace
{
    Arduino_DataBus *bus = new Arduino_ESP32QSPI(
        LCD_CS, LCD_SCLK, LCD_SDIO0, LCD_SDIO1, LCD_SDIO2, LCD_SDIO3);

    Arduino_SH8601 *output_display = new Arduino_SH8601(
        bus, GFX_NOT_DEFINED, 0, LCD_WIDTH, LCD_HEIGHT);

    Arduino_Canvas *gfx = new Arduino_Canvas(LCD_WIDTH, LCD_HEIGHT, output_display);

    void drawRotatedPolygon(int16_t cx, int16_t cy, int16_t radius, uint8_t sides, float angleRad, uint16_t fillCol, uint16_t borderCol)
    {
        int16_t px[8], py[8];
        if (sides > 8)
            sides = 8;

        for (uint8_t i = 0; i < sides; i++)
        {
            float theta = angleRad + (2.0f * PI * i) / sides - (PI / 2.0f);
            px[i] = cx + (int16_t)(cosf(theta) * radius);
            py[i] = cy + (int16_t)(sinf(theta) * radius);
        }

        for (uint8_t i = 1; i < sides - 1; i++)
        {
            gfx->fillTriangle(px[0], py[0], px[i], py[i], px[i + 1], py[i + 1], fillCol);
        }
        for (uint8_t i = 0; i < sides; i++)
        {
            uint8_t next = (i + 1) % sides;
            gfx->drawLine(px[i], py[i], px[next], py[next], borderCol);
            gfx->drawLine(px[i] + 1, py[i], px[next] + 1, py[next], borderCol);
        }
    }

    void drawD4Pips(int16_t cx, int16_t cy, int16_t radius, uint8_t val, uint16_t pipColor)
    {
        int16_t triY = cy + 6;
        int16_t r = max(3, radius / 11);

        auto pip = [&](int16_t dx, int16_t dy)
        {
            gfx->fillCircle(cx + dx, triY + dy, r, pipColor);
        };

        if (val == 1)
        {
            pip(0, 0);
        }
        else if (val == 2)
        {
            int16_t dx = (int16_t)(radius * 0.28f);
            int16_t dy = (int16_t)(radius * 0.14f);
            pip(-dx, dy);
            pip(dx, dy);
        }
        else if (val == 3)
        {
            int16_t topY = -(int16_t)(radius * 0.44f);
            int16_t botY = (int16_t)(radius * 0.28f);
            int16_t botX = (int16_t)(radius * 0.40f);
            pip(0, topY);
            pip(-botX, botY);
            pip(botX, botY);
        }
        else if (val == 4)
        {
            int16_t topY = -(int16_t)(radius * 0.50f);
            int16_t botY = (int16_t)(radius * 0.32f);
            int16_t botX = (int16_t)(radius * 0.46f);
            pip(0, topY);
            pip(-botX, botY);
            pip(botX, botY);
            pip(0, (int16_t)(radius * 0.04f));
        }
    }

    void drawD6Pips(int16_t cx, int16_t cy, int16_t boxSize, uint8_t val, uint16_t pipColor)
    {
        int16_t offset = boxSize / 4;
        int16_t r = max(3, boxSize / 12);

        auto pip = [&](int16_t dx, int16_t dy)
        {
            gfx->fillCircle(cx + dx, cy + dy, r, pipColor);
        };

        if (val == 1 || val == 3 || val == 5)
            pip(0, 0);
        if (val >= 2)
        {
            pip(-offset, -offset);
            pip(offset, offset);
        }
        if (val >= 4)
        {
            pip(offset, -offset);
            pip(-offset, offset);
        }
        if (val == 6)
        {
            pip(-offset, 0);
            pip(offset, 0);
        }
    }

    void drawSingleDie(int16_t cx, int16_t cy, int16_t size, uint8_t sides, uint8_t value, float angle, bool showTag)
    {
        uint16_t fillCol = appState.isRolling ? COL_CARD_ACTIVE : COL_CARD;
        uint16_t borderCol = appState.isRolling ? COL_ACCENT : COL_BORDER;
        uint16_t numCol = COL_TEXT;

        if (!appState.isRolling)
        {
            if (value == sides)
            {
                borderCol = COL_GOLD;
                numCol = COL_GOLD;
            }
            else if (value == 1)
            {
                borderCol = COL_CRIMSON;
                numCol = COL_CRIMSON;
            }
        }

        int16_t radius = size / 2;

        if (sides == 4)
        {
            drawRotatedPolygon(cx, cy + 6, radius, 3, angle, fillCol, borderCol);
        }
        else if (sides == 6)
        {
            int16_t half = (int16_t)(size * 0.42f);
            if (appState.isRolling && fabsf(angle) > 0.02f)
            {
                drawRotatedPolygon(cx, cy, (int16_t)(half * 1.35f), 4, angle + PI / 4.0f, fillCol, borderCol);
            }
            else
            {
                gfx->fillRoundRect(cx - half, cy - half, half * 2, half * 2, 12, fillCol);
                gfx->drawRoundRect(cx - half, cy - half, half * 2, half * 2, 12, borderCol);
                gfx->drawRoundRect(cx - half + 1, cy - half + 1, half * 2 - 2, half * 2 - 2, 11, borderCol);
            }
        }
        else if (sides == 8)
        {
            drawRotatedPolygon(cx, cy, radius, 4, angle, fillCol, borderCol);
        }
        else if (sides == 10 || sides == 100)
        {
            drawRotatedPolygon(cx, cy, radius, 5, angle, fillCol, borderCol);
        }
        else if (sides == 12)
        {
            drawRotatedPolygon(cx, cy, radius, 6, angle, fillCol, borderCol);
        }
        else
        { // D20
            drawRotatedPolygon(cx, cy, radius, 6, angle + PI / 6.0f, fillCol, borderCol);
        }

        if ((sides == 4 || sides == 6) && !appState.isRolling)
        {
            if (sides == 4)
            {
                drawD4Pips(cx, cy, radius, value, numCol);
            }
            else
            {
                drawD6Pips(cx, cy, (int16_t)(size * 0.84f), value, numCol);
            }
        }
        else
        {
            char buf[8];
            if (sides == 100 && value == 100)
            {
                snprintf(buf, sizeof(buf), "100");
            }
            else if (sides == 100)
            {
                snprintf(buf, sizeof(buf), "%02d", value);
            }
            else
            {
                snprintf(buf, sizeof(buf), "%d", value);
            }

            uint8_t textSize = (size >= 130) ? 4 : (size >= 95 ? 3 : 2);
            if (strlen(buf) >= 3 && textSize > 2)
                textSize--;

            gfx->setTextSize(textSize);
            gfx->setTextColor(numCol);
            int16_t x1, y1;
            uint16_t w, h;
            gfx->getTextBounds(buf, 0, 0, &x1, &y1, &w, &h);
            int16_t yOffset = (sides == 4) ? 10 : 0;
            gfx->setCursor(cx - (w / 2), cy - (h / 2) + yOffset);
            gfx->print(buf);
        }

        if (showTag && !appState.isRolling)
        {
            char tag[8];
            snprintf(tag, sizeof(tag), "D%d", sides);
            gfx->setTextSize(1);
            gfx->setTextColor(COL_MUTED);
            int16_t x1, y1;
            uint16_t w, h;
            gfx->getTextBounds(tag, 0, 0, &x1, &y1, &w, &h);
            gfx->setCursor(cx - (w / 2), cy + radius - 14);
            gfx->print(tag);
        }
    }

    void drawBatteryIndicator()
    {
        int16_t bx = 196, by = 13, bw = 28, bh = 14;

        uint16_t batCol = COL_GREEN;
        if (appState.batteryPercent <= 20)
        {
            batCol = COL_CRIMSON;
        }
        else if (appState.batteryPercent <= 45)
        {
            batCol = COL_GOLD;
        }

        // Battery outline & positive terminal nub
        gfx->drawRoundRect(bx, by, bw, bh, 3, COL_MUTED);
        gfx->fillRect(bx + bw, by + 4, 2, bh - 8, COL_MUTED);

        // Proportional fill bar inside battery outline
        int16_t maxFillW = bw - 4;
        int16_t fillW = (maxFillW * appState.batteryPercent) / 100;
        if (fillW > 0)
        {
            gfx->fillRect(bx + 2, by + 2, fillW, bh - 4, batCol);
        }

        // Percentage & Voltage readout directly below the icon
        char batBuf[16];
        snprintf(batBuf, sizeof(batBuf), "%u%% %.1fV", appState.batteryPercent, appState.batteryVoltage);
        gfx->setTextSize(1);
        gfx->setTextColor(COL_MUTED);
        gfx->setCursor(bx - 12, by + bh + 5);
        gfx->print(batBuf);
    }

    void drawMainScreen()
    {
        gfx->fillScreen(COL_BG);

        // Top Header Bar
        gfx->fillRect(0, 0, LCD_WIDTH, 54, COL_HEADER);
        gfx->drawFastHLine(0, 54, LCD_WIDTH, COL_BORDER);

        char cfgLabel[24];
        buildHeaderLabel(cfgLabel, sizeof(cfgLabel));
        gfx->setTextSize(strlen(cfgLabel) > 10 ? 1 : 2);
        gfx->setTextColor(COL_ACCENT);
        gfx->setCursor(14, strlen(cfgLabel) > 10 ? 23 : 19);
        gfx->print(cfgLabel);

        // Battery Indicator (Center-Right)
        drawBatteryIndicator();

        // Menu Button
        gfx->fillRoundRect(LCD_WIDTH - 106, 10, 92, 34, 8, appState.menuOpen ? COL_ACCENT : COL_CARD);
        gfx->drawRoundRect(LCD_WIDTH - 106, 10, 92, 34, 8, COL_ACCENT);
        gfx->setTextSize(2);
        gfx->setTextColor(appState.menuOpen ? COL_BG : COL_TEXT);
        gfx->setCursor(LCD_WIDTH - 85, 19);
        gfx->print("MENU");

        bool isMixed = false;
        for (uint8_t i = 1; i < appState.diceCount; i++)
        {
            if (appState.dieTypeIndices[i] != appState.dieTypeIndices[0])
            {
                isMixed = true;
                break;
            }
        }

        int16_t areaTop = 64;
        int16_t areaBottom = 376;
        int16_t areaHeight = areaBottom - areaTop;

        uint8_t cols = (appState.diceCount == 1) ? 1 : 2;
        uint8_t rows = (appState.diceCount + cols - 1) / cols;
        int16_t cellW = LCD_WIDTH / cols;
        int16_t cellH = areaHeight / rows;
        int16_t dieSize = min(cellW, cellH) - 18;
        if (dieSize > 165)
            dieSize = 165;

        uint16_t totalSum = 0;
        for (uint8_t i = 0; i < appState.diceCount; i++)
        {
            totalSum += appState.diceValues[i];
            uint8_t r = i / cols;
            uint8_t c = i % cols;

            int16_t rowCount = (r == rows - 1 && (appState.diceCount % cols != 0)) ? (appState.diceCount % cols) : cols;
            int16_t rowCellW = LCD_WIDTH / rowCount;

            int16_t cx = (c * rowCellW) + (rowCellW / 2) + appState.diceOffsetX[i];
            int16_t cy = areaTop + (r * cellH) + (cellH / 2) + appState.diceOffsetY[i];

            uint8_t sides = DICE_TYPES[appState.dieTypeIndices[i]];
            drawSingleDie(cx, cy, dieSize, sides, appState.diceValues[i], appState.diceAngle[i], isMixed);
        }

        // Bottom Footer
        gfx->fillRect(0, 382, LCD_WIDTH, 66, COL_HEADER);
        gfx->drawFastHLine(0, 382, LCD_WIDTH, COL_BORDER);

        if (appState.isRolling)
        {
            gfx->setTextSize(2);
            gfx->setTextColor(COL_ACCENT);
            gfx->setCursor(124, 407);
            gfx->print("ROLLING...");
        }
        else
        {
            char totalBuf[24];
            snprintf(totalBuf, sizeof(totalBuf), "TOTAL: %u", totalSum);
            gfx->setTextSize(3);
            gfx->setTextColor(COL_TEXT);
            int16_t x1, y1;
            uint16_t w, h;
            gfx->getTextBounds(totalBuf, 0, 0, &x1, &y1, &w, &h);
            gfx->setCursor((LCD_WIDTH - w) / 2, 392);
            gfx->print(totalBuf);

            const char *promptText = appState.imuReady ? "TAP OR SHAKE TO ROLL" : "TAP ANYWHERE TO ROLL";
            gfx->setTextSize(1);
            gfx->setTextColor(COL_MUTED);
            gfx->getTextBounds(promptText, 0, 0, &x1, &y1, &w, &h);
            gfx->setCursor((LCD_WIDTH - w) / 2, 426);
            gfx->print(promptText);
        }
    }

    void drawMenuOverlay()
    {
        int16_t mx = 12, my = 60, mw = LCD_WIDTH - 24, mh = 380;
        gfx->fillRoundRect(mx, my, mw, mh, 16, COL_HEADER);
        gfx->drawRoundRect(mx, my, mw, mh, 16, COL_ACCENT);

        // 1. Number of Active Dice (1 - 6)
        gfx->setTextSize(1);
        gfx->setTextColor(COL_MUTED);
        gfx->setCursor(mx + 14, my + 12);
        gfx->print("1. HOW MANY DICE");

        int16_t cntW = 46, cntH = 38, cntGap = 7;
        int16_t cntStartX = mx + 14;
        int16_t row1Y = my + 26;

        for (uint8_t i = 1; i <= MAX_DICE; i++)
        {
            int16_t bx = cntStartX + (i - 1) * (cntW + cntGap);
            bool selected = (appState.diceCount == i);
            gfx->fillRoundRect(bx, row1Y, cntW, cntH, 8, selected ? COL_ACCENT : COL_CARD);
            gfx->drawRoundRect(bx, row1Y, cntW, cntH, 8, selected ? COL_ACCENT : COL_BORDER);

            char numStr[4];
            snprintf(numStr, sizeof(numStr), "%d", i);
            gfx->setTextSize(2);
            gfx->setTextColor(selected ? COL_BG : COL_TEXT);
            gfx->setCursor(bx + 17, row1Y + 11);
            gfx->print(numStr);
        }

        // 2. Select Die Slot (#1..#N) or "SET ALL"
        gfx->setTextSize(1);
        gfx->setTextColor(COL_MUTED);
        gfx->setCursor(mx + 14, my + 76);
        gfx->print("2. SELECT DIE SLOT (OR ALL)");

        int16_t slotW = 41, slotH = 48, slotGap = 4;
        int16_t slotStartX = mx + 12;
        int16_t row2Y = my + 90;

        for (uint8_t i = 0; i < MAX_DICE; i++)
        {
            int16_t bx = slotStartX + i * (slotW + slotGap);
            bool active = (i < appState.diceCount);
            bool isTarget = active && (!appState.matchAllMode && appState.selectedSlot == i);

            uint16_t fill = !active ? COL_BG : (isTarget ? COL_ACCENT : COL_CARD);
            uint16_t border = !active ? COL_BORDER : (isTarget || appState.matchAllMode ? COL_ACCENT : COL_BORDER);

            gfx->fillRoundRect(bx, row2Y, slotW, slotH, 7, fill);
            gfx->drawRoundRect(bx, row2Y, slotW, slotH, 7, border);

            char idxStr[4];
            snprintf(idxStr, sizeof(idxStr), "#%d", i + 1);
            gfx->setTextSize(1);
            gfx->setTextColor(!active ? COL_BORDER : (isTarget ? COL_BG : COL_MUTED));
            gfx->setCursor(bx + 14, row2Y + 7);
            gfx->print(idxStr);

            char faceStr[8];
            if (active)
            {
                snprintf(faceStr, sizeof(faceStr), "D%d", DICE_TYPES[appState.dieTypeIndices[i]]);
            }
            else
            {
                snprintf(faceStr, sizeof(faceStr), "--");
            }
            gfx->setTextSize(1);
            gfx->setTextColor(!active ? COL_BORDER : (isTarget ? COL_BG : COL_TEXT));
            int16_t x1, y1;
            uint16_t w, h;
            gfx->getTextBounds(faceStr, 0, 0, &x1, &y1, &w, &h);
            gfx->setCursor(bx + (slotW - w) / 2, row2Y + 26);
            gfx->print(faceStr);
        }

        // "SET ALL" Quick-Match Pill
        int16_t allX = slotStartX + MAX_DICE * (slotW + slotGap);
        int16_t allW = 48;
        gfx->fillRoundRect(allX, row2Y, allW, slotH, 7, appState.matchAllMode ? COL_GOLD : COL_CARD);
        gfx->drawRoundRect(allX, row2Y, allW, slotH, 7, COL_GOLD);
        gfx->setTextSize(1);
        gfx->setTextColor(appState.matchAllMode ? COL_BG : COL_GOLD);
        gfx->setCursor(allX + 14, row2Y + 12);
        gfx->print("SET");
        gfx->setCursor(allX + 14, row2Y + 26);
        gfx->print("ALL");

        // 3. Assign Face Count (D4..D100)
        gfx->setTextSize(1);
        gfx->setTextColor(COL_MUTED);
        gfx->setCursor(mx + 14, my + 152);
        if (appState.matchAllMode)
        {
            gfx->print("3. SET FACES FOR ALL ACTIVE DICE");
        }
        else
        {
            char step3Buf[36];
            snprintf(step3Buf, sizeof(step3Buf), "3. SET FACES FOR DIE #%d", appState.selectedSlot + 1);
            gfx->print(step3Buf);
        }

        int16_t typeW = 74, typeH = 48, typeGap = 7;
        int16_t gridX = mx + 14;
        int16_t gridY = my + 168;

        uint8_t activeTypeIdx = appState.dieTypeIndices[appState.selectedSlot];

        for (uint8_t i = 0; i < NUM_DICE_TYPES; i++)
        {
            uint8_t col = i % 4;
            uint8_t row = i / 4;
            int16_t bx = gridX + col * (typeW + typeGap);
            int16_t by = gridY + row * (typeH + 8);
            bool selected = (!appState.matchAllMode && activeTypeIdx == i);

            gfx->fillRoundRect(bx, by, typeW, typeH, 8, selected ? COL_ACCENT : COL_CARD);
            gfx->drawRoundRect(bx, by, typeW, typeH, 8, selected ? COL_ACCENT : COL_BORDER);

            char label[8];
            snprintf(label, sizeof(label), "D%d", DICE_TYPES[i]);
            gfx->setTextSize(2);
            gfx->setTextColor(selected ? COL_BG : COL_TEXT);

            int16_t x1, y1;
            uint16_t w, h;
            gfx->getTextBounds(label, 0, 0, &x1, &y1, &w, &h);
            gfx->setCursor(bx + (typeW - w) / 2, by + (typeH - h) / 2);
            gfx->print(label);
        }

        // Done / Roll Button
        int16_t doneX = mx + 18, doneY = my + 314, doneW = mw - 36, doneH = 50;
        gfx->fillRoundRect(doneX, doneY, doneW, doneH, 12, COL_ACCENT);
        gfx->setTextSize(2);
        gfx->setTextColor(COL_BG);
        gfx->setCursor(doneX + 76, doneY + 17);
        gfx->print("APPLY & ROLL");
    }
}

void initDisplay()
{
    if (!gfx->begin())
    {
        Serial.println("Error: AMOLED init failed!");
    }
    output_display->setBrightness(220);
}

void renderFrame()
{
    drawMainScreen();
    if (appState.menuOpen)
    {
        drawMenuOverlay();
    }
    gfx->flush();
}

void showSleepScreen()
{
    gfx->fillScreen(COL_BG);
    gfx->setTextSize(2);
    gfx->setTextColor(COL_MUTED);
    gfx->setCursor(116, 214);
    gfx->print("SLEEPING...");
    gfx->flush();
}

void turnOffDisplay()
{
    output_display->displayOff();
}