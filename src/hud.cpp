#include "game.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include "theme.hpp"

namespace df {

void Game::drawTopHud() {
    float sw = static_cast<float>(GetScreenWidth());
    drawPanel({0.0f, 0.0f, sw, TOP_BAR_H}, theme::bg1);

    std::string tapeLabel = isFreeplay
        ? ("Свободная смена · SLA " + std::to_string(freeplay.contractsDone))
        : ("Смена " + std::to_string(currentLevel().number) + " · " + currentLevel().title);
    drawTape(fonts.mono13, tapeLabel, 16.0f, 13.0f);

    float rx = sw - 16.0f;

    float escW = measureKeycap(fonts.mono13, "Esc");
    float menuTextW = measureText(fonts.ui13, "Меню");
    float menuBtnW = menuTextW + escW + 24.0f;
    rx -= menuBtnW;
    Rectangle menuRect = {rx, 8.0f, menuBtnW, 32.0f};
    Vector2 mouse = GetMousePosition();
    bool menuHover = !paused && CheckCollisionPointRec(mouse, menuRect);
    if (menuHover) {
        DrawRectangleRec(menuRect, theme::bg2);
    }
    drawText(fonts.ui13, "Меню", menuRect.x + 8.0f, menuRect.y + 9.0f,
             menuHover ? theme::textPrimary : theme::textSecondary);
    drawKeycap(fonts.mono13, "Esc", menuRect.x + 8.0f + menuTextW + 8.0f, menuRect.y + 7.0f);
    if (menuHover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        queueAction(UiAction::SetPaused, 1);
    }

    rx -= 16.0f;

    struct SpeedSeg { const char* lbl; bool pauseMode; int speedVal; };
    const SpeedSeg segs[4] = {
        {"||", true, 1},
        {"1×", false, 1},
        {"2×", false, 2},
        {"4×", false, 4}
    };
    constexpr float SEG_W = 36.0f;
    constexpr float SEG_H = 32.0f;
    float segTotalW = SEG_W * 4.0f;
    rx -= segTotalW;
    Rectangle segGroup = {rx, 8.0f, segTotalW, SEG_H};
    DrawRectangleRec(segGroup, theme::bg2);
    DrawRectangleLinesEx(segGroup, 1.0f, theme::hairline);

    for (int i = 0; i < 4; ++i) {
        Rectangle sr = {segGroup.x + i * SEG_W, segGroup.y, SEG_W, SEG_H};
        bool active = segs[i].pauseMode ? simPaused : (!simPaused && simSpeed == segs[i].speedVal);
        bool hov = !paused && CheckCollisionPointRec(mouse, sr);
        if (active) {
            DrawRectangleRec(sr, theme::bg3);
        } else if (hov) {
            DrawRectangleRec(sr, ColorAlpha(theme::bg3, 0.55f));
        }
        float lw = measureText(fonts.mono13, segs[i].lbl);
        Color col = active ? theme::accent : (hov ? theme::textPrimary : theme::textSecondary);
        drawText(fonts.mono13, segs[i].lbl, sr.x + (SEG_W - lw) * 0.5f, sr.y + 9.0f, col);
        if (hov && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            if (segs[i].pauseMode) {
                simPaused = !simPaused;
            } else {
                simPaused = false;
                simSpeed = segs[i].speedVal;
            }
        }
    }

    rx -= 24.0f;

    char pwrBuf[64];
    std::snprintf(pwrBuf, sizeof(pwrBuf), "Питание %d / %d кВт", world.powerDemandKw, world.powerGenKw);
    bool shortage = (world.powerDemandKw > world.powerGenKw);
    Color pwrCol = shortage ? theme::danger : theme::textSecondary;
    float pwrW = measureText(fonts.ui13, pwrBuf);
    rx -= pwrW;
    drawText(fonts.ui13, pwrBuf, rx, 17.0f, pwrCol);

    rx -= 24.0f;

    char monBuf[32];
    std::snprintf(monBuf, sizeof(monBuf), "$ %d", world.money);
    float monW = measureText(fonts.mono15, monBuf);
    rx -= monW;
    drawText(fonts.mono15, monBuf, rx, 16.0f, theme::textPrimary);
}

Rectangle Game::getObjectivesRect() const {
    float sw = static_cast<float>(GetScreenWidth());
    float cardW = std::round(280.0f * (0.4f + 0.6f * fonts.scale));
    float rowStep = std::max(36.0f, static_cast<float>(fonts.ui13.baseSize) + 22.0f);
    float metaStep = std::max(24.0f, static_cast<float>(fonts.ui13.baseSize) + 10.0f);

    if (isFreeplay) {
        int objRows = (freeplay.activeContract.target2 > 0) ? 2 : 1;
        bool hasIncident = (freeplay.incidentKind != IncidentKind::None);
        float headH = metaStep + 4.0f;
        float extraH = (hasIncident ? metaStep : 0.0f) + metaStep * 2.0f;
        float cardH = 32.0f + headH + objRows * rowStep + extraH;
        return {sw - cardW - 16.0f, TOP_BAR_H + 16.0f, cardW, cardH};
    }

    const LevelDef& lvl = currentLevel();
    int rows = static_cast<int>(lvl.objectives.size());
    bool showPenalties = (lvl.maxPenalties >= 0);

    float penH = showPenalties ? metaStep : 0.0f;
    float cardH = 32.0f + rows * rowStep + penH;
    return {sw - cardW - 16.0f, TOP_BAR_H + 16.0f, cardW, cardH};
}

Rectangle Game::getLiveChatRect() const {
    float sh = static_cast<float>(GetScreenHeight());
    bool awaitingNext = (!isFreeplay && tutorialIdx < currentLevel().tutorial.size() &&
                         currentLevel().tutorial[tutorialIdx].cond == StepCond::Next);
    return liveChat.computeRect(fonts, 16.0f, sh - HOTBAR_H - 16.0f, 420.0f, awaitingNext);
}

void Game::drawObjectivesCard() {
    Rectangle card = getObjectivesRect();
    float cardW = card.width;
    float rowStep = std::max(36.0f, static_cast<float>(fonts.ui13.baseSize) + 22.0f);
    float metaStep = std::max(24.0f, static_cast<float>(fonts.ui13.baseSize) + 10.0f);
    float barOffset = static_cast<float>(fonts.ui13.baseSize) + 7.0f;
    drawPanel(card, theme::bg1);

    float y = card.y + 16.0f;
    if (isFreeplay) {
        const SlaContract& c = freeplay.activeContract;
        drawText(fonts.ui13, c.clientName[0] ? c.clientName : "Выбор контракта",
                 card.x + 16.0f, y, theme::textPrimary);
        std::string tStr = formatTime(freeplay.contractTimeLeft);
        float tw = measureText(fonts.mono13, tStr);
        Color tCol = (freeplay.contractTimeLeft <= 20.0f && !freeplay.pickingContract)
            ? theme::danger : theme::accent;
        drawText(fonts.mono13, tStr, card.x + cardW - 16.0f - tw, y, tCol);
        y += metaStep + 4.0f;

        auto drawGoal = [&](const char* lbl, int cur, int tgt) {
            if (tgt <= 0) return;
            bool done = (cur >= tgt);
            drawText(fonts.ui13, lbl, card.x + 16.0f, y, theme::textSecondary);
            char cntBuf[32];
            std::snprintf(cntBuf, sizeof(cntBuf), "%d / %d", std::min(cur, tgt), tgt);
            float cw = measureText(fonts.mono13, cntBuf);
            drawText(fonts.mono13, cntBuf, card.x + cardW - 16.0f - cw, y,
                     done ? theme::success : theme::textPrimary);
            float ratio = static_cast<float>(cur) / static_cast<float>(tgt);
            drawProgressLine({card.x + 16.0f, y + barOffset, cardW - 32.0f, 2.0f},
                             ratio, done ? theme::success : theme::accent);
            y += rowStep;
        };

        drawGoal(c.label1, freeplay.contractProgress1(world), c.target1);
        if (c.target2 > 0) {
            drawGoal(c.label2, freeplay.contractProgress2(world), c.target2);
        }

        if (freeplay.incidentKind != IncidentKind::None) {
            std::string incLbl = std::string(freeplay.incidentWarning ? "Скоро: " : "") +
                                 FreeplayState::incidentNameRu(freeplay.incidentKind);
            Color incCol = freeplay.incidentWarning ? theme::accent : theme::danger;
            drawText(fonts.ui13, incLbl, card.x + 16.0f, y + 2.0f, incCol);
            std::string itStr = formatTime(freeplay.incidentTimer);
            float itw = measureText(fonts.mono13, itStr);
            drawText(fonts.mono13, itStr, card.x + cardW - 16.0f - itw, y + 2.0f, incCol);
            y += metaStep;
        }

        drawText(fonts.ui13, "Нарушения SLA", card.x + 16.0f, y + 2.0f, theme::textSecondary);
        char sBuf[24];
        std::snprintf(sBuf, sizeof(sBuf), "%d / %d", freeplay.slaStrikes, FreeplayState::MAX_STRIKES);
        float swTxt = measureText(fonts.mono13, sBuf);
        drawText(fonts.mono13, sBuf, card.x + cardW - 16.0f - swTxt, y + 2.0f,
                 freeplay.slaStrikes > 0 ? theme::danger : theme::textMuted);
        y += metaStep;

        int cDdos = freeplay.contractDdosPenalties(world);
        drawText(fonts.ui13, "DDoS контракта", card.x + 16.0f, y + 2.0f, theme::textSecondary);
        char dBuf[24];
        std::snprintf(dBuf, sizeof(dBuf), "%d / %d", cDdos, FreeplayState::MAX_CONTRACT_DDOS);
        float dwTxt = measureText(fonts.mono13, dBuf);
        drawText(fonts.mono13, dBuf, card.x + cardW - 16.0f - dwTxt, y + 2.0f,
                 cDdos > 0 ? theme::danger : theme::textMuted);
        return;
    }

    const LevelDef& lvl = currentLevel();
    bool showPenalties = (lvl.maxPenalties >= 0);

    for (const auto& obj : lvl.objectives) {
        int cur = objectiveCurrent(world, obj);
        bool done = (cur >= obj.target);

        drawText(fonts.ui13, obj.label, card.x + 16.0f, y, theme::textSecondary);

        char cntBuf[32];
        std::snprintf(cntBuf, sizeof(cntBuf), "%d / %d", std::min(cur, obj.target), obj.target);
        float cw = measureText(fonts.mono13, cntBuf);
        drawText(fonts.mono13, cntBuf, card.x + cardW - 16.0f - cw, y,
                 done ? theme::success : theme::textPrimary);

        float ratio = (obj.target > 0) ? static_cast<float>(cur) / static_cast<float>(obj.target) : 1.0f;
        drawProgressLine({card.x + 16.0f, y + barOffset, cardW - 32.0f, 2.0f},
                         ratio, done ? theme::success : theme::accent);
        y += rowStep;
    }

    if (showPenalties) {
        drawText(fonts.ui13, "Штрафы DDoS", card.x + 16.0f, y + 4.0f, theme::textSecondary);
        char penBuf[32];
        std::snprintf(penBuf, sizeof(penBuf), "%d / %d", world.ddosPenalties, lvl.maxPenalties);
        float pw = measureText(fonts.mono13, penBuf);
        Color pCol = (world.ddosPenalties > 0) ? theme::danger : theme::textMuted;
        drawText(fonts.mono13, penBuf, card.x + cardW - 16.0f - pw, y + 4.0f, pCol);
    }
}

void Game::drawInspectorCard(int hx, int hy) {
    if (!world.inBounds(hx, hy)) return;
    const Tile& t = world.at(hx, hy);
    bool isSourceGround = (t.ground == TileGround::IspNode || t.ground == TileGround::ArchiveNode);
    if (t.type == BuildingType::None && !isSourceGround) return;

    float sw = static_cast<float>(GetScreenWidth());
    float objCardH = getObjectivesRect().height;

    struct InfoRow { std::string k; std::string v; Color vCol; bool mono; };
    std::vector<InfoRow> rows;

    std::string headerTitle;
    std::string status;
    Color statusCol = theme::textSecondary;

    if (t.type == BuildingType::None) {
        if (t.ground == TileGround::ArchiveNode) {
            headerTitle = "Архив данных";
            rows.push_back({"Выдаёт", "Готовый JSON", theme::success, false});
            rows.push_back({"DDoS", "Нет", theme::textSecondary, false});
        } else {
            headerTitle = "Канал ISP";
            rows.push_back({"Выдаёт", world.ddosEvery > 0 ? "RAW + DDoS" : "RAW", theme::textPrimary, true});
        }
        status = "Ставится: Сетевой порт";
        statusCol = theme::textSecondary;
    } else {
        const BuildingMeta& bm = buildingMeta(t.type);
        headerTitle = bm.nameRu;

        if (t.type == BuildingType::Ingress) {
            if (t.ground == TileGround::ArchiveNode) {
                rows.push_back({"Выдаёт", "JSON", theme::success, true});
            } else if (t.ground == TileGround::IspNode) {
                rows.push_back({"Выдаёт", world.ddosEvery > 0 ? "RAW + DDoS" : "RAW", theme::textPrimary, true});
            }
        }
        if (bm.rotatable) {
            rows.push_back({"Выход", dirNameRu(t.dir), theme::textPrimary, false});
        }
        if (bm.heatPerSec > 0.0f) {
            char tb[32];
            Color tc = theme::textPrimary;
            if (t.temperature > 75.0f) {
                std::snprintf(tb, sizeof(tb), "%.0f °C", t.temperature);
                tc = theme::danger;
            } else if (t.thermalEff > 1.01f) {
                std::snprintf(tb, sizeof(tb), "%.0f °C (+12%%)", t.temperature);
                tc = theme::success;
            } else {
                std::snprintf(tb, sizeof(tb), "%.0f °C", t.temperature);
            }
            rows.push_back({"Температура", tb, tc, true});
        }

        std::string bufStr;
        for (size_t p = 1; p < static_cast<size_t>(PacketType::Count); ++p) {
            if (t.inBuf[p] > 0) {
                if (!bufStr.empty()) bufStr += ", ";
                bufStr += std::string(packetMeta(static_cast<PacketType>(p)).code) + " " + std::to_string(t.inBuf[p]);
            }
        }
        if (!bufStr.empty()) {
            rows.push_back({"Буфер", bufStr, theme::textPrimary, true});
        }

        status = "Ожидание";
        if (bm.powerKw > 0 && world.powerRatio <= 0.01f) {
            status = "Нет питания";
            statusCol = theme::danger;
        } else if (t.temperature > 75.0f) {
            status = "Перегрев, работает медленнее";
            statusCol = theme::danger;
        } else if (t.outputItem != PacketType::None) {
            status = "Выход заблокирован";
            statusCol = theme::accent;
        } else if (isBeltLike(t.type) &&
                   (t.slotIn.item != PacketType::None || t.slotOut.item != PacketType::None)) {
            status = "Передача";
            statusCol = theme::success;
        } else if (t.type == BuildingType::Bridge &&
                   (t.bridgeH.item != PacketType::None || t.bridgeV.item != PacketType::None)) {
            status = "Передача";
            statusCol = theme::success;
        } else if (t.activeThisTick) {
            status = "Работает";
            statusCol = theme::success;
        }
    }

    float cardW = std::round(280.0f * (0.4f + 0.6f * fonts.scale));
    float tapeH = static_cast<float>(fonts.mono13.baseSize) + 8.0f;
    float rowStep = std::max(22.0f, static_cast<float>(fonts.ui13.baseSize) + 8.0f);
    float statusH = std::max(24.0f, static_cast<float>(fonts.ui13.baseSize) + 10.0f);
    float cardH = 16.0f + tapeH + 12.0f + rows.size() * rowStep + statusH + 16.0f;
    Rectangle card = {sw - cardW - 16.0f, TOP_BAR_H + 16.0f + objCardH + 12.0f, cardW, cardH};
    drawPanel(card, theme::bg1);

    drawTape(fonts.mono13, headerTitle, card.x + 16.0f, card.y + 16.0f);

    float y = card.y + 16.0f + tapeH + 12.0f;
    for (const auto& row : rows) {
        drawText(fonts.ui13, row.k, card.x + 16.0f, y, theme::textMuted);
        const Font& vf = row.mono ? fonts.mono13 : fonts.ui13;
        float vw = measureText(vf, row.v);
        drawText(vf, row.v, card.x + cardW - 16.0f - vw, y, row.vCol);
        y += rowStep;
    }

    drawText(fonts.ui13, status, card.x + 16.0f, y + 4.0f, statusCol);
}

void Game::drawBottomHotbar() {
    float sw = static_cast<float>(GetScreenWidth());
    float sh = static_cast<float>(GetScreenHeight());

    drawPanel({0.0f, sh - HOTBAR_H, sw, HOTBAR_H}, theme::bg1);

    auto items = getHotbarBuildings();
    if (items.empty()) return;

    const float slotW = std::round(64.0f * (0.45f + 0.55f * fonts.scale));
    constexpr float SLOT_H = 72.0f;
    constexpr float GAP = 8.0f;

    float totalW = items.size() * slotW + (items.size() - 1) * GAP;
    float startX = std::round((sw - totalW) * 0.5f);
    float slotY = sh - HOTBAR_H + 8.0f;

    BuildingType tutHighlight = BuildingType::None;
    if (!isFreeplay) {
        const LevelDef& lvl = currentLevel();
        if (tutorialIdx < lvl.tutorial.size()) {
            const TutorialStep& st = lvl.tutorial[tutorialIdx];
            if (st.cond == StepCond::PlacedAny || st.cond == StepCond::PlacedAt || st.cond == StepCond::Delivered) {
                tutHighlight = st.building;
            }
        }
    }

    Vector2 mouse = GetMousePosition();
    BuildingType hoveredType = BuildingType::None;
    float hoveredCenterX = 0.0f;

    for (size_t i = 0; i < items.size(); ++i) {
        BuildingType bt = items[i];
        const BuildingMeta& bm = buildingMeta(bt);
        bool selected = (selectedBuilding == bt);
        bool affordable = (world.money >= bm.cost);
        bool isTutTarget = (tutHighlight == bt);

        Rectangle r = {startX + i * (slotW + GAP), slotY, slotW, SLOT_H};
        bool hovered = !paused && CheckCollisionPointRec(mouse, r);
        if (hovered) {
            hoveredType = bt;
            hoveredCenterX = r.x + r.width * 0.5f;
        }

        Color bg = selected ? theme::bg3 : (hovered ? theme::bg2 : theme::bg1);
        DrawRectangleRec(r, bg);
        DrawRectangleLinesEx(r, isTutTarget ? 2.0f : 1.0f,
                             isTutTarget ? theme::accent : (hovered ? theme::hairlineHover : theme::hairline));

        if (selected) {
            DrawRectangleRec({r.x, r.y + r.height - 2.0f, r.width, 2.0f}, theme::accent);
        }

        Texture2D tex = sprites.building[static_cast<size_t>(bt)][0];
        Color iconTint = affordable ? WHITE : ColorAlpha(WHITE, 0.45f);
        DrawTexture(tex, static_cast<int>(r.x + (slotW - 32.0f) * 0.5f), static_cast<int>(r.y + 8.0f), iconTint);

        static const char* const hotbarLabels[14] = {
            "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "-", "=", "[", "]"
        };
        if (i < 14) {
            drawText(fonts.mono13, hotbarLabels[i], r.x + 5.0f, r.y + 3.0f, theme::textMuted);
        }

        float nw = measureText(fonts.ui13, bm.shortName);
        Color nameCol = !affordable ? theme::textMuted : (selected ? theme::textPrimary : theme::textSecondary);
        float labelY = r.y + std::min(50.0f, SLOT_H - static_cast<float>(fonts.ui13.baseSize) - 6.0f);
        drawText(fonts.ui13, bm.shortName, r.x + (slotW - nw) * 0.5f, labelY, nameCol);

        if (hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            selectedBuilding = bt;
        }
    }

    if (hoveredType != BuildingType::None) {
        const BuildingMeta& bm = buildingMeta(hoveredType);
        const float tipW = std::round(360.0f * (0.4f + 0.6f * fonts.scale));
        float tx = std::clamp(std::round(hoveredCenterX - tipW * 0.5f), 16.0f, sw - tipW - 16.0f);

        float lineStep = static_cast<float>(fonts.ui13.baseSize) + 4.0f;
        float descH = lineStep * 2.0f;
        {
            float lineCount = 1.0f;
            std::string desc = bm.descRu;
            size_t pos = 0;
            std::string line;
            while (pos < desc.size()) {
                while (pos < desc.size() && desc[pos] == ' ') ++pos;
                if (pos >= desc.size()) break;
                size_t end = pos;
                while (end < desc.size() && desc[end] != ' ') ++end;
                std::string word = desc.substr(pos, end - pos);
                pos = end;
                std::string cand = line.empty() ? word : (line + " " + word);
                if (!line.empty() && measureText(fonts.ui13, cand) > tipW - 32.0f) {
                    lineCount += 1.0f;
                    line = word;
                } else {
                    line = std::move(cand);
                }
            }
            descH = lineCount * lineStep;
        }

        float headH = static_cast<float>(fonts.ui15.baseSize) + 8.0f;
        float recH = static_cast<float>(fonts.mono13.baseSize) + 8.0f;
        float tipH = std::ceil((16.0f + headH + recH + descH + 16.0f) / 4.0f) * 4.0f;
        Rectangle tip = {tx, sh - HOTBAR_H - tipH - 8.0f, tipW, tipH};
        drawPanel(tip, theme::bg1);

        drawText(fonts.ui15, bm.nameRu, tip.x + 16.0f, tip.y + 16.0f, theme::textPrimary);
        char metaBuf[48];
        if (bm.powerKw < 0) {
            std::snprintf(metaBuf, sizeof(metaBuf), "$%d · +%d кВт", bm.cost, -bm.powerKw);
        } else {
            std::snprintf(metaBuf, sizeof(metaBuf), "$%d · %d кВт", bm.cost, bm.powerKw);
        }
        float mw = measureText(fonts.mono13, metaBuf);
        drawText(fonts.mono13, metaBuf, tip.x + tipW - 16.0f - mw, tip.y + 18.0f, theme::textSecondary);

        drawText(fonts.mono13, bm.recipeRu, tip.x + 16.0f, tip.y + 16.0f + headH, theme::textMuted);

        drawTextWrapped(fonts.ui13, bm.descRu, {tip.x + 16.0f, tip.y + 16.0f + headH + recH, tipW - 32.0f, 0.0f},
                        theme::textSecondary, 4.0f);
    }
}

void Game::drawLiveChat() {
    if (!liveChat.active) return;

    float sh = static_cast<float>(GetScreenHeight());
    bool awaitingNext = (!isFreeplay && tutorialIdx < currentLevel().tutorial.size() &&
                         currentLevel().tutorial[tutorialIdx].cond == StepCond::Next);
    bool isFinalStep = (!isFreeplay && tutorialIdx < currentLevel().tutorial.size() &&
                        currentLevel().tutorial[tutorialIdx].cond == StepCond::Final);

    bool clicked = liveChat.draw(fonts, sprites, 16.0f, sh - HOTBAR_H - 16.0f, 420.0f, awaitingNext);
    if (clicked && !paused) {
        if (awaitingNext) {
            const LevelDef& lvl = currentLevel();
            if (!liveChat.isComplete()) {
                liveChat.finishTyping();
            } else {
                ++tutorialIdx;
                if (tutorialIdx < lvl.tutorial.size()) {
                    float autoHide = (lvl.tutorial[tutorialIdx].cond == StepCond::Final) ? 10.0f : -1.0f;
                    liveChat.show(Speaker::Palych, lvl.tutorial[tutorialIdx].text, autoHide);
                } else {
                    liveChat.clear();
                }
            }
        } else if (isFinalStep || liveChat.autoHideTimer > 0.0f) {
            liveChat.clear();
        }
    }
}

void Game::drawToast() {
    if (toastTimer <= 0.0f || toastText.empty()) return;
    float sw = static_cast<float>(GetScreenWidth());
    float alpha = std::clamp(toastTimer * 1.5f, 0.0f, 1.0f);
    float tw = std::ceil(measureText(fonts.ui13, toastText)) + 32.0f;
    Rectangle r = {std::round((sw - tw) * 0.5f), TOP_BAR_H + 12.0f, tw, 32.0f};
    DrawRectangleRec(r, ColorAlpha(theme::bg2, alpha));
    DrawRectangleLinesEx(r, 1.0f, ColorAlpha(theme::hairlineHover, alpha));
    drawText(fonts.ui13, toastText, r.x + 16.0f, r.y + 9.0f, ColorAlpha(theme::textSecondary, alpha));
}

}
