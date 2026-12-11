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

    // ========================================================================
    // 3D Math & Polyhedral Mesh Structures
    // ========================================================================
    struct Vec3
    {
        float x, y, z;
    };

    struct PolyFace
    {
        uint8_t count; // 3 = triangle, 4 = square/kite, 5 = pentagon
        uint8_t idx[5];
    };

    struct PolyMesh
    {
        uint8_t numVerts;
        uint8_t numFaces;
        const Vec3 *verts;
        const PolyFace *faces;
        float scale;
    };

    // --- D4: Regular Tetrahedron (4 equilateral triangle faces, Face 0 flat to +Z) ---
    constexpr Vec3 D4_VERTS[4] = {
        {0.0000f, -0.9428f, 0.3333f},
        {-0.8165f, 0.4714f, 0.3333f},
        {0.8165f, 0.4714f, 0.3333f},
        {0.0000f, 0.0000f, -1.0000f}};
    constexpr PolyFace D4_FACES[4] = {
        {3, {0, 2, 1, 0, 0}}, // Front triangle (+Z)
        {3, {0, 1, 3, 0, 0}},
        {3, {1, 2, 3, 0, 0}},
        {3, {2, 0, 3, 0, 0}}};

    // --- D6: Cube (6 square faces, Face 0 flat to +Z) ---
    constexpr Vec3 D6_VERTS[8] = {
        {-0.5774f, -0.5774f, 0.5774f},
        {0.5774f, -0.5774f, 0.5774f},
        {0.5774f, 0.5774f, 0.5774f},
        {-0.5774f, 0.5774f, 0.5774f},
        {-0.5774f, -0.5774f, -0.5774f},
        {0.5774f, -0.5774f, -0.5774f},
        {0.5774f, 0.5774f, -0.5774f},
        {-0.5774f, 0.5774f, -0.5774f}};
    constexpr PolyFace D6_FACES[6] = {
        {4, {0, 1, 2, 3, 0}}, // Front square (+Z)
        {4, {1, 5, 6, 2, 0}}, // Right
        {4, {5, 4, 7, 6, 0}}, // Back
        {4, {4, 0, 3, 7, 0}}, // Left
        {4, {4, 5, 1, 0, 0}}, // Top
        {4, {3, 2, 6, 7, 0}}  // Bottom
    };

    // --- D8: Exact Regular Octahedron (8 equilateral triangle faces, Face 0 flat to +Z) ---
    constexpr Vec3 D8_VERTS[6] = {
        {0.0000f, -0.8165f, 0.5774f},
        {-0.7071f, 0.4082f, 0.5774f},
        {0.7071f, 0.4082f, 0.5774f},
        {0.0000f, 0.8165f, -0.5774f},
        {0.7071f, -0.4082f, -0.5774f},
        {-0.7071f, -0.4082f, -0.5774f}};
    constexpr PolyFace D8_FACES[8] = {
        {3, {0, 2, 1, 0, 0}}, // Front triangle (+Z)
        {3, {0, 1, 5, 0, 0}},
        {3, {0, 5, 4, 0, 0}},
        {3, {0, 4, 2, 0, 0}},
        {3, {3, 1, 2, 0, 0}},
        {3, {3, 2, 4, 0, 0}},
        {3, {3, 4, 5, 0, 0}},
        {3, {3, 5, 1, 0, 0}}};

    // --- D10 / D100: Exact Planar Pentagonal Trapezohedron (10 true KITE faces, Face 0 flat to +Z) ---
    constexpr Vec3 D10_VERTS[12] = {
        {0.0000f, -0.6846f, 0.6518f},
        {0.0000f, 0.6846f, -0.6518f},
        {-0.5849f, 0.4828f, 0.6518f},
        {0.5849f, 0.4828f, 0.6518f},
        {0.9463f, -0.2843f, -0.1539f},
        {0.0000f, -0.7584f, -0.6518f},
        {-0.9463f, -0.2843f, -0.1539f},
        {0.0000f, 0.7584f, 0.6518f},
        {0.9463f, 0.2843f, 0.1539f},
        {0.5849f, -0.4828f, -0.6518f},
        {-0.5849f, -0.4828f, -0.6518f},
        {-0.9463f, 0.2843f, 0.1539f}};
    constexpr PolyFace D10_FACES[10] = {
        {4, {0, 3, 7, 2, 0}}, // Front planar KITE (+Z)
        {4, {1, 11, 2, 7, 0}},
        {4, {0, 4, 8, 3, 0}},
        {4, {1, 7, 3, 8, 0}},
        {4, {0, 5, 9, 4, 0}},
        {4, {1, 8, 4, 9, 0}},
        {4, {0, 6, 10, 5, 0}},
        {4, {1, 9, 5, 10, 0}},
        {4, {0, 2, 11, 6, 0}},
        {4, {1, 10, 6, 11, 0}}};

    // --- D12: Exact Regular Dodecahedron (12 true PENTAGON faces, Face 0 flat to +Z) ---
    constexpr Vec3 D12_VERTS[20] = {
        {-0.5774f, 0.1876f, -0.7947f},
        {-0.5774f, -0.7947f, -0.1876f},
        {-0.5774f, 0.7947f, 0.1876f},
        {-0.5774f, -0.1876f, 0.7947f},
        {0.5774f, 0.1876f, -0.7947f},
        {0.5774f, -0.7947f, -0.1876f},
        {0.5774f, 0.7947f, 0.1876f},
        {0.5774f, -0.1876f, 0.7947f},
        {0.0000f, 0.6071f, -0.7947f},
        {-0.3568f, -0.4911f, -0.7947f},
        {-0.9342f, 0.3035f, -0.1876f},
        {0.0000f, -0.9822f, 0.1876f},
        {-0.3568f, 0.4911f, 0.7947f},
        {0.9342f, 0.3035f, -0.1876f},
        {0.0000f, 0.9822f, -0.1876f},
        {0.3568f, -0.4911f, -0.7947f},
        {-0.9342f, -0.3035f, 0.1876f},
        {0.0000f, -0.6071f, 0.7947f},
        {0.3568f, 0.4911f, 0.7947f},
        {0.9342f, -0.3035f, 0.1876f}};
    constexpr PolyFace D12_FACES[12] = {
        {5, {18, 12, 3, 17, 7}}, // Front PENTAGON (+Z)
        {5, {3, 16, 1, 11, 17}},
        {5, {17, 11, 5, 19, 7}},
        {5, {6, 14, 2, 12, 18}},
        {5, {12, 2, 10, 16, 3}},
        {5, {7, 19, 13, 6, 18}},
        {5, {1, 16, 10, 0, 9}},
        {5, {15, 4, 13, 19, 5}},
        {5, {5, 11, 1, 9, 15}},
        {5, {14, 8, 0, 10, 2}},
        {5, {6, 13, 4, 8, 14}},
        {5, {15, 9, 0, 8, 4}}};

    // --- D20: Exact Regular Icosahedron (20 equilateral TRIANGLE faces, Face 0 flat to +Z) ---
    constexpr Vec3 D20_VERTS[12] = {
        {0.0000f, -0.6071f, 0.7947f},
        {0.5257f, 0.3035f, 0.7947f},
        {-0.5257f, 0.3035f, 0.7947f},
        {0.8507f, 0.4911f, -0.1876f},
        {-0.8507f, 0.4911f, -0.1876f},
        {0.0000f, -0.9822f, -0.1876f},
        {-0.8507f, -0.4911f, 0.1876f},
        {0.8507f, -0.4911f, 0.1876f},
        {0.0000f, 0.9822f, 0.1876f},
        {0.0000f, 0.6071f, -0.7947f},
        {-0.5257f, -0.3035f, -0.7947f},
        {0.5257f, -0.3035f, -0.7947f}};
    constexpr PolyFace D20_FACES[20] = {
        {3, {0, 1, 2, 0, 0}}, // Front equilateral TRIANGLE (+Z)
        {3, {0, 7, 1, 0, 0}},
        {3, {0, 2, 6, 0, 0}},
        {3, {0, 6, 5, 0, 0}},
        {3, {0, 5, 7, 0, 0}},
        {3, {1, 8, 2, 0, 0}},
        {3, {1, 7, 3, 0, 0}},
        {3, {1, 3, 8, 0, 0}},
        {3, {2, 4, 6, 0, 0}},
        {3, {2, 8, 4, 0, 0}},
        {3, {3, 7, 11, 0, 0}},
        {3, {3, 9, 8, 0, 0}},
        {3, {3, 11, 9, 0, 0}},
        {3, {4, 10, 6, 0, 0}},
        {3, {4, 8, 9, 0, 0}},
        {3, {4, 9, 10, 0, 0}},
        {3, {5, 6, 10, 0, 0}},
        {3, {5, 11, 7, 0, 0}},
        {3, {5, 10, 11, 0, 0}},
        {3, {9, 11, 10, 0, 0}}};

    const PolyMesh MESH_D4 = {4, 4, D4_VERTS, D4_FACES, 1.00f};
    const PolyMesh MESH_D6 = {8, 6, D6_VERTS, D6_FACES, 1.02f};
    const PolyMesh MESH_D8 = {6, 8, D8_VERTS, D8_FACES, 1.00f};
    const PolyMesh MESH_D10 = {12, 10, D10_VERTS, D10_FACES, 0.98f};
    const PolyMesh MESH_D12 = {20, 12, D12_VERTS, D12_FACES, 0.98f};
    const PolyMesh MESH_D20 = {12, 20, D20_VERTS, D20_FACES, 0.98f};

    const PolyMesh &getMeshForSides(uint8_t sides)
    {
        switch (sides)
        {
        case 4:
            return MESH_D4;
        case 6:
            return MESH_D6;
        case 8:
            return MESH_D8;
        case 10:
        case 100:
            return MESH_D10;
        case 12:
            return MESH_D12;
        default:
            return MESH_D20;
        }
    }

    uint16_t shadeColor(uint16_t col, float factor)
    {
        uint8_t r = (col >> 11) & 0x1F;
        uint8_t g = (col >> 5) & 0x3F;
        uint8_t b = col & 0x1F;

        int nr = constrain((int)(r * factor), 0, 31);
        int ng = constrain((int)(g * factor), 0, 63);
        int nb = constrain((int)(b * factor), 0, 31);
        return (uint16_t)((nr << 11) | (ng << 5) | nb);
    }

    // Project a 3D point onto the 2D screen using the same camera as the mesh
    inline void projectPoint(const Vec3 &p, int16_t cx, int16_t cy, float radius, float camDist, int16_t &sx, int16_t &sy)
    {
        float persp = camDist / (camDist - p.z);
        sx = cx + (int16_t)(p.x * radius * persp);
        sy = cy + (int16_t)(p.y * radius * persp);
    }

    // Draw D4 pips directly on the 3D triangle face using its true vertices (v0=top, v1=bottom-left, v2=bottom-right)
    void drawD4FacePips(const Vec3 &v0, const Vec3 &v1, const Vec3 &v2,
                        int16_t cx, int16_t cy, float radius, float camDist,
                        uint8_t val, uint16_t pipColor)
    {
        auto plotBary = [&](float w0, float w1, float w2, int16_t r)
        {
            Vec3 pt = {
                v0.x * w0 + v1.x * w1 + v2.x * w2,
                v0.y * w0 + v1.y * w1 + v2.y * w2,
                v0.z * w0 + v1.z * w1 + v2.z * w2};
            int16_t px, py;
            projectPoint(pt, cx, cy, radius, camDist, px, py);
            gfx->fillCircle(px, py, r, pipColor);
        };

        int16_t r = max((int16_t)3, (int16_t)(radius * 0.085f));
        if (val == 1)
        {
            plotBary(0.333f, 0.333f, 0.333f, r);
        }
        else if (val == 2)
        {
            plotBary(0.20f, 0.48f, 0.32f, r);
            plotBary(0.20f, 0.32f, 0.48f, r);
        }
        else if (val == 3)
        {
            plotBary(0.56f, 0.22f, 0.22f, r);
            plotBary(0.22f, 0.56f, 0.22f, r);
            plotBary(0.22f, 0.22f, 0.56f, r);
        }
        else if (val == 4)
        {
            plotBary(0.60f, 0.20f, 0.20f, r);
            plotBary(0.20f, 0.60f, 0.20f, r);
            plotBary(0.20f, 0.20f, 0.60f, r);
            plotBary(0.333f, 0.333f, 0.333f, r);
        }
    }

    // Draw D6 pips directly on the 3D square face using its true edge vectors
    void drawD6FacePips(const Vec3 &v0, const Vec3 &v1, const Vec3 &v2, const Vec3 &v3,
                        int16_t cx, int16_t cy, float radius, float camDist,
                        uint8_t val, uint16_t pipColor)
    {
        Vec3 center = {
            (v0.x + v1.x + v2.x + v3.x) * 0.25f,
            (v0.y + v1.y + v2.y + v3.y) * 0.25f,
            (v0.z + v1.z + v2.z + v3.z) * 0.25f};
        // Local horizontal & vertical axes across the square face
        Vec3 axisU = {
            (v2.x - v1.x) * 0.5f,
            (v2.y - v1.y) * 0.5f,
            (v2.z - v1.z) * 0.5f};
        Vec3 axisV = {
            (v1.x - v0.x) * 0.5f,
            (v1.y - v0.y) * 0.5f,
            (v1.z - v0.z) * 0.5f};

        int16_t r = max((int16_t)3, (int16_t)(radius * 0.085f));
        auto plotUV = [&](float u, float v)
        {
            Vec3 pt = {
                center.x + axisU.x * u + axisV.x * v,
                center.y + axisU.y * u + axisV.y * v,
                center.z + axisU.z * u + axisV.z * v};
            int16_t px, py;
            projectPoint(pt, cx, cy, radius, camDist, px, py);
            gfx->fillCircle(px, py, r, pipColor);
        };

        const float d = 0.54f;
        if (val == 1 || val == 3 || val == 5)
            plotUV(0.0f, 0.0f);
        if (val >= 2)
        {
            plotUV(-d, -d);
            plotUV(d, d);
        }
        if (val >= 4)
        {
            plotUV(d, -d);
            plotUV(-d, d);
        }
        if (val == 6)
        {
            plotUV(-d, 0.0f);
            plotUV(d, 0.0f);
        }
    }

    // ========================================================================
    // Full 3D Polyhedron Renderer (Low-Distortion Perspective + Face Pips)
    // ========================================================================
    void draw3DDie(int16_t cx, int16_t cy, int16_t size, uint8_t sides, uint8_t value,
                   float rx, float ry, float rz, bool showTag)
    {
        const PolyMesh &mesh = getMeshForSides(sides);

        uint16_t baseCol = appState.isRolling ? COL_CARD_ACTIVE : COL_CARD;
        uint16_t edgeCol = appState.isRolling ? COL_ACCENT : COL_BORDER;
        uint16_t numCol = COL_TEXT;

        if (!appState.isRolling)
        {
            if (value == sides)
            {
                edgeCol = COL_GOLD;
                numCol = COL_GOLD;
            }
            else if (value == 1)
            {
                edgeCol = COL_CRIMSON;
                numCol = COL_CRIMSON;
            }
        }

        float cxR = cosf(rx), sxR = sinf(rx);
        float cyR = cosf(ry), syR = sinf(ry);
        float czR = cosf(rz), szR = sinf(rz);

        Vec3 rotV[20];
        int16_t projX[20];
        int16_t projY[20];

        float radius = (size * 0.48f) * mesh.scale;
        // Gentle telephoto camera distance eliminates perspective warping/skewing
        const float camDist = 6.5f;

        for (uint8_t i = 0; i < mesh.numVerts; i++)
        {
            float x = mesh.verts[i].x;
            float y = mesh.verts[i].y;
            float z = mesh.verts[i].z;

            // Rotate X
            float y1 = y * cxR - z * sxR;
            float z1 = y * sxR + z * cxR;
            // Rotate Y
            float x2 = x * cyR + z1 * syR;
            float z2 = -x * syR + z1 * cyR;
            // Rotate Z
            float x3 = x2 * czR - y1 * szR;
            float y3 = x2 * szR + y1 * czR;

            rotV[i] = {x3, y3, z2};
            projectPoint(rotV[i], cx, cy, radius, camDist, projX[i], projY[i]);
        }

        struct VisibleFace
        {
            uint8_t faceIdx;
            float avgZ;
            float light;
        };
        VisibleFace visFaces[20];
        uint8_t visCount = 0;

        for (uint8_t f = 0; f < mesh.numFaces; f++)
        {
            const PolyFace &face = mesh.faces[f];
            uint8_t i0 = face.idx[0];
            uint8_t i1 = face.idx[1];
            uint8_t i2 = face.idx[2];

            Vec3 e1 = {rotV[i1].x - rotV[i0].x, rotV[i1].y - rotV[i0].y, rotV[i1].z - rotV[i0].z};
            Vec3 e2 = {rotV[i2].x - rotV[i0].x, rotV[i2].y - rotV[i0].y, rotV[i2].z - rotV[i0].z};
            Vec3 n = {
                e1.y * e2.z - e1.z * e2.y,
                e1.z * e2.x - e1.x * e2.z,
                e1.x * e2.y - e1.y * e2.x};
            float nLen = sqrtf(n.x * n.x + n.y * n.y + n.z * n.z);
            if (nLen < 0.0001f)
                continue;
            n.x /= nLen;
            n.y /= nLen;
            n.z /= nLen;

            float cxSum = 0.0f, cySum = 0.0f, czSum = 0.0f;
            for (uint8_t k = 0; k < face.count; k++)
            {
                uint8_t vi = face.idx[k];
                cxSum += rotV[vi].x;
                cySum += rotV[vi].y;
                czSum += rotV[vi].z;
            }
            float invC = 1.0f / face.count;
            Vec3 center = {cxSum * invC, cySum * invC, czSum * invC};

            Vec3 toCam = {-center.x, -center.y, camDist - center.z};
            float dotView = n.x * toCam.x + n.y * toCam.y + n.z * toCam.z;
            if (dotView <= 0.0f)
                continue;

            float diffuse = n.x * (-0.32f) + n.y * (-0.42f) + n.z * 0.85f;
            float light = 0.58f + max(0.0f, diffuse) * 0.78f;

            visFaces[visCount++] = {f, center.z, light};
        }

        // Painter's algorithm sort back-to-front
        for (uint8_t i = 1; i < visCount; i++)
        {
            VisibleFace key = visFaces[i];
            int8_t j = i - 1;
            while (j >= 0 && visFaces[j].avgZ > key.avgZ)
            {
                visFaces[j + 1] = visFaces[j];
                j--;
            }
            visFaces[j + 1] = key;
        }

        uint8_t frontMostFace = 0;
        float maxFaceZ = -10.0f;

        for (uint8_t v = 0; v < visCount; v++)
        {
            uint8_t f = visFaces[v].faceIdx;
            const PolyFace &face = mesh.faces[f];
            if (visFaces[v].avgZ > maxFaceZ)
            {
                maxFaceZ = visFaces[v].avgZ;
                frontMostFace = f;
            }

            uint16_t fillCol = shadeColor(baseCol, visFaces[v].light);
            uint16_t borderCol = shadeColor(edgeCol, 0.70f + visFaces[v].light * 0.30f);

            uint8_t v0 = face.idx[0];
            for (uint8_t k = 1; k < face.count - 1; k++)
            {
                uint8_t v1 = face.idx[k];
                uint8_t v2 = face.idx[k + 1];
                gfx->fillTriangle(projX[v0], projY[v0], projX[v1], projY[v1], projX[v2], projY[v2], fillCol);
            }

            for (uint8_t k = 0; k < face.count; k++)
            {
                uint8_t va = face.idx[k];
                uint8_t vb = face.idx[(k + 1) % face.count];
                gfx->drawLine(projX[va], projY[va], projX[vb], projY[vb], borderCol);
            }
        }

        const PolyFace &topFace = mesh.faces[frontMostFace];

        // Render face-projected pips for D4 and D6 (even while tumbling!)
        if (sides == 4)
        {
            drawD4FacePips(rotV[topFace.idx[0]], rotV[topFace.idx[1]], rotV[topFace.idx[2]],
                           cx, cy, radius, camDist, value, numCol);
        }
        else if (sides == 6)
        {
            drawD6FacePips(rotV[topFace.idx[0]], rotV[topFace.idx[1]], rotV[topFace.idx[2]], rotV[topFace.idx[3]],
                           cx, cy, radius, camDist, value, numCol);
        }
        else
        {
            // Compute true 3D centroid of the front-most face for crisp centered numerals
            Vec3 fCenter = {0.0f, 0.0f, 0.0f};
            for (uint8_t k = 0; k < topFace.count; k++)
            {
                fCenter.x += rotV[topFace.idx[k]].x;
                fCenter.y += rotV[topFace.idx[k]].y;
                fCenter.z += rotV[topFace.idx[k]].z;
            }
            float invC = 1.0f / topFace.count;
            fCenter.x *= invC;
            fCenter.y *= invC;
            fCenter.z *= invC;

            int16_t fcx, fcy;
            projectPoint(fCenter, cx, cy, radius, camDist, fcx, fcy);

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

            uint8_t textSize = (size >= 135) ? 3 : 2;
            if (strlen(buf) >= 3 && textSize > 2)
                textSize--;

            gfx->setTextSize(textSize);
            gfx->setTextColor(numCol);
            int16_t x1, y1;
            uint16_t w, h;
            gfx->getTextBounds(buf, 0, 0, &x1, &y1, &w, &h);
            gfx->setCursor(fcx - (w / 2), fcy - (h / 2));
            gfx->print(buf);
        }

        // Small die-type badge in mixed mode
        if (showTag && !appState.isRolling)
        {
            char tag[8];
            snprintf(tag, sizeof(tag), "D%d", sides);
            gfx->setTextSize(1);
            gfx->setTextColor(COL_MUTED);
            int16_t x1, y1;
            uint16_t w, h;
            gfx->getTextBounds(tag, 0, 0, &x1, &y1, &w, &h);
            gfx->setCursor(cx - (w / 2), cy + (size / 2) - 10);
            gfx->print(tag);
        }
    }

    // ========================================================================
    // Original 2D Static Die Renderer
    // ========================================================================
    void drawFilledBorderedPolygon(const int16_t *px, const int16_t *py, uint8_t sides, uint16_t fillCol, uint16_t borderCol)
    {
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

        drawFilledBorderedPolygon(px, py, sides, fillCol, borderCol);
    }

    void drawKitePolygon(int16_t cx, int16_t cy, int16_t radius, float angleRad, uint16_t fillCol, uint16_t borderCol)
    {
        // Classic D10 pentagonal trapezohedron kite face matching D10 3D geometry
        const float vx[4] = {0.0f, 0.82f * radius, 0.0f, -0.82f * radius};
        const float vy[4] = {-0.94f * radius, 0.30f * radius, 0.94f * radius, 0.30f * radius};
        float ca = cosf(angleRad);
        float sa = sinf(angleRad);
        int16_t px[4], py[4];

        for (uint8_t i = 0; i < 4; i++)
        {
            px[i] = cx + (int16_t)(vx[i] * ca - vy[i] * sa);
            py[i] = cy + (int16_t)(vx[i] * sa + vy[i] * ca);
        }

        drawFilledBorderedPolygon(px, py, 4, fillCol, borderCol);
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

        if (sides == 4 || sides == 8)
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
        else if (sides == 10 || sides == 100)
        {
            drawKitePolygon(cx, cy, radius, angle, fillCol, borderCol);
        }
        else if (sides == 12)
        {
            drawRotatedPolygon(cx, cy, radius, 5, angle, fillCol, borderCol);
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
            int16_t yOffset = 0;
            if (sides == 4 || sides == 8)
            {
                yOffset = max((int16_t)6, (int16_t)(radius / 8));
            }
            else if (sides == 10 || sides == 100)
            {
                yOffset = max((int16_t)6, (int16_t)(radius * 0.14f));
            }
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
            if (appState.isRolling)
            {
                draw3DDie(cx, cy, dieSize, sides, appState.diceValues[i],
                          appState.rotX[i], appState.rotY[i], appState.rotZ[i], isMixed);
            }
            else
            {
                drawSingleDie(cx, cy, dieSize, sides, appState.diceValues[i], appState.diceAngle[i], isMixed);
            }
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