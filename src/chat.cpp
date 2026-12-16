#include "chat.hpp"

#include <algorithm>
#include <cmath>
#include "theme.hpp"

namespace df {

size_t utf8Length(const std::string& s) {
    size_t count = 0;
    for (unsigned char c : s) {
        if ((c & 0xC0) != 0x80) ++count;
    }
    return count;
}

std::string utf8Prefix(const std::string& s, size_t maxCodepoints) {
    size_t count = 0;
    size_t i = 0;
    while (i < s.size()) {
        if ((static_cast<unsigned char>(s[i]) & 0xC0) != 0x80) {
            if (count >= maxCodepoints) break;
            ++count;
        }
        ++i;
    }
    return s.substr(0, i);
}

namespace {

const char* speakerName(Speaker who) {
    switch (who) {
        case Speaker::Palych: return "Палыч";
        case Speaker::Roy:    return "Рой";
        case Speaker::System: return "";
    }
    return "";
}

float drawChatRow(const Fonts& fonts, const SpriteBank& sprites, Speaker who,
                  const std::string& text, float x, float y, float w) {
    if (who == Speaker::System) {
        Rectangle box = {x, y, w, 0.0f};
        float th = drawTextWrapped(fonts.mono13, text, box, theme::textMuted, 4.0f);
        return std::max(20.0f, th);
    }

    constexpr float PORTRAIT = 48.0f;
    constexpr float GAP = 16.0f;

    Texture2D portrait = (who == Speaker::Roy) ? sprites.portraitRoy : sprites.portraitPalych;
    Rectangle pRect = {std::round(x), std::round(y), PORTRAIT, PORTRAIT};
    DrawRectangleRec(pRect, theme::bg2);
    if (portrait.id != 0) {
        Rectangle src = {0.0f, 0.0f, static_cast<float>(portrait.width), static_cast<float>(portrait.height)};
        DrawTexturePro(portrait, src, pRect, {0.0f, 0.0f}, 0.0f, WHITE);
    }
    DrawRectangleLinesEx(pRect, 1.0f, theme::hairline);

    float tx = x + PORTRAIT + GAP;
    float tw = std::max(64.0f, w - PORTRAIT - GAP);

    Color nameCol = (who == Speaker::Roy) ? theme::danger : theme::textSecondary;
    drawText(fonts.ui13, speakerName(who), tx, y, nameCol);

    float nameH = static_cast<float>(fonts.ui13.baseSize) + 6.0f;
    const Font& bodyFont = (who == Speaker::Roy) ? fonts.mono15 : fonts.ui15;
    Color bodyCol = (who == Speaker::Roy) ? theme::danger : theme::textPrimary;
    float textH = drawTextWrapped(bodyFont, text, {tx, y + nameH, tw, 0.0f}, bodyCol, 5.0f);
    return std::max(PORTRAIT, nameH + textH);
}

}

void ChatTranscript::setLines(const std::vector<ChatLine>& newLines) {
    lines = newLines;
    visibleCount = lines.empty() ? 0 : 1;
    charProgress = 0.0f;
}

void ChatTranscript::revealAll() {
    visibleCount = lines.size();
    if (!lines.empty()) {
        charProgress = static_cast<float>(utf8Length(lines.back().text));
    }
}

bool ChatTranscript::isCurrentLineComplete() const {
    if (visibleCount == 0 || lines.empty()) return true;
    size_t len = utf8Length(lines[visibleCount - 1].text);
    return static_cast<size_t>(charProgress) >= len;
}

bool ChatTranscript::isAllComplete() const {
    return visibleCount >= lines.size() && isCurrentLineComplete();
}

void ChatTranscript::update(float dt) {
    if (visibleCount == 0 || lines.empty()) return;
    size_t len = utf8Length(lines[visibleCount - 1].text);
    if (static_cast<size_t>(charProgress) < len) {
        charProgress = std::min(static_cast<float>(len), charProgress + CHARS_PER_SEC * dt);
    }
}

bool ChatTranscript::advance() {
    if (lines.empty() || visibleCount == 0) return false;
    size_t len = utf8Length(lines[visibleCount - 1].text);
    if (static_cast<size_t>(charProgress) < len) {
        charProgress = static_cast<float>(len);
        return true;
    }
    if (visibleCount < lines.size()) {
        ++visibleCount;
        charProgress = 0.0f;
        return true;
    }
    return false;
}

float ChatTranscript::draw(const Fonts& fonts, const SpriteBank& sprites, float x, float y, float w) const {
    float curY = y;
    for (size_t i = 0; i < visibleCount && i < lines.size(); ++i) {
        std::string txt = lines[i].text;
        if (i + 1 == visibleCount) {
            txt = utf8Prefix(txt, static_cast<size_t>(charProgress));
        }
        float rowH = drawChatRow(fonts, sprites, lines[i].who, txt, x, curY, w);
        curY += rowH + 20.0f;
    }
    return std::max(0.0f, curY - y - 20.0f);
}

void LiveChatBox::show(Speaker who, const std::string& text, float autoHideSec) {
    active = true;
    speaker = who;
    fullText = text;
    charProgress = 0.0f;
    autoHideTimer = autoHideSec;
}

void LiveChatBox::clear() {
    active = false;
    fullText.clear();
    charProgress = 0.0f;
    autoHideTimer = -1.0f;
}

void LiveChatBox::finishTyping() {
    charProgress = static_cast<float>(utf8Length(fullText));
}

bool LiveChatBox::isComplete() const {
    return static_cast<size_t>(charProgress) >= utf8Length(fullText);
}

void LiveChatBox::update(float dt) {
    if (!active) return;
    size_t len = utf8Length(fullText);
    if (static_cast<size_t>(charProgress) < len) {
        charProgress = std::min(static_cast<float>(len), charProgress + ChatTranscript::CHARS_PER_SEC * dt);
    } else if (autoHideTimer > 0.0f) {
        autoHideTimer -= dt;
        if (autoHideTimer <= 0.0f) {
            clear();
        }
    }
}

Rectangle LiveChatBox::computeRect(const Fonts& fonts, float x, float bottomY, float width,
                                   bool showContinueHint) const {
    if (!active) return {0.0f, 0.0f, 0.0f, 0.0f};

    // Считаем высоту полного текста заранее, чтобы панель не прыгала при печати
    float innerW = width - 32.0f - ((speaker == Speaker::System) ? 0.0f : 64.0f);
    const Font& bodyFont = (speaker == Speaker::System) ? fonts.mono13
                         : (speaker == Speaker::Roy) ? fonts.mono15
                         : fonts.ui15;
    float lineGap = (speaker == Speaker::System) ? 4.0f : 5.0f;
    float estH = 0.0f;
    {
        float sz = static_cast<float>(bodyFont.baseSize);
        float step = sz + lineGap;
        size_t pos = 0;
        std::string line;
        int lineCount = 1;
        while (pos < fullText.size()) {
            while (pos < fullText.size() && fullText[pos] == ' ') ++pos;
            if (pos >= fullText.size()) break;
            size_t end = pos;
            while (end < fullText.size() && fullText[end] != ' ') ++end;
            std::string word = fullText.substr(pos, end - pos);
            pos = end;
            std::string cand = line.empty() ? word : (line + " " + word);
            if (!line.empty() && measureText(bodyFont, cand) > innerW) {
                ++lineCount;
                line = word;
            } else {
                line = std::move(cand);
            }
        }
        estH = static_cast<float>(lineCount) * step;
    }

    float nameH = static_cast<float>(fonts.ui13.baseSize) + 6.0f;
    float contentH = (speaker == Speaker::System) ? std::max(24.0f, estH) : std::max(48.0f, nameH + estH);
    float footerH = showContinueHint ? (static_cast<float>(fonts.mono13.baseSize) + 16.0f) : 0.0f;
    float panelH = std::ceil((32.0f + contentH + footerH) / 4.0f) * 4.0f;
    return {std::round(x), std::round(bottomY - panelH), width, panelH};
}

bool LiveChatBox::draw(const Fonts& fonts, const SpriteBank& sprites, float x, float bottomY, float width,
                       bool showContinueHint) const {
    if (!active) return false;

    std::string shown = utf8Prefix(fullText, static_cast<size_t>(charProgress));
    Rectangle panel = computeRect(fonts, x, bottomY, width, showContinueHint);

    drawPanel(panel, theme::bg1);
    drawChatRow(fonts, sprites, speaker, shown, panel.x + 16.0f, panel.y + 16.0f, width - 32.0f);

    if (showContinueHint) {
        float keyH = static_cast<float>(fonts.mono13.baseSize) + 7.0f;
        float fy = panel.y + panel.height - keyH - 10.0f;
        float kw = drawKeycap(fonts.mono13, "Enter", panel.x + 16.0f, fy);
        drawText(fonts.ui13, "Далее", panel.x + 16.0f + kw + 8.0f,
                 fy + (keyH - static_cast<float>(fonts.ui13.baseSize)) * 0.5f, theme::textSecondary);
    }

    return CheckCollisionPointRec(GetMousePosition(), panel) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

}
