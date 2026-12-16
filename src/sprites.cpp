#include "sprites.hpp"

#include <algorithm>
#include <cmath>
#include <vector>
#include "theme.hpp"

namespace df {

namespace {

void px(Image& img, int x, int y, Color c) {
    if (x >= 0 && y >= 0 && x < img.width && y < img.height) {
        ImageDrawPixel(&img, x, y, c);
    }
}

void rectFill(Image& img, int x, int y, int w, int h, Color c) {
    ImageDrawRectangle(&img, x, y, w, h, c);
}

void rectOutline(Image& img, int x, int y, int w, int h, Color c) {
    for (int i = 0; i < w; ++i) {
        px(img, x + i, y, c);
        px(img, x + i, y + h - 1, c);
    }
    for (int j = 0; j < h; ++j) {
        px(img, x, y + j, c);
        px(img, x + w - 1, y + j, c);
    }
}

void drawPortNozzleNorth(Image& img, Color accent) {
    rectFill(img, 11, 0, 10, 4, {22, 25, 29, 255});
    rectFill(img, 12, 0, 8, 3, {48, 53, 60, 255});
    rectFill(img, 14, 0, 4, 2, accent);
    px(img, 15, 5, accent); px(img, 16, 5, accent);
    px(img, 14, 6, accent); px(img, 17, 6, accent);
}

void drawInputPort(Image& img, Dir side, Color c) {
    if (side == Dir::South) {
        rectFill(img, 12, 28, 8, 4, {24, 27, 32, 255});
        rectFill(img, 14, 29, 4, 3, c);
    } else if (side == Dir::West) {
        rectFill(img, 0, 12, 4, 8, {24, 27, 32, 255});
        rectFill(img, 0, 14, 3, 4, c);
    } else if (side == Dir::East) {
        rectFill(img, 28, 12, 4, 8, {24, 27, 32, 255});
        rectFill(img, 29, 14, 3, 4, c);
    } else if (side == Dir::North) {
        rectFill(img, 12, 0, 8, 4, {24, 27, 32, 255});
        rectFill(img, 14, 0, 4, 3, c);
    }
}

void drawRackChassis(Image& img, Color body, Color trim, Color outline) {
    rectFill(img, 3, 3, 26, 26, outline);
    rectFill(img, 4, 4, 24, 24, body);
    rectFill(img, 4, 4, 24, 2, trim);
    rectFill(img, 4, 26, 24, 2, {14, 16, 19, 255});
    Color bolt = {76, 82, 91, 255};
    px(img, 5, 5, bolt); px(img, 26, 5, bolt);
    px(img, 5, 26, bolt); px(img, 26, 26, bolt);
}

Image makeFloorTile(int variant) {
    Image img = GenImageColor(32, 32, theme::floorBase);
    rectOutline(img, 0, 0, 32, 32, theme::floorRecess);
    rectOutline(img, 1, 1, 30, 30, theme::floorSeam);

    Color rivet = {38, 43, 50, 255};
    px(img, 3, 3, rivet); px(img, 28, 3, rivet);
    px(img, 3, 28, rivet); px(img, 28, 28, rivet);

    if (variant == 1) {
        Color hole = {19, 21, 25, 255};
        for (int y = 7; y <= 23; y += 4) {
            for (int x = 7; x <= 23; x += 4) {
                rectFill(img, x, y, 2, 2, hole);
            }
        }
    } else if (variant == 2) {
        Color trace = {28, 31, 36, 255};
        rectFill(img, 6, 15, 20, 2, trace);
        rectFill(img, 15, 6, 2, 20, trace);
        rectFill(img, 14, 14, 4, 4, theme::floorSeam);
    } else if (variant == 3) {
        rectOutline(img, 5, 5, 22, 22, {20, 23, 27, 255});
    }
    return img;
}

Image makeWallTile(int variant) {
    Image img = GenImageColor(32, 32, theme::wallBase);
    rectOutline(img, 0, 0, 32, 32, {12, 14, 16, 255});
    rectFill(img, 2, 2, 28, 28, {25, 28, 33, 255});
    rectFill(img, 3, 3, 26, 26, {19, 21, 25, 255});
    for (int y = 5; y <= 23; y += 6) {
        rectFill(img, 4, y, 24, 4, {28, 32, 37, 255});
        rectFill(img, 5, y + 1, 16, 2, {20, 23, 27, 255});
    }
    if (variant == 0) {
        px(img, 24, 6, theme::accent);
        px(img, 24, 18, theme::success);
    } else {
        px(img, 24, 12, theme::success);
    }
    return img;
}

Image makeResourceNode(bool archive, int frame) {
    Image img = makeFloorTile(0);
    Color darkCol = archive ? Color{26, 44, 33, 255} : Color{25, 38, 54, 255};
    Color midCol  = archive ? Color{78, 134, 86, 255} : Color{74, 114, 162, 255};
    Color hiCol   = archive ? packetMeta(PacketType::Json).color : packetMeta(PacketType::Raw).color;

    rectFill(img, 4, 4, 24, 24, {15, 17, 20, 255});
    rectFill(img, 5, 5, 22, 22, darkCol);
    rectOutline(img, 5, 5, 22, 22, midCol);

    Color pin = {166, 132, 74, 255};
    for (int i = 9; i <= 21; i += 4) {
        px(img, i, 4, pin); px(img, i, 27, pin);
        px(img, 4, i, pin); px(img, 27, i, pin);
    }

    int r = 3 + (frame % 3);
    rectOutline(img, 16 - r, 16 - r, r * 2, r * 2, (frame % 2 == 0) ? hiCol : midCol);

    rectFill(img, 12, 12, 8, 8, midCol);
    rectFill(img, 14, 14, 4, 4, hiCol);

    if (archive) {
        rectFill(img, 9, 9, 14, 2, hiCol);
        rectFill(img, 9, 21, 14, 2, hiCol);
    } else {
        rectFill(img, 15, 8, 2, 16, ColorAlpha(hiCol, 0.55f));
        rectFill(img, 8, 15, 16, 2, ColorAlpha(hiCol, 0.55f));
    }
    return img;
}

Image makeBeltStraight(bool fiber, int frame) {
    Image img = GenImageColor(32, 32, BLANK);
    Color rail   = fiber ? Color{56, 66, 74, 255} : Color{52, 57, 65, 255};
    Color railHi = fiber ? Color{82, 102, 112, 255} : Color{68, 74, 84, 255};
    Color bed    = {21, 24, 28, 255};
    Color lane   = fiber ? Color{28, 36, 40, 255} : Color{29, 33, 39, 255};
    Color glow   = fiber ? packetMeta(PacketType::Http).color : theme::textMuted;
    Color dim    = fiber ? Color{54, 104, 112, 255} : Color{66, 72, 80, 255};

    rectFill(img, 6, 0, 20, 32, {14, 16, 19, 255});
    rectFill(img, 7, 0, 2, 32, rail);
    rectFill(img, 23, 0, 2, 32, rail);
    rectFill(img, 8, 0, 1, 32, railHi);
    rectFill(img, 23, 0, 1, 32, railHi);
    rectFill(img, 9, 0, 14, 32, bed);
    rectFill(img, 12, 0, 8, 32, lane);

    if (fiber) {
        rectFill(img, 15, 0, 2, 32, {48, 86, 94, 255});
    }

    int offset = (3 - (frame % 4)) * 4;
    for (int base = -8; base < 40; base += 16) {
        int y = base + offset;
        px(img, 15, y, glow); px(img, 16, y, glow);
        px(img, 14, y + 1, glow); px(img, 17, y + 1, glow);
        px(img, 13, y + 2, dim);  px(img, 18, y + 2, dim);
        px(img, 12, y + 3, dim);  px(img, 19, y + 3, dim);
    }
    return img;
}

Image makeBeltCorner(bool fiber, bool fromWest, int frame) {
    Image img = GenImageColor(32, 32, BLANK);
    Color rail = fiber ? Color{56, 66, 74, 255} : Color{52, 57, 65, 255};
    Color bed  = {21, 24, 28, 255};
    Color lane = fiber ? Color{28, 36, 40, 255} : Color{29, 33, 39, 255};
    Color glow = fiber ? packetMeta(PacketType::Http).color : theme::textMuted;

    rectFill(img, 6, 0, 20, 25, {14, 16, 19, 255});
    rectFill(img, 0, 6, 25, 20, {14, 16, 19, 255});

    rectFill(img, 7, 0, 18, 24, rail);
    rectFill(img, 0, 7, 24, 18, rail);

    rectFill(img, 9, 0, 14, 22, bed);
    rectFill(img, 0, 9, 22, 14, bed);

    rectFill(img, 12, 0, 8, 20, lane);
    rectFill(img, 0, 12, 20, 8, lane);

    static const int pts[][2] = {
        {2, 15}, {6, 15}, {10, 15}, {14, 15},
        {15, 13}, {15, 9}, {15, 5}, {15, 1}
    };
    int phase = frame % 4;
    for (int i = 0; i < 8; ++i) {
        if ((i % 4) == phase) {
            rectFill(img, pts[i][0], pts[i][1], 2, 2, glow);
        }
    }

    if (!fromWest) {
        ImageFlipHorizontal(&img);
    }
    return img;
}

Image makeBridgeTex(int frame) {
    Image img = GenImageColor(32, 32, BLANK);
    rectFill(img, 0, 8, 32, 16, {15, 17, 20, 255});
    rectFill(img, 0, 10, 32, 12, {34, 39, 46, 255});
    rectFill(img, 0, 13, 32, 6, {23, 26, 31, 255});

    rectFill(img, 8, 0, 16, 32, {15, 17, 20, 255});
    rectFill(img, 9, 0, 14, 32, {48, 54, 62, 255});
    rectFill(img, 11, 0, 10, 32, {27, 31, 36, 255});

    rectFill(img, 7, 7, 18, 18, {18, 20, 24, 255});
    rectFill(img, 8, 8, 16, 16, {62, 68, 78, 255});
    rectFill(img, 10, 10, 12, 12, {34, 39, 46, 255});

    Color hCol = (frame % 2 == 0) ? theme::textSecondary : theme::textMuted;
    Color vCol = (frame % 2 == 1) ? theme::accent : Color{130, 96, 44, 255};
    rectFill(img, 2, 15, 4, 2, hCol);
    rectFill(img, 26, 15, 4, 2, hCol);
    rectFill(img, 15, 2, 2, 4, vCol);
    rectFill(img, 15, 26, 2, 4, vCol);
    rectFill(img, 12, 15, 8, 2, hCol);
    rectFill(img, 15, 12, 2, 8, vCol);
    return img;
}

Image makeBuildingSprite(BuildingType type, int frame) {
    Image img = GenImageColor(32, 32, BLANK);
    const Color cRaw  = packetMeta(PacketType::Raw).color;
    const Color cDdos = packetMeta(PacketType::Ddos).color;
    const Color cHttp = packetMeta(PacketType::Http).color;
    const Color cJson = packetMeta(PacketType::Json).color;
    const Color cSql  = packetMeta(PacketType::Sql).color;
    const Color cAuth = packetMeta(PacketType::Auth).color;
    const Color cAi   = packetMeta(PacketType::Ai).color;

    switch (type) {
        case BuildingType::Splitter: {
            drawRackChassis(img, {44, 47, 52, 255}, {68, 72, 80, 255}, {14, 16, 19, 255});
            drawInputPort(img, Dir::South, theme::textSecondary);
            drawPortNozzleNorth(img, theme::accent);
            drawInputPort(img, Dir::West, theme::accent);
            drawInputPort(img, Dir::East, theme::accent);
            rectFill(img, 7, 9, 18, 14, {23, 26, 31, 255});
            rectOutline(img, 7, 9, 18, 14, {140, 108, 56, 255});
            rectFill(img, 15, 13, 2, 8, theme::accent);
            rectFill(img, 10, 15, 12, 2, theme::accent);
            int active = frame % 3;
            rectFill(img, 9, 11, 3, 2, active == 0 ? theme::success : Color{46, 52, 58, 255});
            rectFill(img, 14, 11, 4, 2, active == 1 ? theme::success : Color{46, 52, 58, 255});
            rectFill(img, 20, 11, 3, 2, active == 2 ? theme::success : Color{46, 52, 58, 255});
            break;
        }
        case BuildingType::Merger: {
            drawRackChassis(img, {40, 48, 46, 255}, {62, 74, 70, 255}, {14, 16, 19, 255});
            drawInputPort(img, Dir::South, theme::success);
            drawInputPort(img, Dir::West, theme::success);
            drawInputPort(img, Dir::East, theme::success);
            drawPortNozzleNorth(img, theme::success);
            rectFill(img, 7, 9, 18, 14, {22, 28, 27, 255});
            rectOutline(img, 7, 9, 18, 14, {74, 128, 92, 255});
            for (int i = 0; i < 4; ++i) {
                Color led = ((frame + i) % 2 == 0) ? theme::success : Color{42, 62, 50, 255};
                rectFill(img, 9 + i * 4, 18, 2, 3, led);
            }
            rectFill(img, 14, 11, 4, 5, theme::success);
            break;
        }
        case BuildingType::Ingress: {
            drawRackChassis(img, {38, 46, 58, 255}, {62, 76, 96, 255}, {14, 16, 19, 255});
            drawPortNozzleNorth(img, cRaw);
            rectFill(img, 7, 8, 18, 17, {20, 24, 30, 255});
            rectOutline(img, 8, 9, 16, 15, {76, 112, 156, 255});
            Color c1 = (frame % 4 < 2) ? cRaw : Color{56, 82, 116, 255};
            Color c2 = (frame % 4 >= 2) ? cRaw : Color{56, 82, 116, 255};
            rectOutline(img, 11, 12, 10, 9, c1);
            rectFill(img, 14, 15, 4, 3, c2);
            px(img, 6, 24, (frame % 2 == 0) ? theme::accent : Color{60, 50, 34, 255});
            px(img, 9, 24, theme::success);
            break;
        }
        case BuildingType::Firewall: {
            drawRackChassis(img, {54, 37, 39, 255}, {84, 56, 58, 255}, {14, 16, 19, 255});
            drawPortNozzleNorth(img, cHttp);
            drawInputPort(img, Dir::South, cDdos);
            rectFill(img, 8, 8, 16, 16, {26, 20, 22, 255});
            rectFill(img, 10, 10, 12, 9, {178, 78, 72, 255});
            rectFill(img, 12, 19, 8, 3, {178, 78, 72, 255});
            rectFill(img, 14, 22, 4, 2, {178, 78, 72, 255});
            rectFill(img, 12, 12, 8, 5, cDdos);
            int scanY = 10 + (frame % 4) * 3;
            rectFill(img, 9, scanY, 14, 1, theme::accent);
            break;
        }
        case BuildingType::Parser: {
            drawRackChassis(img, {38, 48, 43, 255}, {58, 76, 66, 255}, {14, 16, 19, 255});
            drawPortNozzleNorth(img, cJson);
            drawInputPort(img, Dir::South, cHttp);
            rectFill(img, 6, 8, 20, 15, {18, 25, 22, 255});
            rectOutline(img, 6, 8, 20, 15, {70, 118, 82, 255});
            for (int row = 0; row < 4; ++row) {
                int len = 6 + ((row * 5 + frame * 3) % 10);
                Color col = (row == frame % 4) ? cJson : Color{68, 118, 78, 255};
                rectFill(img, 8, 10 + row * 3, len, 2, col);
            }
            px(img, 8, 25, (frame % 2 == 0) ? theme::success : Color{40, 62, 48, 255});
            px(img, 11, 25, theme::accent);
            break;
        }
        case BuildingType::Database: {
            drawRackChassis(img, {54, 46, 38, 255}, {84, 70, 56, 255}, {14, 16, 19, 255});
            drawPortNozzleNorth(img, cSql);
            drawInputPort(img, Dir::South, cJson);
            for (int s = 0; s < 3; ++s) {
                int y = 8 + s * 6;
                rectFill(img, 8, y, 16, 4, {160, 116, 62, 255});
                rectFill(img, 9, y, 14, 2, cSql);
                Color io = ((frame + s) % 3 == 0) ? theme::textPrimary : Color{84, 62, 36, 255};
                rectFill(img, 21, y + 1, 2, 2, io);
            }
            break;
        }
        case BuildingType::Crypto: {
            drawRackChassis(img, {46, 39, 58, 255}, {72, 62, 92, 255}, {14, 16, 19, 255});
            drawPortNozzleNorth(img, cAuth);
            drawInputPort(img, Dir::South, cHttp);
            rectFill(img, 7, 8, 18, 17, {22, 19, 28, 255});
            rectOutline(img, 7, 8, 18, 17, {124, 98, 162, 255});
            rectOutline(img, 12, 10, 8, 6, cAuth);
            rectFill(img, 10, 15, 12, 8, {136, 108, 178, 255});
            Color keyhole = (frame % 2 == 0) ? theme::accent : theme::textPrimary;
            rectFill(img, 15, 17, 2, 4, keyhole);
            break;
        }
        case BuildingType::AiCluster: {
            drawRackChassis(img, {46, 43, 36, 255}, {108, 92, 54, 255}, {14, 16, 19, 255});
            drawPortNozzleNorth(img, cAi);
            drawInputPort(img, Dir::West, cSql);
            drawInputPort(img, Dir::East, cAuth);
            drawInputPort(img, Dir::South, cAi);
            rectFill(img, 6, 8, 20, 17, {22, 22, 26, 255});
            rectOutline(img, 6, 8, 20, 17, {178, 148, 76, 255});
            Color g1 = (frame % 2 == 0) ? cAi : Color{176, 134, 62, 255};
            Color g2 = (frame % 2 == 1) ? cAi : Color{176, 134, 62, 255};
            rectFill(img, 8, 10, 7, 13, {44, 40, 30, 255});
            rectFill(img, 17, 10, 7, 13, {44, 40, 30, 255});
            rectFill(img, 10, 12, 3, 9, g1);
            rectFill(img, 19, 12, 3, 9, g2);
            rectFill(img, 14, 15, 4, 3, theme::textPrimary);
            break;
        }
        case BuildingType::ProdGateway: {
            drawRackChassis(img, {34, 48, 44, 255}, {58, 86, 76, 255}, {14, 16, 19, 255});
            drawInputPort(img, Dir::North, theme::success);
            drawInputPort(img, Dir::East, theme::success);
            drawInputPort(img, Dir::South, theme::success);
            drawInputPort(img, Dir::West, theme::success);
            rectFill(img, 7, 7, 18, 18, {20, 28, 26, 255});
            rectOutline(img, 7, 7, 18, 18, theme::success);
            Color mark = (frame % 2 == 0) ? theme::textPrimary : theme::success;
            rectFill(img, 14, 10, 4, 12, mark);
            rectFill(img, 12, 12, 8, 2, mark);
            rectFill(img, 10, 14, 12, 2, mark);
            rectFill(img, 10, 21, 12, 2, theme::accent);
            break;
        }
        case BuildingType::ResearchLab: {
            drawRackChassis(img, {39, 43, 56, 255}, {62, 70, 92, 255}, {14, 16, 19, 255});
            drawInputPort(img, Dir::North, cRaw);
            drawInputPort(img, Dir::East, cRaw);
            drawInputPort(img, Dir::South, cRaw);
            drawInputPort(img, Dir::West, cRaw);
            rectFill(img, 7, 7, 18, 18, {20, 23, 30, 255});
            rectOutline(img, 8, 8, 16, 16, {92, 114, 156, 255});
            rectFill(img, 11, 11, 10, 10, {56, 72, 106, 255});
            rectFill(img, 13, 13, 6, 6, (frame % 2 == 0) ? cRaw : cAuth);
            int dotX = 10 + (frame % 4) * 3;
            rectFill(img, dotX, 15, 3, 2, theme::textPrimary);
            break;
        }
        case BuildingType::PowerUnit: {
            drawRackChassis(img, {54, 49, 34, 255}, {92, 82, 52, 255}, {14, 16, 19, 255});
            for (int x = 5; x < 26; x += 4) {
                rectFill(img, x, 5, 2, 2, theme::accent);
                rectFill(img, x, 25, 2, 2, theme::accent);
            }
            rectFill(img, 7, 8, 18, 16, {24, 24, 22, 255});
            Color bolt = (frame % 2 == 0) ? theme::accent : Color{196, 134, 48, 255};
            rectFill(img, 16, 9, 4, 3, bolt);
            rectFill(img, 14, 12, 5, 3, bolt);
            rectFill(img, 12, 15, 8, 3, bolt);
            rectFill(img, 15, 18, 4, 3, bolt);
            rectFill(img, 13, 21, 3, 2, bolt);
            int bars = 1 + (frame % 4);
            for (int b = 0; b < bars; ++b) {
                rectFill(img, 8, 21 - b * 3, 2, 2, theme::success);
            }
            break;
        }
        case BuildingType::Cooler: {
            drawRackChassis(img, {38, 48, 52, 255}, {62, 82, 88, 255}, {14, 16, 19, 255});
            rectFill(img, 6, 6, 20, 20, {20, 26, 30, 255});
            rectOutline(img, 6, 6, 20, 20, cHttp);
            Color blade  = cHttp;
            Color blade2 = {58, 114, 124, 255};
            if (frame % 2 == 0) {
                rectFill(img, 8, 14, 16, 4, blade);
                rectFill(img, 14, 8, 4, 16, blade);
                rectFill(img, 10, 15, 12, 2, blade2);
                rectFill(img, 15, 10, 2, 12, blade2);
            } else {
                for (int i = -6; i <= 6; ++i) {
                    rectFill(img, 15 + i, 15 + i, 2, 2, blade);
                    rectFill(img, 15 + i, 15 - i, 2, 2, blade);
                }
            }
            rectFill(img, 13, 13, 6, 6, theme::textPrimary);
            rectFill(img, 14, 14, 4, 4, blade2);
            break;
        }
        case BuildingType::Bridge:
            UnloadImage(img);
            return makeBridgeTex(frame);
        case BuildingType::Cable:
            UnloadImage(img);
            return makeBeltStraight(false, frame);
        case BuildingType::Fiber:
            UnloadImage(img);
            return makeBeltStraight(true, frame);
        default:
            break;
    }
    return img;
}

Image makePacketSprite(PacketType type) {
    Image img = GenImageColor(12, 12, BLANK);
    if (type == PacketType::None) return img;

    Color c = packetMeta(type).color;
    Color dark = {14, 16, 19, 255};
    Color hi = {
        static_cast<unsigned char>(std::min(235, c.r + 36)),
        static_cast<unsigned char>(std::min(235, c.g + 36)),
        static_cast<unsigned char>(std::min(235, c.b + 36)),
        255
    };

    switch (type) {
        case PacketType::Ddos: {
            rectFill(img, 4, 1, 4, 10, dark);
            rectFill(img, 1, 4, 10, 4, dark);
            rectFill(img, 3, 3, 6, 6, dark);
            rectFill(img, 5, 2, 2, 8, c);
            rectFill(img, 2, 5, 8, 2, c);
            rectFill(img, 4, 4, 4, 4, hi);
            break;
        }
        case PacketType::Ai: {
            rectFill(img, 2, 2, 8, 8, dark);
            rectFill(img, 4, 1, 4, 10, dark);
            rectFill(img, 1, 4, 10, 4, dark);
            rectFill(img, 3, 3, 6, 6, c);
            rectFill(img, 5, 2, 2, 8, hi);
            rectFill(img, 2, 5, 8, 2, hi);
            rectFill(img, 4, 4, 4, 4, theme::textPrimary);
            break;
        }
        case PacketType::Sql: {
            rectFill(img, 2, 1, 8, 10, dark);
            rectFill(img, 3, 2, 6, 8, c);
            rectFill(img, 3, 2, 6, 2, hi);
            rectFill(img, 3, 5, 6, 1, dark);
            rectFill(img, 3, 8, 6, 1, dark);
            break;
        }
        case PacketType::Auth: {
            rectFill(img, 2, 1, 8, 9, dark);
            rectFill(img, 4, 9, 4, 2, dark);
            rectFill(img, 3, 2, 6, 7, c);
            rectFill(img, 4, 3, 4, 3, hi);
            rectFill(img, 5, 6, 2, 3, theme::textPrimary);
            break;
        }
        default: {
            rectFill(img, 2, 2, 8, 8, dark);
            rectFill(img, 3, 3, 6, 6, c);
            rectFill(img, 3, 3, 6, 2, hi);
            px(img, 4, 4, theme::textPrimary);
            px(img, 7, 7, dark);
            break;
        }
    }
    return img;
}

Image makePortraitPalych() {
    Image img = GenImageColor(24, 24, theme::bg2);
    Color hoodie     = {42, 47, 54, 255};
    Color hoodieDark = {30, 34, 40, 255};
    Color skin       = {206, 170, 142, 255};
    Color skinShade  = {178, 140, 114, 255};
    Color hair       = {166, 171, 178, 255};
    Color hairDark   = {122, 128, 136, 255};
    Color glasses    = {36, 40, 46, 255};
    Color lens       = {148, 170, 186, 255};

    rectFill(img, 4, 18, 16, 6, hoodie);
    rectFill(img, 3, 20, 18, 4, hoodie);
    rectFill(img, 8, 18, 8, 6, hoodieDark);
    rectFill(img, 10, 17, 4, 3, skinShade);

    rectFill(img, 7, 6, 10, 11, skin);
    rectFill(img, 6, 8, 12, 7, skin);
    rectFill(img, 7, 15, 10, 2, skinShade);

    rectFill(img, 7, 4, 10, 3, hair);
    rectFill(img, 6, 6, 2, 4, hairDark);
    rectFill(img, 16, 6, 2, 4, hairDark);
    rectFill(img, 9, 4, 6, 1, hairDark);

    rectFill(img, 7, 10, 4, 3, glasses);
    rectFill(img, 13, 10, 4, 3, glasses);
    rectFill(img, 11, 11, 2, 1, glasses);
    rectFill(img, 8, 11, 2, 1, lens);
    rectFill(img, 14, 11, 2, 1, lens);
    px(img, 9, 11, {24, 28, 34, 255});
    px(img, 14, 11, {24, 28, 34, 255});

    rectFill(img, 7, 14, 10, 4, hair);
    rectFill(img, 8, 17, 8, 2, hairDark);
    rectFill(img, 9, 14, 6, 1, hairDark);
    rectFill(img, 10, 15, 4, 1, {110, 92, 86, 255});
    return img;
}

Image makePortraitRoy() {
    Image img = GenImageColor(24, 24, {16, 18, 21, 255});
    Color redMain = theme::danger;
    Color redDim  = {132, 58, 52, 255};
    rectFill(img, 3, 5, 14, 2, redDim);
    rectFill(img, 6, 9, 15, 2, redMain);
    rectFill(img, 2, 14, 12, 2, redMain);
    rectFill(img, 16, 14, 5, 2, redDim);
    rectFill(img, 5, 18, 16, 1, redDim);
    return img;
}

constexpr int AUDIO_RATE = 44100;
constexpr double TWO_PI = 6.283185307179586;

float nextNoise(uint32_t& rng) {
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return (static_cast<float>(rng & 0xFFFF) / 32767.5f) - 1.0f;
}

float lpAlpha(float cutoffHz) {
    float rc = 1.0f / static_cast<float>(TWO_PI * cutoffHz);
    float dt = 1.0f / static_cast<float>(AUDIO_RATE);
    return dt / (rc + dt);
}

Wave packWave(const std::vector<float>& buf, float masterGain) {
    if (buf.empty()) return Wave{};
    int count = static_cast<int>(buf.size());
    short* data = static_cast<short*>(RL_MALLOC(static_cast<size_t>(count) * sizeof(short)));
    if (!data) return Wave{};

    int fadeOutLen = std::min(count / 4, AUDIO_RATE / 120);
    for (int i = 0; i < count; ++i) {
        float s = buf[static_cast<size_t>(i)] * masterGain;
        if (i >= count - fadeOutLen && fadeOutLen > 0) {
            float k = static_cast<float>(count - 1 - i) / static_cast<float>(fadeOutLen);
            s *= k;
        }
        s = std::tanh(s);
        data[i] = static_cast<short>(s * 30000.0f);
    }

    Wave w{};
    w.frameCount = static_cast<unsigned int>(count);
    w.sampleRate = static_cast<unsigned int>(AUDIO_RATE);
    w.sampleSize = 16;
    w.channels = 1;
    w.data = data;
    return w;
}

// Тактильный щелчок защёлки разъёма / механической клавиши
Wave makePlaceWave() {
    int n = static_cast<int>(AUDIO_RATE * 0.055f);
    std::vector<float> buf(static_cast<size_t>(n), 0.0f);
    uint32_t rng = 0x5A17u;
    double phaseBody = 0.0;
    double phaseTap = 0.0;
    float lp = 0.0f, hpLp = 0.0f;
    float aLp = lpAlpha(2200.0f);
    float aHp = lpAlpha(650.0f);

    for (int i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(AUDIO_RATE);
        float envIn = std::min(1.0f, t / 0.002f);

        float fBody = 105.0f + 105.0f * std::exp(-t * 110.0f);
        phaseBody += TWO_PI * fBody / AUDIO_RATE;
        float body = static_cast<float>(std::sin(phaseBody)) * std::exp(-t * 95.0f) * 0.65f;

        phaseTap += TWO_PI * 480.0 / AUDIO_RATE;
        float tap = static_cast<float>(std::sin(phaseTap)) * std::exp(-t * 165.0f) * 0.16f;

        float raw = nextNoise(rng);
        lp += aLp * (raw - lp);
        hpLp += aHp * (lp - hpLp);
        float clickNoise = (lp - hpLp);
        float clickEnv = (t > 0.0012f) ? std::exp(-(t - 0.0012f) * 240.0f) : 0.0f;

        buf[static_cast<size_t>(i)] = (body + tap + clickNoise * clickEnv * 0.42f) * envIn;
    }
    return packWave(buf, 0.34f);
}

// Приглушённый щелчок отсоединения
Wave makeRemoveWave() {
    int n = static_cast<int>(AUDIO_RATE * 0.065f);
    std::vector<float> buf(static_cast<size_t>(n), 0.0f);
    uint32_t rng = 0x9E31u;
    double phase = 0.0;
    float lp = 0.0f, hpLp = 0.0f;
    float aLp = lpAlpha(900.0f);
    float aHp = lpAlpha(180.0f);

    for (int i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(AUDIO_RATE);
        float envIn = std::min(1.0f, t / 0.003f);

        float freq = 76.0f + 80.0f * std::exp(-t * 75.0f);
        phase += TWO_PI * freq / AUDIO_RATE;
        float body = static_cast<float>(std::sin(phase)) * std::exp(-t * 70.0f) * 0.62f;

        float raw = nextNoise(rng);
        lp += aLp * (raw - lp);
        hpLp += aHp * (lp - hpLp);
        float brush = (lp - hpLp) * std::exp(-t * 115.0f) * 0.30f;

        buf[static_cast<size_t>(i)] = (body + brush) * envIn;
    }
    return packWave(buf, 0.30f);
}

// Тихий сухой тик реле в стойке при блокировке DDoS
Wave makeBlockWave() {
    int n = static_cast<int>(AUDIO_RATE * 0.032f);
    std::vector<float> buf(static_cast<size_t>(n), 0.0f);
    uint32_t rng = 0x3C71u;
    double phase = 0.0;
    float lp = 0.0f, hpLp = 0.0f;
    float aLp = lpAlpha(1700.0f);
    float aHp = lpAlpha(800.0f);

    for (int i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(AUDIO_RATE);
        float envIn = std::min(1.0f, t / 0.0015f);

        phase += TWO_PI * 330.0 / AUDIO_RATE;
        float body = static_cast<float>(std::sin(phase)) * std::exp(-t * 190.0f) * 0.30f;

        float raw = nextNoise(rng);
        lp += aLp * (raw - lp);
        hpLp += aHp * (lp - hpLp);
        float tick = (lp - hpLp) * std::exp(-t * 320.0f) * 0.35f;

        buf[static_cast<size_t>(i)] = (body + tick) * envIn;
    }
    return packWave(buf, 0.17f);
}

// Сдержанный двойной сигнал мониторинга (D4 -> A3)
Wave makeAlertWave() {
    int n = static_cast<int>(AUDIO_RATE * 0.31f);
    std::vector<float> buf(static_cast<size_t>(n), 0.0f);
    float lp = 0.0f;
    float aLp = lpAlpha(1050.0f);

    auto pulseSample = [](float dt, float dur, double freq) -> float {
        if (dt < 0.0f || dt >= dur) return 0.0f;
        float atk = std::min(1.0f, dt / 0.008f);
        float rel = std::min(1.0f, (dur - dt) / 0.025f);
        float decay = std::exp(-dt * 12.0f);
        float s1 = static_cast<float>(std::sin(TWO_PI * freq * dt));
        float s2 = static_cast<float>(std::sin(TWO_PI * freq * 2.0 * dt)) * 0.12f * std::exp(-dt * 24.0f);
        return (s1 + s2) * atk * rel * (0.45f + 0.55f * decay);
    };

    for (int i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(AUDIO_RATE);
        float x = pulseSample(t, 0.115f, 293.66) + pulseSample(t - 0.155f, 0.145f, 220.00);
        lp += aLp * (x - lp);
        buf[static_cast<size_t>(i)] = lp;
    }
    return packWave(buf, 0.28f);
}

// Тёплый мягкий аккорд закрытия смены (D-мажор)
Wave makeVictoryWave() {
    int n = static_cast<int>(AUDIO_RATE * 0.72f);
    std::vector<float> buf(static_cast<size_t>(n), 0.0f);
    float lp = 0.0f;
    float aLp = lpAlpha(1700.0f);

    struct Note { float start; double freq; float amp; };
    const Note notes[4] = {
        {0.00f, 146.83, 0.22f},
        {0.00f, 293.66, 0.42f},
        {0.085f, 369.99, 0.36f},
        {0.17f, 440.00, 0.38f}
    };

    for (int i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(AUDIO_RATE);
        float sum = 0.0f;
        for (const auto& nt : notes) {
            float dt = t - nt.start;
            if (dt < 0.0f) continue;
            float atk = std::min(1.0f, dt / 0.014f);
            float env = atk * std::exp(-dt * 4.4f);
            float fund = static_cast<float>(std::sin(TWO_PI * nt.freq * dt));
            float over = static_cast<float>(std::sin(TWO_PI * nt.freq * 2.0 * dt)) * 0.16f * std::exp(-dt * 11.0f);
            sum += (fund + over) * env * nt.amp;
        }
        lp += aLp * (sum - lp);
        buf[static_cast<size_t>(i)] = lp;
    }
    return packWave(buf, 0.30f);
}

}

Texture2D SpriteBank::finalizePixelTexture(Image img) {
    Texture2D tex = LoadTextureFromImage(img);
    SetTextureFilter(tex, TEXTURE_FILTER_POINT);
    UnloadImage(img);
    return tex;
}

void SpriteBank::init() {
    for (int i = 0; i < 4; ++i) {
        floorTiles[i] = finalizePixelTexture(makeFloorTile(i));
    }
    for (int i = 0; i < 2; ++i) {
        wallTiles[i] = finalizePixelTexture(makeWallTile(i));
    }
    for (int f = 0; f < ANIM_FRAMES; ++f) {
        ispNode[f]     = finalizePixelTexture(makeResourceNode(false, f));
        archiveNode[f] = finalizePixelTexture(makeResourceNode(true, f));

        cableStraight[f] = finalizePixelTexture(makeBeltStraight(false, f));
        cableLeft[f]     = finalizePixelTexture(makeBeltCorner(false, true, f));
        cableRight[f]    = finalizePixelTexture(makeBeltCorner(false, false, f));

        fiberStraight[f] = finalizePixelTexture(makeBeltStraight(true, f));
        fiberLeft[f]     = finalizePixelTexture(makeBeltCorner(true, true, f));
        fiberRight[f]    = finalizePixelTexture(makeBeltCorner(true, false, f));
    }

    for (size_t b = 1; b < static_cast<size_t>(BuildingType::Count); ++b) {
        BuildingType bt = static_cast<BuildingType>(b);
        for (int f = 0; f < ANIM_FRAMES; ++f) {
            building[b][f] = finalizePixelTexture(makeBuildingSprite(bt, f));
        }
    }

    for (size_t p = 1; p < static_cast<size_t>(PacketType::Count); ++p) {
        packet[p] = finalizePixelTexture(makePacketSprite(static_cast<PacketType>(p)));
    }

    portraitPalych = finalizePixelTexture(makePortraitPalych());
    portraitRoy    = finalizePixelTexture(makePortraitRoy());
}

void SpriteBank::unload() {
    auto safeUnload = [](Texture2D& t) {
        if (t.id != 0) {
            UnloadTexture(t);
            t = Texture2D{};
        }
    };
    for (auto& t : floorTiles) safeUnload(t);
    for (auto& t : wallTiles) safeUnload(t);
    for (auto& t : ispNode) safeUnload(t);
    for (auto& t : archiveNode) safeUnload(t);
    for (auto& t : cableStraight) safeUnload(t);
    for (auto& t : cableLeft) safeUnload(t);
    for (auto& t : cableRight) safeUnload(t);
    for (auto& t : fiberStraight) safeUnload(t);
    for (auto& t : fiberLeft) safeUnload(t);
    for (auto& t : fiberRight) safeUnload(t);
    for (auto& arr : building) {
        for (auto& t : arr) safeUnload(t);
    }
    for (auto& t : packet) safeUnload(t);
    safeUnload(portraitPalych);
    safeUnload(portraitRoy);
}

void SoundBank::init() {
    if (!IsAudioDeviceReady()) return;

    auto load = [](Wave w) {
        if (!w.data) return Sound{};
        Sound s = LoadSoundFromWave(w);
        UnloadWave(w);
        return s;
    };

    sfxPlace   = load(makePlaceWave());
    sfxRemove  = load(makeRemoveWave());
    sfxBlock   = load(makeBlockWave());
    sfxAlert   = load(makeAlertWave());
    sfxVictory = load(makeVictoryWave());
    initialized = true;
}

void SoundBank::unload() {
    if (!initialized) return;
    UnloadSound(sfxPlace);
    UnloadSound(sfxRemove);
    UnloadSound(sfxBlock);
    UnloadSound(sfxAlert);
    UnloadSound(sfxVictory);
    initialized = false;
}

void SoundBank::playPlace() {
    if (!initialized || muted) return;
    double now = GetTime();
    if (now - lastPlaceTime < 0.045) return;
    lastPlaceTime = now;
    pitchStep = pitchStep * 1664525u + 1013904223u;
    float jitter = static_cast<float>((pitchStep >> 16) & 0xFF) / 255.0f;
    SetSoundPitch(sfxPlace, 0.94f + jitter * 0.12f);
    PlaySound(sfxPlace);
}

void SoundBank::playRemove() {
    if (!initialized || muted) return;
    double now = GetTime();
    if (now - lastRemoveTime < 0.055) return;
    lastRemoveTime = now;
    pitchStep = pitchStep * 1664525u + 1013904223u;
    float jitter = static_cast<float>((pitchStep >> 16) & 0xFF) / 255.0f;
    SetSoundPitch(sfxRemove, 0.95f + jitter * 0.10f);
    PlaySound(sfxRemove);
}

void SoundBank::playAlert() {
    if (initialized && !muted) PlaySound(sfxAlert);
}

void SoundBank::playVictory() {
    if (initialized && !muted) PlaySound(sfxVictory);
}

void SoundBank::playBlock() {
    if (!initialized || muted) return;
    double now = GetTime();
    if (now - lastBlockPlayTime >= 0.65) {
        lastBlockPlayTime = now;
        pitchStep = pitchStep * 1664525u + 1013904223u;
        float jitter = static_cast<float>((pitchStep >> 16) & 0xFF) / 255.0f;
        SetSoundPitch(sfxBlock, 0.93f + jitter * 0.14f);
        PlaySound(sfxBlock);
    }
}

}
