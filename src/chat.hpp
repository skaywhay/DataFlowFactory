#pragma once

#include <string>
#include <vector>
#include "font_ui.hpp"
#include "levels.hpp"
#include "sprites.hpp"

namespace df {

std::string utf8Prefix(const std::string& s, size_t maxCodepoints);
size_t utf8Length(const std::string& s);

class ChatTranscript {
public:
    std::vector<ChatLine> lines;
    size_t visibleCount = 0;
    float charProgress = 0.0f;

    static constexpr float CHARS_PER_SEC = 45.0f;

    void setLines(const std::vector<ChatLine>& newLines);
    void revealAll();
    void update(float dt);
    bool advance();

    bool isCurrentLineComplete() const;
    bool isAllComplete() const;

    float draw(const Fonts& fonts, const SpriteBank& sprites, float x, float y, float w) const;
};

class LiveChatBox {
public:
    bool active = false;
    Speaker speaker = Speaker::Palych;
    std::string fullText;
    float charProgress = 0.0f;
    float autoHideTimer = -1.0f; // < 0 — висит до замены

    void show(Speaker who, const std::string& text, float autoHideSec = -1.0f);
    void clear();
    void finishTyping();
    void update(float dt);
    bool isComplete() const;

    Rectangle computeRect(const Fonts& fonts, float x, float bottomY, float width,
                          bool showContinueHint) const;
    bool draw(const Fonts& fonts, const SpriteBank& sprites, float x, float bottomY, float width,
              bool showContinueHint) const;
};

}
