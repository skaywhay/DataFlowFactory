#pragma once

#include <string>
#include <raylib.h>

namespace df {

struct Fonts {
    Font ui13{};
    Font ui15{};
    Font ui18{};
    Font ui26s{};
    Font ui40s{};
    Font mono13{};
    Font mono15{};
    float scale = 1.0f;
    bool loaded = false;

    void init(float textScale = 1.0f);
    void reload(float textScale);
    void unload();
};

enum class ButtonKind {
    Primary,
    Secondary,
    Ghost
};

void drawText(const Font& font, const std::string& text, float x, float y, Color color);
float measureText(const Font& font, const std::string& text);
float drawTextWrapped(const Font& font, const std::string& text, Rectangle bounds, Color color, float lineGap = 4.0f);

void drawPanel(Rectangle rect, Color bg);
void drawPanelBordered(Rectangle rect, Color bg, Color border, float thickness = 1.0f);

bool drawButton(const Font& font, Rectangle rect, const std::string& label, ButtonKind kind,
                bool enabled = true, bool active = false);

float drawKeycap(const Font& mono13, const std::string& key, float x, float y);
float measureKeycap(const Font& mono13, const std::string& key);

float drawTape(const Font& monoFont, const std::string& text, float x, float y);
void drawProgressLine(Rectangle rect, float ratio, Color fill);

}
