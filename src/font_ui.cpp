#include "font_ui.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>
#include "theme.hpp"

namespace df {

namespace {

std::vector<int> buildCodepoints() {
    std::vector<int> cps;
    cps.reserve(460);
    for (int cp = 32; cp <= 126; ++cp) cps.push_back(cp);
    for (int cp = 0x0400; cp <= 0x045F; ++cp) cps.push_back(cp);
    const int extras[] = {
        0x00A0, 0x00AB, 0x00BB, 0x00B0, 0x00B7, 0x00D7,
        0x2013, 0x2014, 0x2026, 0x2116, 0x2212,
        0x2190, 0x2191, 0x2192, 0x2193, 0x201E, 0x201C
    };
    for (int cp : extras) cps.push_back(cp);
    return cps;
}

std::string normalizeDir(std::string dir) {
    for (char& c : dir) {
        if (c == '\\') c = '/';
    }
    if (!dir.empty() && dir.back() != '/') {
        dir.push_back('/');
    }
    return dir;
}

std::vector<std::string> buildFontDirs() {
    std::vector<std::string> dirs;
    if (const char* appDir = GetApplicationDirectory(); appDir && appDir[0] != '\0') {
        dirs.push_back(normalizeDir(appDir) + "fonts/");
    }
    if (const char* winDir = std::getenv("WINDIR"); winDir && winDir[0] != '\0') {
        dirs.push_back(normalizeDir(winDir) + "Fonts/");
    }
    if (const char* localApp = std::getenv("LOCALAPPDATA"); localApp && localApp[0] != '\0') {
        dirs.push_back(normalizeDir(localApp) + "Microsoft/Windows/Fonts/");
    }
    dirs.push_back("C:/Windows/Fonts/");
    return dirs;
}

std::string pickExisting(const std::vector<std::string>& dirs,
                         const char* const* fileNames, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        for (const std::string& dir : dirs) {
            std::string full = dir + fileNames[i];
            if (FileExists(full.c_str())) return full;
        }
    }
    return {};
}

Font loadExactFont(const std::string& path, int pxSize, const std::vector<int>& cps) {
    if (path.empty()) return GetFontDefault();
    Font f = LoadFontEx(path.c_str(), pxSize, const_cast<int*>(cps.data()), static_cast<int>(cps.size()));
    if (f.texture.id != 0 && f.glyphCount > 100) {
        SetTextureFilter(f.texture, TEXTURE_FILTER_BILINEAR);
        return f;
    }
    if (f.texture.id != 0) UnloadFont(f);
    return GetFontDefault();
}

}

void Fonts::init(float textScale) {
    scale = std::clamp(textScale, 0.85f, 1.5f);
    const std::vector<int> cps = buildCodepoints();
    const std::vector<std::string> fontDirs = buildFontDirs();

    const char* uiRegNames[]  = {"segoeui.ttf", "arial.ttf"};
    const char* uiSemiNames[] = {"seguisb.ttf", "segoeui.ttf", "arial.ttf"};
    const char* monoNames[]   = {"consola.ttf", "lucon.ttf"};

    std::string uiReg  = pickExisting(fontDirs, uiRegNames, 2);
    std::string uiSemi = pickExisting(fontDirs, uiSemiNames, 3);
    std::string mono   = pickExisting(fontDirs, monoNames, 2);

    int s13 = static_cast<int>(std::round(13.0f * scale));
    int s15 = static_cast<int>(std::round(15.0f * scale));
    int s18 = static_cast<int>(std::round(18.0f * scale));
    int s26 = static_cast<int>(std::round(26.0f * scale));
    int s40 = static_cast<int>(std::round(40.0f * (0.5f + 0.5f * scale)));

    ui13   = loadExactFont(uiReg,  s13, cps);
    ui15   = loadExactFont(uiReg,  s15, cps);
    ui18   = loadExactFont(uiReg,  s18, cps);
    ui26s  = loadExactFont(uiSemi, s26, cps);
    ui40s  = loadExactFont(uiSemi, s40, cps);
    mono13 = loadExactFont(mono,   s13, cps);
    mono15 = loadExactFont(mono,   s15, cps);

    loaded = (ui15.texture.id != 0 && ui15.glyphCount > 200 &&
              mono13.texture.id != 0 && mono13.glyphCount > 200);
}

void Fonts::reload(float textScale) {
    unload();
    init(textScale);
}

void Fonts::unload() {
    auto safeUnload = [](Font& f) {
        if (f.texture.id != 0 && f.texture.id != GetFontDefault().texture.id) {
            UnloadFont(f);
        }
        f = Font{};
    };
    safeUnload(ui13);
    safeUnload(ui15);
    safeUnload(ui18);
    safeUnload(ui26s);
    safeUnload(ui40s);
    safeUnload(mono13);
    safeUnload(mono15);
    loaded = false;
}

void drawText(const Font& font, const std::string& text, float x, float y, Color color) {
    float sz = static_cast<float>(font.baseSize);
    DrawTextEx(font, text.c_str(), {std::round(x), std::round(y)}, sz, 0.0f, color);
}

float measureText(const Font& font, const std::string& text) {
    float sz = static_cast<float>(font.baseSize);
    return MeasureTextEx(font, text.c_str(), sz, 0.0f).x;
}

float drawTextWrapped(const Font& font, const std::string& text, Rectangle bounds, Color color, float lineGap) {
    float sz = static_cast<float>(font.baseSize);
    float lineStep = sz + lineGap;
    float curY = bounds.y;

    size_t pos = 0;
    const size_t n = text.size();

    while (pos < n) {
        size_t nlPos = text.find('\n', pos);
        size_t paraEnd = (nlPos == std::string::npos) ? n : nlPos;
        std::string para = text.substr(pos, paraEnd - pos);

        if (para.empty()) {
            curY += lineStep;
        } else {
            size_t wp = 0;
            std::string line;
            while (wp < para.size()) {
                while (wp < para.size() && para[wp] == ' ') ++wp;
                if (wp >= para.size()) break;
                size_t we = wp;
                while (we < para.size() && para[we] != ' ') ++we;
                std::string word = para.substr(wp, we - wp);
                wp = we;

                std::string candidate = line.empty() ? word : (line + " " + word);
                if (!line.empty() && measureText(font, candidate) > bounds.width) {
                    if (bounds.height <= 0.0f || (curY + sz) <= (bounds.y + bounds.height)) {
                        drawText(font, line, bounds.x, curY, color);
                    }
                    curY += lineStep;
                    line = word;
                } else {
                    line = std::move(candidate);
                }
            }
            if (!line.empty()) {
                if (bounds.height <= 0.0f || (curY + sz) <= (bounds.y + bounds.height)) {
                    drawText(font, line, bounds.x, curY, color);
                }
                curY += lineStep;
            }
        }

        pos = (nlPos == std::string::npos) ? n : (nlPos + 1);
    }

    return std::max(0.0f, curY - bounds.y - lineGap);
}

void drawPanel(Rectangle rect, Color bg) {
    DrawRectangleRec(rect, bg);
    DrawRectangleLinesEx(rect, 1.0f, theme::hairline);
}

void drawPanelBordered(Rectangle rect, Color bg, Color border, float thickness) {
    DrawRectangleRec(rect, bg);
    DrawRectangleLinesEx(rect, thickness, border);
}

bool drawButton(const Font& font, Rectangle rect, const std::string& label, ButtonKind kind,
                bool enabled, bool active) {
    Vector2 mouse = GetMousePosition();
    bool hovered = enabled && CheckCollisionPointRec(mouse, rect);

    Color bg = BLANK;
    Color border = BLANK;
    Color txt = theme::textPrimary;

    if (kind == ButtonKind::Primary) {
        if (!enabled) {
            bg = theme::bg2;
            txt = theme::textMuted;
            border = theme::hairline;
        } else {
            bg = hovered ? Color{244, 246, 248, 255} : theme::textPrimary;
            txt = theme::bg1;
        }
    } else if (kind == ButtonKind::Secondary) {
        if (!enabled) {
            bg = theme::bg1;
            txt = theme::textMuted;
            border = theme::hairline;
        } else {
            bg = active ? theme::bg3 : (hovered ? theme::bg3 : theme::bg2);
            border = hovered ? theme::hairlineHover : theme::hairline;
            txt = active ? theme::accent : theme::textPrimary;
        }
    } else {
        bg = active ? theme::bg3 : (hovered ? ColorAlpha(theme::bg2, 0.7f) : BLANK);
        txt = !enabled ? theme::textMuted
            : active ? theme::accent
            : (hovered ? theme::textPrimary : theme::textSecondary);
    }

    if (bg.a > 0) DrawRectangleRec(rect, bg);
    if (border.a > 0) DrawRectangleLinesEx(rect, 1.0f, border);

    float tw = measureText(font, label);
    float th = static_cast<float>(font.baseSize);
    float tx = rect.x + (rect.width - tw) * 0.5f;
    float ty = rect.y + (rect.height - th) * 0.5f;
    drawText(font, label, tx, ty, txt);

    return hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

float measureKeycap(const Font& mono13, const std::string& key) {
    return std::ceil(measureText(mono13, key)) + 12.0f;
}

float drawKeycap(const Font& mono13, const std::string& key, float x, float y) {
    float w = measureKeycap(mono13, key);
    float h = static_cast<float>(mono13.baseSize) + 7.0f;
    Rectangle r = {std::round(x), std::round(y), w, h};
    DrawRectangleRec(r, theme::bg2);
    DrawRectangleLinesEx(r, 1.0f, theme::hairlineHover);
    drawText(mono13, key, r.x + 6.0f, r.y + 4.0f, theme::textSecondary);
    return w;
}

float drawTape(const Font& monoFont, const std::string& text, float x, float y) {
    float tw = std::ceil(measureText(monoFont, text));
    float th = static_cast<float>(monoFont.baseSize);
    float w = tw + 16.0f;
    float h = th + 8.0f;
    Rectangle r = {std::round(x), std::round(y), w, h};
    DrawRectangleRec(r, theme::tape);
    drawText(monoFont, text, r.x + 8.0f, r.y + 4.0f, theme::tapeInk);
    return w;
}

void drawProgressLine(Rectangle rect, float ratio, Color fill) {
    ratio = std::clamp(ratio, 0.0f, 1.0f);
    DrawRectangleRec(rect, theme::bg3);
    if (ratio > 0.0f) {
        DrawRectangleRec({rect.x, rect.y, rect.width * ratio, rect.height}, fill);
    }
}

}
