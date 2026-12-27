#include "game.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include "theme.hpp"

namespace df {

void Game::updateMainMenu(float dt) {
    animTimer += dt;
    while (animTimer >= 0.12f) {
        animTimer -= 0.12f;
        animFrame = (animFrame + 1) % SpriteBank::ANIM_FRAMES;
    }

    constexpr float FIXED_DT = 1.0f / 60.0f;
    int steps = 4;
    simAccumulator = std::min(simAccumulator + dt, FIXED_DT * static_cast<float>(steps));
    while (simAccumulator >= FIXED_DT && steps-- > 0) {
        menuWorld.step(FIXED_DT);
        simAccumulator -= FIXED_DT;
    }

    menuSceneTimer += dt;
    if (menuFadeDir == 0) {
        bool nextReq = (menuSceneTimer >= MENU_SCENE_DURATION) ||
                       (!showSettings && IsKeyPressed(KEY_TAB));
        if (nextReq) {
            menuNextSceneIdx = (menuSceneIdx + 1) % MENU_SCENE_COUNT;
            menuFadeDir = 1;
        }
    } else if (menuFadeDir > 0) {
        menuFadeAlpha = std::min(1.0f, menuFadeAlpha + dt / MENU_FADE_DURATION);
        if (menuFadeAlpha >= 1.0f) {
            loadMenuScene(menuNextSceneIdx);
            menuFadeDir = -1;
        }
    } else {
        menuFadeAlpha = std::max(0.0f, menuFadeAlpha - dt / MENU_FADE_DURATION);
        if (menuFadeAlpha <= 0.0f) {
            menuFadeDir = 0;
        }
    }

    float sw = static_cast<float>(GetScreenWidth());
    float sh = static_cast<float>(GetScreenHeight());
    menuCamera.offset = {440.0f + (sw - 440.0f) * 0.5f, sh * 0.5f};
    menuCamera.zoom = 2.0f;
    float driftX = std::sin(menuSceneTimer * 0.25f) * 14.0f;
    float driftY = std::cos(menuSceneTimer * 0.20f) * 8.0f;
    menuCamera.target = {menuBaseTarget.x + driftX, menuBaseTarget.y + driftY};

    if (showSettings) {
        if (IsKeyPressed(KEY_ESCAPE)) {
            showSettings = false;
            draggingVolume = false;
            settings.save();
        }
        return;
    }

    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) {
        openBriefing(progress.nextShiftToPlay() - 1);
    }
}

void Game::drawMainMenu() {
    float sw = static_cast<float>(GetScreenWidth());
    float sh = static_cast<float>(GetScreenHeight());

    BeginMode2D(menuCamera);
    drawWorldTiles(menuWorld, false);
    EndMode2D();

    constexpr float PANEL_W = 440.0f;
    if (menuFadeAlpha > 0.001f) {
        DrawRectangleRec({PANEL_W, 0.0f, sw - PANEL_W, sh}, ColorAlpha(theme::bg0, menuFadeAlpha));
    }

    char sceneBuf[96];
    std::snprintf(sceneBuf, sizeof(sceneBuf), "%02d / %02d · %s",
                  menuSceneIdx + 1, MENU_SCENE_COUNT, menuSceneTitle(menuSceneIdx));
    float capW = measureText(fonts.mono13, sceneBuf);
    Rectangle capHit = {sw - 24.0f - capW - 8.0f, sh - 32.0f, capW + 16.0f, 24.0f};
    bool capHover = !showSettings && CheckCollisionPointRec(GetMousePosition(), capHit);
    Color capCol = ColorAlpha(capHover ? theme::textSecondary : theme::textMuted,
                              std::clamp(1.0f - menuFadeAlpha, 0.0f, 1.0f));
    drawText(fonts.mono13, sceneBuf, sw - 24.0f - capW, sh - 28.0f, capCol);
    if (capHover && menuFadeDir == 0 && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        menuNextSceneIdx = (menuSceneIdx + 1) % MENU_SCENE_COUNT;
        menuFadeDir = 1;
    }

    DrawRectangleRec({0.0f, 0.0f, PANEL_W, sh}, ColorAlpha(theme::bg0, 235.0f / 255.0f));
    DrawLineEx({PANEL_W, 0.0f}, {PANEL_W, sh}, 1.0f, theme::hairline);

    float x = 48.0f;
    float contentH = 40.0f + 12.0f + 20.0f + 40.0f + 5.0f * 36.0f + 4.0f * 12.0f;
    float y = std::round((sh - contentH) * 0.5f);

    drawText(fonts.ui40s, "DATAFLOW", x, y, theme::textPrimary);
    y += 52.0f;
    drawText(fonts.ui15, "Ночные смены в серверной «Кронштейна»", x, y, theme::textSecondary);
    y += 56.0f;

    bool interactive = !showSettings;
    int nextShift = progress.nextShiftToPlay();
    std::string contLabel = "Продолжить · Смена " + std::to_string(nextShift);
    if (drawButton(fonts.ui15, {x, y, 300.0f, 36.0f}, contLabel, ButtonKind::Primary, interactive)) {
        queueAction(UiAction::OpenBriefing, nextShift - 1);
    }
    y += 48.0f;

    if (drawButton(fonts.ui15, {x, y, 300.0f, 36.0f}, "Выбрать смену", ButtonKind::Secondary, interactive)) {
        selectedLevelIdx = std::clamp(nextShift - 1, 0, CampaignProgress::LEVEL_COUNT - 1);
        queueScreen(Screen::LevelSelect);
    }
    y += 48.0f;

    std::string fpLabel = (progress.bestFreeplayContracts > 0)
        ? ("Свободная смена · SLA " + std::to_string(progress.bestFreeplayContracts))
        : "Свободная смена";
    if (drawButton(fonts.ui15, {x, y, 300.0f, 36.0f}, fpLabel, ButtonKind::Secondary, interactive)) {
        queueAction(UiAction::StartFreeplay);
    }
    y += 48.0f;

    if (drawButton(fonts.ui15, {x, y, 300.0f, 36.0f}, "Настройки", ButtonKind::Secondary, interactive)) {
        queueAction(UiAction::OpenSettings);
    }
    y += 48.0f;

    if (drawButton(fonts.ui15, {x, y, 300.0f, 36.0f}, "Выход", ButtonKind::Ghost, interactive)) {
        queueAction(UiAction::Quit);
    }

    // Версия и ненавязчивое уведомление о новой сборке на GitHub Releases
    float verH = static_cast<float>(fonts.mono13.baseSize);
    float verY = sh - 24.0f - verH;
    std::string verText = std::string("v") + appVersion();
    drawText(fonts.mono13, verText, x, verY, theme::textMuted);

    UpdateStatus upd = updater.snapshot();
    if (upd.state == UpdateState::Downloading || upd.state == UpdateState::Installing) {
        bool isInstall = (upd.state == UpdateState::Installing);
        float prog = std::clamp(isInstall ? upd.installProgress : upd.downloadProgress, 0.0f, 1.0f);
        uint64_t doneBytes = isInstall ? upd.installBytes : upd.downloadBytes;
        uint64_t totalBytes = isInstall ? upd.installTotal : upd.downloadTotal;
        double speedBps = isInstall ? upd.installSpeedBps : upd.downloadSpeedBps;
        Color barCol = isInstall ? theme::success : theme::accent;

        float cardW = 380.0f;
        float cardH = 82.0f;
        Rectangle card = {x, verY - cardH - 12.0f, cardW, cardH};
        drawPanel(card, theme::bg1);

        float cx = card.x + 14.0f;
        float cw = card.width - 28.0f;
        std::string title = (isInstall ? "Установка " : "Скачивание ") + upd.latestVersion;
        drawText(fonts.ui13, title, cx, card.y + 10.0f, barCol);

        char pctBuf[16];
        std::snprintf(pctBuf, sizeof(pctBuf), "%d%%", static_cast<int>(std::round(prog * 100.0f)));
        float pw = measureText(fonts.mono13, pctBuf);
        drawText(fonts.mono13, pctBuf, cx + cw - pw, card.y + 11.0f, theme::textPrimary);

        Rectangle bar = {cx, card.y + 35.0f, cw, 7.0f};
        DrawRectangleRec(bar, theme::bg2);
        DrawRectangleLinesEx(bar, 1.0f, theme::hairline);
        if (prog > 0.0f) {
            DrawRectangleRec({bar.x + 1.0f, bar.y + 1.0f, (bar.width - 2.0f) * prog, bar.height - 2.0f}, barCol);
        }

        std::string bytesStr = formatBytes(doneBytes);
        if (totalBytes > 0) bytesStr += " / " + formatBytes(totalBytes);
        drawText(fonts.mono13, bytesStr, cx, card.y + 52.0f, theme::textSecondary);

        std::string speedStr = formatSpeed(speedBps);
        float spw = measureText(fonts.mono13, speedStr);
        drawText(fonts.mono13, speedStr, cx + cw - spw, card.y + 52.0f, theme::textPrimary);
    } else if (upd.state == UpdateState::ReadyToRestart) {
        float cardW = 380.0f;
        float cardH = 104.0f;
        Rectangle card = {x, verY - cardH - 12.0f, cardW, cardH};
        drawPanel(card, theme::bg1);

        float cx = card.x + 14.0f;
        drawText(fonts.ui13, "Обновление " + upd.latestVersion + " установлено", cx, card.y + 11.0f, theme::success);

        std::string subText = "Готово к перезапуску";
        if (!updateRestartDeferred && !showSettings && updateRestartTimer >= 0.0f) {
            int sec = std::max(1, static_cast<int>(std::ceil(updateRestartTimer)));
            subText = "Автоперезапуск через " + std::to_string(sec) + " с...";
        }
        drawText(fonts.mono13, subText, cx, card.y + 34.0f, theme::textSecondary);

        float btnY = card.y + card.height - 12.0f - 30.0f;
        if (drawButton(fonts.ui13, {cx, btnY, 152.0f, 30.0f}, "Перезапустить", ButtonKind::Primary, interactive)) {
            restartIntoUpdate();
        }
        if (!updateRestartDeferred) {
            if (drawButton(fonts.ui13, {cx + 162.0f, btnY, 92.0f, 30.0f}, "Позже", ButtonKind::Ghost, interactive)) {
                updateRestartDeferred = true;
                updateRestartTimer = -1.0f;
            }
        }
    } else if (upd.state == UpdateState::Error && !upd.errorText.empty()) {
        float cardW = 380.0f;
        float cardH = 78.0f;
        Rectangle card = {x, verY - cardH - 12.0f, cardW, cardH};
        drawPanel(card, theme::bg1);

        float cx = card.x + 14.0f;
        float cw = card.width - 28.0f;
        drawText(fonts.ui13, "Ошибка автообновления", cx, card.y + 10.0f, theme::danger);
        drawText(fonts.ui13, upd.errorText, cx, card.y + 34.0f, theme::textSecondary);
        if (drawButton(fonts.ui13, {cx + cw - 108.0f, card.y + 24.0f, 108.0f, 30.0f}, "Повторить", ButtonKind::Secondary, interactive)) {
            updateRestartDeferred = false;
            updater.startCheck(appVersion(), true);
        }
    } else if (upd.state == UpdateState::UpdateAvailable && !upd.latestVersion.empty()) {
        std::string updText = "Доступна " + upd.latestVersion + " · Скачать →";
        float uw = measureText(fonts.ui13, updText);
        float uh = static_cast<float>(fonts.ui13.baseSize);
        float uy = verY - uh - 10.0f;
        Rectangle updHit = {x - 4.0f, uy - 4.0f, uw + 8.0f, uh + 8.0f};
        bool updHover = interactive && CheckCollisionPointRec(GetMousePosition(), updHit);
        drawText(fonts.ui13, updText, x, uy, updHover ? theme::textPrimary : theme::accent);
        if (updHover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            OpenURL(upd.releaseUrl.c_str());
        }
    }

    if (showSettings) {
        drawSettingsModal();
    }
}

void Game::updateLevelSelect(float dt) {
    (void)dt;
    if (IsKeyPressed(KEY_ESCAPE)) {
        screen = Screen::MainMenu;
        return;
    }
    if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) {
        selectedLevelIdx = std::min(selectedLevelIdx + 1, static_cast<int>(allLevels().size()) - 1);
    }
    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) {
        selectedLevelIdx = std::max(selectedLevelIdx - 1, 0);
    }
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) {
        if (selectedLevelIdx + 1 <= progress.unlocked) {
            openBriefing(selectedLevelIdx);
        }
    }
}

void Game::drawLevelSelect() {
    float sw = static_cast<float>(GetScreenWidth());
    float sh = static_cast<float>(GetScreenHeight());

    float pad = 48.0f;
    drawText(fonts.ui26s, "Смены", pad, pad, theme::textPrimary);

    const auto& levels = allLevels();
    float listX = pad;
    float listY = pad + 48.0f;
    constexpr float LIST_W = 480.0f;
    constexpr float ROW_H = 56.0f;
    constexpr float ROW_GAP = 4.0f;

    Vector2 mouse = GetMousePosition();

    for (size_t i = 0; i < levels.size(); ++i) {
        const LevelDef& lvl = levels[i];
        bool unlocked = (lvl.number <= progress.unlocked);
        bool done = progress.completed[i];
        bool selected = (static_cast<int>(i) == selectedLevelIdx);

        Rectangle row = {listX, listY + i * (ROW_H + ROW_GAP), LIST_W, ROW_H};
        bool hovered = CheckCollisionPointRec(mouse, row);

        Color bg = selected ? theme::bg3 : (hovered ? theme::bg2 : theme::bg1);
        DrawRectangleRec(row, bg);
        DrawRectangleLinesEx(row, 1.0f, theme::hairline);

        if (selected) {
            DrawRectangleRec({row.x, row.y, 2.0f, row.height}, theme::accent);
        }

        char numBuf[8];
        std::snprintf(numBuf, sizeof(numBuf), "%02d", lvl.number);
        drawText(fonts.mono15, numBuf, row.x + 16.0f, row.y + 20.0f,
                 selected ? theme::accent : theme::textMuted);

        drawText(fonts.ui15, lvl.title, row.x + 56.0f, row.y + 20.0f,
                 unlocked ? theme::textPrimary : theme::textMuted);

        std::string status;
        Color statusCol = theme::textMuted;
        if (done) {
            status = "пройдена · " + formatTime(progress.bestTime[i]);
            statusCol = theme::success;
        } else if (unlocked) {
            status = "доступна";
            statusCol = theme::textSecondary;
        } else {
            status = "закрыта";
            statusCol = theme::textMuted;
        }
        float stW = measureText(fonts.ui13, status);
        drawText(fonts.ui13, status, row.x + LIST_W - 16.0f - stW, row.y + 21.0f, statusCol);

        if (hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            selectedLevelIdx = static_cast<int>(i);
        }
    }

    const LevelDef& sel = levels[static_cast<size_t>(selectedLevelIdx)];
    bool selUnlocked = (sel.number <= progress.unlocked);

    float cardX = listX + LIST_W + 32.0f;
    float cardW = std::min(560.0f, sw - cardX - pad);
    float cardH = 8 * ROW_H + 7 * ROW_GAP;
    Rectangle card = {cardX, listY, cardW, cardH};
    drawPanel(card, theme::bg1);

    float cx = card.x + 24.0f;
    float cy = card.y + 24.0f;
    float innerW = cardW - 48.0f;

    std::string tapeLbl = "Смена " + std::to_string(sel.number) + " · " + sel.title;
    drawTape(fonts.mono15, tapeLbl, cx, cy);
    float clkW = measureText(fonts.mono13, sel.clock);
    drawText(fonts.mono13, sel.clock, card.x + cardW - 24.0f - clkW, cy + 4.0f, theme::textMuted);

    cy += 44.0f;
    float sumH = drawTextWrapped(fonts.ui15, sel.summary, {cx, cy, innerW, 0.0f}, theme::textSecondary, 6.0f);
    cy += sumH + 28.0f;

    drawText(fonts.ui13, "Цели смены", cx, cy, theme::textMuted);
    cy += 24.0f;

    for (const auto& obj : sel.objectives) {
        char obuf[64];
        std::snprintf(obuf, sizeof(obuf), "%d", obj.target);
        drawText(fonts.ui15, obj.label, cx, cy, theme::textPrimary);
        float ow = measureText(fonts.mono15, obuf);
        drawText(fonts.mono15, obuf, cx + innerW - ow, cy, theme::accent);
        cy += 28.0f;
    }

    if (sel.maxPenalties >= 0) {
        char pbuf[32];
        std::snprintf(pbuf, sizeof(pbuf), "не более %d", sel.maxPenalties);
        drawText(fonts.ui15, "Штрафы DDoS", cx, cy, theme::textSecondary);
        float pw = measureText(fonts.mono13, pbuf);
        drawText(fonts.mono13, pbuf, cx + innerW - pw, cy + 2.0f, theme::textMuted);
        cy += 28.0f;
    }

    char budBuf[32];
    std::snprintf(budBuf, sizeof(budBuf), "$ %d", sel.startMoney);
    drawText(fonts.ui15, "Стартовый бюджет", cx, cy, theme::textSecondary);
    float bw = measureText(fonts.mono15, budBuf);
    drawText(fonts.mono15, budBuf, cx + innerW - bw, cy, theme::textPrimary);

    Rectangle startBtn = {cx, card.y + card.height - 24.0f - 36.0f, 200.0f, 36.0f};
    if (drawButton(fonts.ui15, startBtn, "Начать смену", ButtonKind::Primary, selUnlocked)) {
        queueAction(UiAction::OpenBriefing, selectedLevelIdx);
    }

    float backW = std::ceil(measureText(fonts.ui15, "Назад")) + 16.0f;
    Rectangle backBtn = {pad - 8.0f, sh - pad - 36.0f, backW, 36.0f};
    if (drawButton(fonts.ui15, backBtn, "Назад", ButtonKind::Ghost)) {
        queueScreen(Screen::MainMenu);
    }
    drawKeycap(fonts.mono13, "Esc", backBtn.x + backBtn.width + 8.0f, backBtn.y + 8.0f);
}

void Game::updateBriefing(float dt) {
    transcript.update(dt);

    if (IsKeyPressed(KEY_ESCAPE)) {
        screen = Screen::LevelSelect;
        return;
    }

    bool pressedAdvance = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || IsKeyPressed(KEY_SPACE);
    if (pressedAdvance) {
        if (!transcript.isAllComplete()) {
            transcript.advance();
        } else {
            startShift(currentLevelIdx);
        }
    }
}

void Game::drawBriefing() {
    float sw = static_cast<float>(GetScreenWidth());
    float sh = static_cast<float>(GetScreenHeight());
    const LevelDef& lvl = currentLevel();

    constexpr float COL_W = 640.0f;
    float colX = std::round((sw - COL_W) * 0.5f);
    float y = 72.0f;

    std::string tapeLbl = "Смена " + std::to_string(lvl.number) + " · " + lvl.title;
    drawTape(fonts.mono15, tapeLbl, colX, y);
    float clkW = measureText(fonts.mono13, lvl.clock);
    drawText(fonts.mono13, lvl.clock, colX + COL_W - clkW, y + 4.0f, theme::textMuted);

    y += 48.0f;
    DrawLineEx({colX, y}, {colX + COL_W, y}, 1.0f, theme::hairline);
    y += 28.0f;

    float chatH = transcript.draw(fonts, sprites, colX, y, COL_W);
    float footerY = std::min(sh - 96.0f, y + chatH + 40.0f);

    if (!transcript.isAllComplete()) {
        float kw = drawKeycap(fonts.mono13, "Enter", colX, footerY + 8.0f);
        drawText(fonts.ui13, "Далее", colX + kw + 8.0f, footerY + 10.0f, theme::textSecondary);
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            transcript.advance();
        }
    } else {
        Rectangle startBtn = {colX, footerY, 184.0f, 36.0f};
        if (drawButton(fonts.ui15, startBtn, "Начать смену", ButtonKind::Primary)) {
            queueAction(UiAction::StartShift, currentLevelIdx);
        }
        drawKeycap(fonts.mono13, "Enter", startBtn.x + startBtn.width + 12.0f, startBtn.y + 9.0f);
    }
}

void Game::updateDebrief(float dt) {
    transcript.update(dt);

    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || IsKeyPressed(KEY_SPACE)) {
        if (isFreeplay) {
            startFreeplay();
            return;
        }
        if (debriefSuccess && !transcript.isAllComplete()) {
            transcript.advance();
            return;
        }
        if (debriefSuccess) {
            if (currentLevel().number >= CampaignProgress::LEVEL_COUNT) {
                screen = Screen::Ending;
            } else {
                openBriefing(currentLevelIdx + 1);
            }
        } else {
            startShift(currentLevelIdx);
        }
    }
    if (IsKeyPressed(KEY_ESCAPE)) {
        screen = Screen::MainMenu;
    }
}

void Game::drawDebrief() {
    float sw = static_cast<float>(GetScreenWidth());

    constexpr float COL_W = 640.0f;
    float colX = std::round((sw - COL_W) * 0.5f);
    float y = 56.0f;

    if (isFreeplay) {
        std::string tapeLbl = "Свободная смена · SLA " + std::to_string(freeplay.contractsDone);
        drawTape(fonts.mono13, tapeLbl, colX, y);
        y += 36.0f;

        drawText(fonts.ui26s, "Дежурство завершено", colX, y, theme::danger);
        y += 40.0f;

        drawText(fonts.ui15, "Три нарушения SLA — клиентский договор приостановлен.",
                 colX, y, theme::textSecondary);
        y += 32.0f;

        struct StatRow { const char* label; std::string val; Color col; };
        std::vector<StatRow> stats = {
            {"Закрыто контрактов", std::to_string(freeplay.contractsDone), theme::accent},
            {"Рекорд SLA", std::to_string(progress.bestFreeplayContracts), theme::success},
            {"Время смены", formatTime(world.simTime), theme::textPrimary},
            {"Доставлено пакетов", std::to_string(world.totalDelivered), theme::textPrimary},
            {"Отражено DDoS", std::to_string(world.ddosBlocked), theme::textPrimary}
        };

        float statRowStep = std::max(28.0f, static_cast<float>(fonts.ui15.baseSize) + 12.0f);
        float statsH = 32.0f + stats.size() * statRowStep;
        Rectangle statsCard = {colX, y, COL_W, statsH};
        drawPanel(statsCard, theme::bg1);

        float sy = statsCard.y + 16.0f;
        for (const auto& st : stats) {
            drawText(fonts.ui15, st.label, statsCard.x + 16.0f, sy, theme::textSecondary);
            float vw = measureText(fonts.mono15, st.val);
            drawText(fonts.mono15, st.val, statsCard.x + COL_W - 16.0f - vw, sy, st.col);
            sy += statRowStep;
        }
        y += statsH + 28.0f;

        float bx = colX;
        if (drawButton(fonts.ui15, {bx, y, 180.0f, 36.0f}, "Новая смена", ButtonKind::Primary)) {
            queueAction(UiAction::StartFreeplay);
        }
        bx += 192.0f;
        if (drawButton(fonts.ui15, {bx, y, 108.0f, 36.0f}, "В меню", ButtonKind::Ghost)) {
            queueScreen(Screen::MainMenu);
        }
        return;
    }

    const LevelDef& lvl = currentLevel();

    std::string tapeLbl = "Смена " + std::to_string(lvl.number) + " · " + lvl.title;
    drawTape(fonts.mono13, tapeLbl, colX, y);
    y += 36.0f;

    drawText(fonts.ui26s, debriefSuccess ? "Смена закрыта" : "Смена сорвана",
             colX, y, debriefSuccess ? theme::textPrimary : theme::danger);
    y += 40.0f;

    if (!debriefSuccess) {
        char failBuf[128];
        std::snprintf(failBuf, sizeof(failBuf), "До Прода дошло %d DDoS при лимите %d.",
                      world.ddosPenalties, lvl.maxPenalties);
        drawText(fonts.ui15, failBuf, colX, y, theme::textSecondary);
        y += 32.0f;
    }

    struct StatRow { const char* label; std::string val; Color col; };
    float shownTime = (debriefSuccess && winTime > 0.0f) ? winTime : world.simTime;
    std::vector<StatRow> stats = {
        {"Время смены", formatTime(shownTime), theme::textPrimary},
        {"Доставлено пакетов", std::to_string(world.totalDelivered), theme::textPrimary},
        {"Отражено DDoS", std::to_string(world.ddosBlocked), theme::textPrimary},
        {"Штрафы DDoS", std::to_string(world.ddosPenalties),
         world.ddosPenalties > 0 ? theme::danger : theme::textPrimary},
        {"Потрачено", "$ " + std::to_string(world.spent), theme::textPrimary}
    };

    float statRowStep = std::max(28.0f, static_cast<float>(fonts.ui15.baseSize) + 12.0f);
    float statsH = 32.0f + stats.size() * statRowStep;
    Rectangle statsCard = {colX, y, COL_W, statsH};
    drawPanel(statsCard, theme::bg1);

    float sy = statsCard.y + 16.0f;
    for (const auto& st : stats) {
        drawText(fonts.ui15, st.label, statsCard.x + 16.0f, sy, theme::textSecondary);
        float vw = measureText(fonts.mono15, st.val);
        drawText(fonts.mono15, st.val, statsCard.x + COL_W - 16.0f - vw, sy, st.col);
        sy += statRowStep;
    }
    y += statsH + 28.0f;

    if (debriefSuccess && !transcript.lines.empty()) {
        float chatH = transcript.draw(fonts, sprites, colX, y, COL_W);
        y += chatH + 32.0f;
    }

    bool btnClicked = false;
    float bx = colX;
    if (debriefSuccess) {
        bool isLast = (lvl.number >= CampaignProgress::LEVEL_COUNT);
        const char* nextLbl = isLast ? "Дальше" : "Следующая смена";
        float nw = isLast ? 140.0f : 200.0f;
        if (drawButton(fonts.ui15, {bx, y, nw, 36.0f}, nextLbl, ButtonKind::Primary)) {
            btnClicked = true;
            if (isLast) queueScreen(Screen::Ending);
            else queueAction(UiAction::OpenBriefing, currentLevelIdx + 1);
        }
        bx += nw + 12.0f;

        if (drawButton(fonts.ui15, {bx, y, 148.0f, 36.0f}, "Переиграть", ButtonKind::Secondary)) {
            btnClicked = true;
            queueAction(UiAction::StartShift, currentLevelIdx);
        }
        bx += 160.0f;
    } else {
        if (drawButton(fonts.ui15, {bx, y, 220.0f, 36.0f}, "Попробовать ещё раз", ButtonKind::Primary)) {
            btnClicked = true;
            queueAction(UiAction::StartShift, currentLevelIdx);
        }
        bx += 232.0f;
    }

    if (drawButton(fonts.ui15, {bx, y, 108.0f, 36.0f}, "В меню", ButtonKind::Ghost)) {
        btnClicked = true;
        queueScreen(Screen::MainMenu);
    }

    if (!btnClicked && debriefSuccess && !transcript.isAllComplete() &&
        IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        transcript.advance();
    }
}

void Game::drawPauseModal() {
    float sw = static_cast<float>(GetScreenWidth());
    float sh = static_cast<float>(GetScreenHeight());

    DrawRectangle(0, 0, static_cast<int>(sw), static_cast<int>(sh), ColorAlpha(theme::bg0, 0.72f));

    constexpr float MW = 320.0f;
    constexpr float MH = 284.0f;
    Rectangle m = {std::round((sw - MW) * 0.5f), std::round((sh - MH) * 0.5f), MW, MH};
    drawPanel(m, theme::bg1);

    float x = m.x + 24.0f;
    float w = MW - 48.0f;
    float y = m.y + 24.0f;

    drawText(fonts.ui26s, "Пауза", x, y, theme::textPrimary);
    y += 48.0f;

    if (drawButton(fonts.ui15, {x, y, w, 36.0f}, "Продолжить", ButtonKind::Primary)) {
        queueAction(UiAction::SetPaused, 0);
    }
    y += 48.0f;

    if (drawButton(fonts.ui15, {x, y, w, 36.0f}, "Начать заново", ButtonKind::Secondary)) {
        if (isFreeplay) queueAction(UiAction::StartFreeplay);
        else queueAction(UiAction::StartShift, currentLevelIdx);
    }
    y += 48.0f;

    if (drawButton(fonts.ui15, {x, y, w, 36.0f}, "Настройки", ButtonKind::Secondary)) {
        queueAction(UiAction::OpenSettings);
    }
    y += 48.0f;

    if (drawButton(fonts.ui15, {x, y, w, 36.0f}, "Выйти в меню", ButtonKind::Ghost)) {
        queueScreen(Screen::MainMenu);
    }
}

void Game::drawSettingsModal() {
    float sw = static_cast<float>(GetScreenWidth());
    float sh = static_cast<float>(GetScreenHeight());

    DrawRectangle(0, 0, static_cast<int>(sw), static_cast<int>(sh), ColorAlpha(theme::bg0, 0.72f));

    constexpr float MW = 480.0f;
    constexpr float MH = 656.0f;
    Rectangle m = {std::round((sw - MW) * 0.5f), std::round((sh - MH) * 0.5f), MW, MH};
    drawPanel(m, theme::bg1);

    float x = m.x + 24.0f;
    float w = MW - 48.0f;
    float y = m.y + 24.0f;
    Vector2 mouse = GetMousePosition();

    drawText(fonts.ui26s, "Настройки", x, y, theme::textPrimary);
    y += 48.0f;

    drawText(fonts.ui13, "Громкость звука", x, y, theme::textMuted);
    char volBuf[24];
    if (settings.muted) {
        std::snprintf(volBuf, sizeof(volBuf), "выкл");
    } else {
        std::snprintf(volBuf, sizeof(volBuf), "%d%%", static_cast<int>(std::round(settings.volume * 100.0f)));
    }
    float vw = measureText(fonts.mono13, volBuf);
    drawText(fonts.mono13, volBuf, x + w - vw, y, settings.muted ? theme::textMuted : theme::textPrimary);
    y += 24.0f;

    Rectangle sliderHit = {x, y, w, 24.0f};
    Rectangle track = {x, y + 10.0f, w, 4.0f};
    if (CheckCollisionPointRec(mouse, sliderHit) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        draggingVolume = true;
    }
    if (draggingVolume) {
        if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            float ratio = std::clamp((mouse.x - track.x) / track.width, 0.0f, 1.0f);
            // Шаг 5% для аккуратных круглых значений
            ratio = std::round(ratio * 20.0f) / 20.0f;
            if (std::abs(ratio - settings.volume) > 0.001f || settings.muted) {
                settings.volume = ratio;
                settings.muted = (ratio <= 0.001f);
                applyAudioSettings(settings, sounds);
            }
        } else {
            draggingVolume = false;
            settings.save();
            sounds.playPlace();
        }
    }

    float shownRatio = settings.muted ? 0.0f : settings.volume;
    DrawRectangleRec(track, theme::bg3);
    if (shownRatio > 0.0f) {
        DrawRectangleRec({track.x, track.y, track.width * shownRatio, track.height}, theme::accent);
    }
    float handleX = std::round(track.x + track.width * shownRatio - 5.0f);
    Rectangle handle = {std::clamp(handleX, track.x, track.x + track.width - 10.0f), y + 4.0f, 10.0f, 16.0f};
    DrawRectangleRec(handle, settings.muted ? theme::textMuted : theme::textPrimary);
    y += 34.0f;

    drawText(fonts.ui13, "Звук", x, y + (32.0f - static_cast<float>(fonts.ui13.baseSize)) * 0.5f, theme::textSecondary);
    constexpr float TOG_W = 68.0f;
    Rectangle togGroup = {x + w - TOG_W * 2.0f, y, TOG_W * 2.0f, 32.0f};
    DrawRectangleRec(togGroup, theme::bg2);
    DrawRectangleLinesEx(togGroup, 1.0f, theme::hairline);
    const char* togLabels[2] = {"Вкл", "Выкл"};
    for (int i = 0; i < 2; ++i) {
        Rectangle sr = {togGroup.x + i * TOG_W, togGroup.y, TOG_W, 32.0f};
        bool active = (i == 0) ? !settings.muted : settings.muted;
        bool hov = CheckCollisionPointRec(mouse, sr);
        if (active) DrawRectangleRec(sr, theme::bg3);
        else if (hov) DrawRectangleRec(sr, ColorAlpha(theme::bg3, 0.55f));
        float lw = measureText(fonts.ui13, togLabels[i]);
        drawText(fonts.ui13, togLabels[i], sr.x + (TOG_W - lw) * 0.5f,
                 sr.y + (32.0f - static_cast<float>(fonts.ui13.baseSize)) * 0.5f,
                 active ? theme::accent : (hov ? theme::textPrimary : theme::textSecondary));
        if (hov && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            settings.muted = (i == 1);
            if (!settings.muted && settings.volume <= 0.01f) settings.volume = 0.5f;
            applyAudioSettings(settings, sounds);
            settings.save();
            if (!settings.muted) sounds.playPlace();
        }
    }
    y += 52.0f;

    drawText(fonts.ui13, "Режим экрана", x, y, theme::textMuted);
    y += 24.0f;

    const char* modeLabels[3] = {"Оконный", "Без рамок", "Полный экран"};
    float segW = std::floor(w / 3.0f);
    Rectangle modeGroup = {x, y, segW * 3.0f, 36.0f};
    DrawRectangleRec(modeGroup, theme::bg2);
    DrawRectangleLinesEx(modeGroup, 1.0f, theme::hairline);

    for (int i = 0; i < 3; ++i) {
        DisplayMode dm = static_cast<DisplayMode>(i);
        Rectangle sr = {modeGroup.x + i * segW, modeGroup.y, segW, 36.0f};
        bool active = (settings.displayMode == dm);
        bool hov = CheckCollisionPointRec(mouse, sr);
        if (active) {
            DrawRectangleRec(sr, theme::bg3);
            DrawRectangleRec({sr.x, sr.y + sr.height - 2.0f, sr.width, 2.0f}, theme::accent);
        } else if (hov) {
            DrawRectangleRec(sr, ColorAlpha(theme::bg3, 0.55f));
        }
        float lw = measureText(fonts.ui13, modeLabels[i]);
        drawText(fonts.ui13, modeLabels[i], sr.x + (segW - lw) * 0.5f,
                 sr.y + (36.0f - static_cast<float>(fonts.ui13.baseSize)) * 0.5f,
                 active ? theme::textPrimary : (hov ? theme::textPrimary : theme::textSecondary));
        if (hov && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && settings.displayMode != dm) {
            settings.displayMode = dm;
            applyDisplayMode(dm);
            settings.save();
            camera.offset = {GetScreenWidth() * 0.5f, TOP_BAR_H + (GetScreenHeight() - TOP_BAR_H - HOTBAR_H) * 0.5f};
            sounds.playPlace();
        }
    }
    y += 56.0f;

    drawText(fonts.ui13, "Размер текста", x, y, theme::textMuted);
    y += 24.0f;

    const char* scaleLabels[3] = {"100%", "115%", "130%"};
    Rectangle scaleGroup = {x, y, segW * 3.0f, 36.0f};
    DrawRectangleRec(scaleGroup, theme::bg2);
    DrawRectangleLinesEx(scaleGroup, 1.0f, theme::hairline);

    for (int i = 0; i < 3; ++i) {
        TextScale ts = static_cast<TextScale>(i);
        Rectangle sr = {scaleGroup.x + i * segW, scaleGroup.y, segW, 36.0f};
        bool active = (settings.textScale == ts);
        bool hov = CheckCollisionPointRec(mouse, sr);
        if (active) {
            DrawRectangleRec(sr, theme::bg3);
            DrawRectangleRec({sr.x, sr.y + sr.height - 2.0f, sr.width, 2.0f}, theme::accent);
        } else if (hov) {
            DrawRectangleRec(sr, ColorAlpha(theme::bg3, 0.55f));
        }
        float lw = measureText(fonts.mono13, scaleLabels[i]);
        drawText(fonts.mono13, scaleLabels[i], sr.x + (segW - lw) * 0.5f,
                 sr.y + (36.0f - static_cast<float>(fonts.mono13.baseSize)) * 0.5f,
                 active ? theme::textPrimary : (hov ? theme::textPrimary : theme::textSecondary));
        if (hov && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && settings.textScale != ts) {
            queueAction(UiAction::SetTextScale, i);
            sounds.playPlace();
        }
    }
    y += 48.0f;

    // Живой пример шрифтов: бирка смены, счётчик цели, реплика Палыча и строка HUD
    Rectangle preview = {x, y, w, 132.0f};
    drawPanel(preview, theme::bg2);
    float px = preview.x + 14.0f;
    float py = preview.y + 12.0f;
    float pw = preview.width - 28.0f;

    drawTape(fonts.mono13, "Смена 5 · Жара", px, py);
    const char* sampleCnt = "25 / 25";
    float scw = measureText(fonts.mono13, sampleCnt);
    drawText(fonts.mono13, sampleCnt, px + pw - scw, py + 4.0f, theme::success);

    float tapeH = static_cast<float>(fonts.mono13.baseSize) + 8.0f;
    float msgY = py + tapeH + 10.0f;
    drawTextWrapped(fonts.ui15, "Палыч: СУБД греется выше 75 °C, поставь кулер рядом.",
                    {px, msgY, pw, 0.0f}, theme::textPrimary, 4.0f);

    float botY = preview.y + preview.height - static_cast<float>(fonts.ui13.baseSize) - 10.0f;
    drawText(fonts.ui13, "Питание 42 / 65 кВт", px, botY, theme::textSecondary);
    const char* sampleMoney = "$ 700";
    float smw = measureText(fonts.mono13, sampleMoney);
    drawText(fonts.mono13, sampleMoney, px + pw - smw, botY, theme::textMuted);
    y += 148.0f;

    UpdateStatus upd = updater.snapshot();
    Rectangle updBox = {x, y, w, 92.0f};
    drawPanel(updBox, theme::bg2);
    float ux = updBox.x + 14.0f;
    float uw = updBox.width - 28.0f;
    float uy = updBox.y + 12.0f;

    std::string updLabel = std::string("Версия v") + appVersion();
    Color updCol = theme::textSecondary;
    if (upd.state == UpdateState::Checking) {
        updLabel = "Проверка обновлений...";
        updCol = theme::textMuted;
    } else if (upd.state == UpdateState::Downloading) {
        updLabel = "Скачивание " + upd.latestVersion;
        updCol = theme::accent;
    } else if (upd.state == UpdateState::Installing) {
        updLabel = "Установка " + upd.latestVersion;
        updCol = theme::success;
    } else if (upd.state == UpdateState::ReadyToRestart) {
        updLabel = "Установлена " + upd.latestVersion;
        updCol = theme::success;
    } else if (upd.state == UpdateState::UpdateAvailable && !upd.latestVersion.empty()) {
        updLabel = "Доступна " + upd.latestVersion;
        updCol = theme::accent;
    } else if (upd.state == UpdateState::UpToDate && upd.manual) {
        updLabel = std::string("Актуальная · v") + appVersion();
        updCol = theme::success;
    } else if (upd.state == UpdateState::Error && (upd.manual || !upd.errorText.empty())) {
        updLabel = upd.errorText.empty() ? "Нет связи с GitHub" : upd.errorText;
        updCol = theme::danger;
    }

    drawText(fonts.ui13, updLabel, ux, uy + (30.0f - static_cast<float>(fonts.ui13.baseSize)) * 0.5f, updCol);
    Rectangle updBtn = {ux + uw - 136.0f, uy, 136.0f, 30.0f};
    if (upd.state == UpdateState::ReadyToRestart) {
        if (drawButton(fonts.ui13, updBtn, "Перезапустить", ButtonKind::Primary)) {
            restartIntoUpdate();
        }
    } else if (upd.state == UpdateState::UpdateAvailable) {
        if (drawButton(fonts.ui13, updBtn, "Скачать", ButtonKind::Secondary)) {
            OpenURL(upd.releaseUrl.c_str());
        }
    } else if (upd.state == UpdateState::Error && (upd.manual || !upd.errorText.empty())) {
        if (drawButton(fonts.ui13, updBtn, "Повторить", ButtonKind::Secondary)) {
            updateRestartDeferred = false;
            updater.startCheck(appVersion(), true);
        }
    } else {
        bool canCheck = !updater.isBusy();
        if (drawButton(fonts.ui13, updBtn, "Проверить", ButtonKind::Secondary, canCheck)) {
            updateRestartDeferred = false;
            updater.startCheck(appVersion(), true);
        }
    }

    float progY = updBox.y + 50.0f;
    if (upd.state == UpdateState::Downloading || upd.state == UpdateState::Installing) {
        bool isInstall = (upd.state == UpdateState::Installing);
        float prog = std::clamp(isInstall ? upd.installProgress : upd.downloadProgress, 0.0f, 1.0f);
        uint64_t doneBytes = isInstall ? upd.installBytes : upd.downloadBytes;
        uint64_t totalBytes = isInstall ? upd.installTotal : upd.downloadTotal;
        double speedBps = isInstall ? upd.installSpeedBps : upd.downloadSpeedBps;
        Color barCol = isInstall ? theme::success : theme::accent;

        Rectangle bar = {ux, progY, uw, 7.0f};
        DrawRectangleRec(bar, theme::bg3);
        if (prog > 0.0f) {
            DrawRectangleRec({bar.x, bar.y, bar.width * prog, bar.height}, barCol);
        }

        char pctBuf[16];
        std::snprintf(pctBuf, sizeof(pctBuf), "%d%%", static_cast<int>(std::round(prog * 100.0f)));
        std::string leftStats = formatBytes(doneBytes);
        if (totalBytes > 0) leftStats += " / " + formatBytes(totalBytes);
        leftStats += " (" + std::string(pctBuf) + ")";
        drawText(fonts.mono13, leftStats, ux, progY + 13.0f, theme::textSecondary);

        std::string rightStats = "Скорость: " + formatSpeed(speedBps);
        float rsw = measureText(fonts.mono13, rightStats);
        drawText(fonts.mono13, rightStats, ux + uw - rsw, progY + 13.0f, theme::textPrimary);
    } else if (upd.state == UpdateState::ReadyToRestart) {
        std::string summary = "Скачка " + formatSpeed(upd.downloadSpeedBps) +
                              "  ·  Установка " + formatSpeed(upd.installSpeedBps);
        drawText(fonts.mono13, summary, ux, progY + 10.0f, theme::textSecondary);
    } else {
        std::string hint = "Автоскачивание и установка с GitHub Releases · v" + std::string(appVersion());
        drawText(fonts.ui13, hint, ux, progY + 10.0f, theme::textMuted);
    }

    float footY = m.y + m.height - 24.0f - 36.0f;
    Rectangle doneBtn = {x, footY, 136.0f, 36.0f};
    if (drawButton(fonts.ui15, doneBtn, "Готово", ButtonKind::Primary)) {
        queueAction(UiAction::CloseSettings);
    }
    drawKeycap(fonts.mono13, "Esc", doneBtn.x + doneBtn.width + 12.0f,
               doneBtn.y + (36.0f - (static_cast<float>(fonts.mono13.baseSize) + 7.0f)) * 0.5f);
}

void Game::drawContractModal() {
    float sw = static_cast<float>(GetScreenWidth());
    float sh = static_cast<float>(GetScreenHeight());

    DrawRectangle(0, 0, static_cast<int>(sw), static_cast<int>(sh), ColorAlpha(theme::bg0, 0.72f));

    float mw = std::min(920.0f, sw - 64.0f);
    float mh = 468.0f;
    Rectangle m = {std::round((sw - mw) * 0.5f), std::round((sh - mh) * 0.5f), mw, mh};
    drawPanel(m, theme::bg1);

    float x = m.x + 24.0f;
    float y = m.y + 24.0f;
    float innerW = mw - 48.0f;

    char headBuf[64];
    std::snprintf(headBuf, sizeof(headBuf), "Контракт SLA #%d", freeplay.contractsDone + 1);
    drawText(fonts.ui26s, headBuf, x, y, theme::textPrimary);

    char strikeBuf[48];
    std::snprintf(strikeBuf, sizeof(strikeBuf), "Нарушения: %d / %d",
                  freeplay.slaStrikes, FreeplayState::MAX_STRIKES);
    float swb = measureText(fonts.mono13, strikeBuf);
    drawText(fonts.mono13, strikeBuf, x + innerW - swb, y + 8.0f,
             freeplay.slaStrikes > 0 ? theme::danger : theme::textMuted);

    y += 42.0f;
    drawText(fonts.ui13, "Выбери один из трёх входящих контрактов — награда и апгрейд выдаются сразу после закрытия.",
             x, y, theme::textSecondary);
    y += 28.0f;

    constexpr float GAP = 16.0f;
    float cardW = std::floor((innerW - GAP * 2.0f) / 3.0f);
    float cardH = 316.0f;
    Vector2 mouse = GetMousePosition();

    for (int i = 0; i < 3; ++i) {
        const SlaContract& c = freeplay.choices[static_cast<size_t>(i)];
        Rectangle cr = {x + i * (cardW + GAP), y, cardW, cardH};
        bool hov = CheckCollisionPointRec(mouse, cr);
        DrawRectangleRec(cr, theme::bg2);
        DrawRectangleLinesEx(cr, 1.0f, hov ? theme::hairlineHover : theme::hairline);
        if (hov) {
            DrawRectangleRec({cr.x, cr.y, cr.width, 2.0f}, theme::accent);
        }

        float cx = cr.x + 16.0f;
        float cy = cr.y + 16.0f;
        float cw = cr.width - 32.0f;

        drawTape(fonts.mono13, c.clientName, cx, cy);
        cy += static_cast<float>(fonts.mono13.baseSize) + 20.0f;

        auto drawReq = [&](const char* lbl, int tgt) {
            drawText(fonts.ui13, lbl, cx, cy, theme::textSecondary);
            char tb[24];
            std::snprintf(tb, sizeof(tb), "%d", tgt);
            float tw = measureText(fonts.mono15, tb);
            drawText(fonts.mono15, tb, cx + cw - tw, cy - 1.0f, theme::textPrimary);
            cy += std::max(24.0f, static_cast<float>(fonts.ui15.baseSize) + 8.0f);
        };
        drawReq(c.label1, c.target1);
        if (c.target2 > 0) {
            drawReq(c.label2, c.target2);
        }

        drawText(fonts.ui13, "Срок", cx, cy, theme::textMuted);
        std::string lim = formatTime(c.timeLimit);
        float lw = measureText(fonts.mono13, lim);
        drawText(fonts.mono13, lim, cx + cw - lw, cy, theme::textPrimary);
        cy += std::max(24.0f, static_cast<float>(fonts.ui13.baseSize) + 10.0f);

        drawText(fonts.ui13, "Оплата", cx, cy, theme::textMuted);
        char rw[24];
        std::snprintf(rw, sizeof(rw), "+$ %d", c.rewardMoney);
        float rww = measureText(fonts.mono13, rw);
        drawText(fonts.mono13, rw, cx + cw - rww, cy, theme::success);
        cy += std::max(28.0f, static_cast<float>(fonts.ui13.baseSize) + 12.0f);

        DrawLineEx({cx, cy}, {cx + cw, cy}, 1.0f, theme::hairline);
        cy += 10.0f;
        drawText(fonts.ui13, c.perkTitle, cx, cy, theme::accent);
        cy += static_cast<float>(fonts.ui13.baseSize) + 4.0f;
        drawTextWrapped(fonts.ui13, c.perkDesc, {cx, cy, cw, 0.0f}, theme::textSecondary, 3.0f);

        Rectangle pickBtn = {cx, cr.y + cr.height - 16.0f - 36.0f, cw, 36.0f};
        if (drawButton(fonts.ui15, pickBtn, "Взять контракт",
                       hov ? ButtonKind::Primary : ButtonKind::Secondary)) {
            queueAction(UiAction::PickContract, i);
        }
    }

    std::string perks = freeplay.activePerksSummary();
    float footY = m.y + m.height - 20.0f - static_cast<float>(fonts.mono13.baseSize);
    if (!perks.empty()) {
        drawText(fonts.mono13, "Активные апгрейды: " + perks, x, footY, theme::textMuted);
    } else {
        drawText(fonts.mono13, "Esc — пауза и настройки · 3 нарушения SLA завершают дежурство",
                 x, footY, theme::textMuted);
    }
}

void Game::updateEnding(float dt) {
    (void)dt;
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || IsKeyPressed(KEY_ESCAPE)) {
        screen = Screen::MainMenu;
    }
}

void Game::drawEnding() {
    float sw = static_cast<float>(GetScreenWidth());
    float sh = static_cast<float>(GetScreenHeight());

    constexpr float COL_W = 560.0f;
    float colX = std::round((sw - COL_W) * 0.5f);

    const auto& lines = endingLines();
    float blockH = 28.0f + 32.0f + lines.size() * 36.0f + 24.0f + 24.0f + 32.0f + 36.0f;
    float y = std::round((sh - blockH) * 0.5f);

    drawTape(fonts.mono13, "Смена 8 · 08:00", colX, y);
    y += 48.0f;

    for (const char* line : lines) {
        drawText(fonts.ui18, line, colX, y, theme::textPrimary);
        y += 36.0f;
    }

    y += 16.0f;
    drawText(fonts.ui15, "Спасибо за смены", colX, y, theme::textSecondary);
    y += 44.0f;

    if (drawButton(fonts.ui15, {colX, y, 160.0f, 36.0f}, "В меню", ButtonKind::Primary)) {
        queueScreen(Screen::MainMenu);
    }
}

}
