#include "game.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include "theme.hpp"

namespace df {

namespace {

constexpr std::array<float, 5> ZOOM_LEVELS = {1.0f, 1.5f, 2.0f, 2.5f, 3.0f};

Vector2 slotWorldPos(int tx, int ty, Dir fromDir, Dir toDir, bool secondHalf, float progress) {
    float cx = (tx + 0.5f) * TILE_SIZE;
    float cy = (ty + 0.5f) * TILE_SIZE;
    float p = std::clamp(progress, 0.0f, 1.0f);

    if (!secondHalf) {
        float sx = cx + dirDx(fromDir) * (TILE_SIZE * 0.5f);
        float sy = cy + dirDy(fromDir) * (TILE_SIZE * 0.5f);
        return {sx + (cx - sx) * p, sy + (cy - sy) * p};
    } else {
        float ex = cx + dirDx(toDir) * (TILE_SIZE * 0.5f);
        float ey = cy + dirDy(toDir) * (TILE_SIZE * 0.5f);
        return {cx + (ex - cx) * p, cy + (ey - cy) * p};
    }
}

void drawArrowIndicator(Vector2 center, Dir d, float offset, float size, Color col) {
    Vector2 dirV = {static_cast<float>(dirDx(d)), static_cast<float>(dirDy(d))};
    Vector2 perp = {-dirV.y, dirV.x};
    Vector2 tip = {center.x + dirV.x * (offset + size), center.y + dirV.y * (offset + size)};
    Vector2 b1  = {center.x + dirV.x * offset + perp.x * (size * 0.6f),
                   center.y + dirV.y * offset + perp.y * (size * 0.6f)};
    Vector2 b2  = {center.x + dirV.x * offset - perp.x * (size * 0.6f),
                   center.y + dirV.y * offset - perp.y * (size * 0.6f)};
    DrawTriangle(tip, b2, b1, col);
}

}

std::string Game::formatTime(float seconds) {
    int total = std::max(0, static_cast<int>(std::floor(seconds)));
    int m = total / 60;
    int s = total % 60;
    char buf[24];
    std::snprintf(buf, sizeof(buf), "%d:%02d", m, s);
    return buf;
}

const char* Game::appVersion() {
#ifdef DATAFLOW_VERSION
    return DATAFLOW_VERSION;
#else
    return "1.0.0";
#endif
}

void Game::init(bool loadSavedProgress) {
    persistProgress = loadSavedProgress;
    progress.reset();
    settings = GameSettings{};
    if (loadSavedProgress) {
        progress.load();
        settings.load();
    }
    fonts.init(textScaleFactor(settings.textScale));
    sprites.init();
    sounds.init();
    if (loadSavedProgress && settings.displayMode != DisplayMode::Windowed) {
        applyDisplayMode(settings.displayMode);
    }
    applyAudioSettings(settings, sounds);
    if (loadSavedProgress) {
        updater.startCheck(appVersion(), false);
    }
    selectedLevelIdx = std::clamp(progress.nextShiftToPlay() - 1, 0, CampaignProgress::LEVEL_COUNT - 1);
    menuFadeAlpha = 0.0f;
    menuFadeDir = 0;
    loadMenuScene(0);
    screen = Screen::MainMenu;
}

void Game::shutdown() {
    updater.requestCancel();
    sounds.unload();
    sprites.unload();
    fonts.unload();
}

void Game::restartIntoUpdate() {
    if (persistProgress) {
        settings.save();
    }
    if (launchUpdatedExecutable()) {
        shouldQuit = true;
    } else {
        updateRestartDeferred = true;
        updateRestartTimer = -1.0f;
        showToast("Не удалось перезапустить игру — откройте её вручную");
    }
}

const char* Game::menuSceneTitle(int sceneIdx) {
    switch (((sceneIdx % MENU_SCENE_COUNT) + MENU_SCENE_COUNT) % MENU_SCENE_COUNT) {
        case 0: return "Дежурная смена";
        case 1: return "Оборона от «Роя»";
        case 2: return "Магистральный узел";
        case 3: return "ИИ-кластер";
    }
    return "";
}

void Game::loadMenuScene(int sceneIdx) {
    menuSceneIdx = ((sceneIdx % MENU_SCENE_COUNT) + MENU_SCENE_COUNT) % MENU_SCENE_COUNT;
    menuSceneTimer = 0.0f;

    menuWorld.resetEmpty(40, 24);
    menuWorld.allowAllBuildings();
    menuWorld.money = 9999;

    for (int x = 0; x < menuWorld.width; ++x) {
        menuWorld.at(x, 0).ground = TileGround::Wall;
        menuWorld.at(x, menuWorld.height - 1).ground = TileGround::Wall;
    }
    for (int y = 0; y < menuWorld.height; ++y) {
        menuWorld.at(0, y).ground = TileGround::Wall;
        menuWorld.at(menuWorld.width - 1, y).ground = TileGround::Wall;
    }

    auto paintRect = [&](int x0, int y0, int w, int h, TileGround g) {
        for (int dy = 0; dy < h; ++dy) {
            for (int dx = 0; dx < w; ++dx) {
                menuWorld.at(x0 + dx, y0 + dy).ground = g;
            }
        }
    };

    if (menuSceneIdx == 0) {
        menuWorld.ddosEvery = 4;
        paintRect(15, 10, 3, 3, TileGround::IspNode);
        paintRect(16, 16, 2, 2, TileGround::ArchiveNode);

        menuWorld.placeBuilding(15, 7, BuildingType::PowerUnit, Dir::North, true);
        menuWorld.placeBuilding(17, 7, BuildingType::PowerUnit, Dir::North, true);
        menuWorld.placeBuilding(17, 11, BuildingType::Ingress, Dir::East, true);
        menuWorld.placeBuilding(18, 11, BuildingType::Cable, Dir::East, true);
        menuWorld.placeBuilding(19, 11, BuildingType::Cable, Dir::East, true);
        menuWorld.placeBuilding(20, 11, BuildingType::Firewall, Dir::East, true);
        menuWorld.placeBuilding(21, 11, BuildingType::Cable, Dir::East, true);
        menuWorld.placeBuilding(22, 11, BuildingType::Parser, Dir::East, true);
        menuWorld.placeBuilding(23, 11, BuildingType::Cable, Dir::East, true);
        menuWorld.placeBuilding(24, 11, BuildingType::Splitter, Dir::East, true);
        menuWorld.placeBuilding(24, 10, BuildingType::Cable, Dir::North, true);
        menuWorld.placeBuilding(24, 9, BuildingType::ResearchLab, Dir::North, true);
        menuWorld.placeBuilding(25, 11, BuildingType::Cable, Dir::East, true);
        menuWorld.placeBuilding(26, 11, BuildingType::Bridge, Dir::East, true);
        menuWorld.placeBuilding(27, 11, BuildingType::Fiber, Dir::East, true);
        menuWorld.placeBuilding(28, 11, BuildingType::Fiber, Dir::East, true);
        menuWorld.placeBuilding(29, 11, BuildingType::ProdGateway, Dir::North, true);

        menuWorld.placeBuilding(17, 16, BuildingType::Ingress, Dir::East, true);
        for (int x = 18; x <= 21; ++x) menuWorld.placeBuilding(x, 16, BuildingType::Cable, Dir::East, true);
        menuWorld.placeBuilding(22, 16, BuildingType::Database, Dir::East, true);
        menuWorld.placeBuilding(22, 14, BuildingType::Cooler, Dir::North, true);
        for (int x = 23; x <= 25; ++x) menuWorld.placeBuilding(x, 16, BuildingType::Cable, Dir::East, true);
        menuWorld.placeBuilding(26, 16, BuildingType::Cable, Dir::North, true);
        for (int y = 15; y >= 12; --y) menuWorld.placeBuilding(26, y, BuildingType::Cable, Dir::North, true);
        for (int y = 10; y >= 8; --y) menuWorld.placeBuilding(26, y, BuildingType::Cable, Dir::North, true);
        menuWorld.placeBuilding(26, 7, BuildingType::Cable, Dir::East, true);
        menuWorld.placeBuilding(27, 7, BuildingType::Cable, Dir::East, true);
        menuWorld.placeBuilding(28, 7, BuildingType::Cable, Dir::East, true);
        menuWorld.placeBuilding(29, 7, BuildingType::ProdGateway, Dir::North, true);

        menuBaseTarget = {22.5f * TILE_SIZE, 12.0f * TILE_SIZE};
    } else if (menuSceneIdx == 1) {
        menuWorld.ddosEvery = 2;
        paintRect(15, 9, 2, 7, TileGround::IspNode);
        paintRect(20, 6, 1, 3, TileGround::Wall);
        paintRect(20, 16, 1, 3, TileGround::Wall);

        menuWorld.placeBuilding(16, 7, BuildingType::PowerUnit, Dir::North, true);
        menuWorld.placeBuilding(18, 7, BuildingType::PowerUnit, Dir::North, true);
        menuWorld.placeBuilding(22, 7, BuildingType::PowerUnit, Dir::North, true);

        for (int row : {9, 12, 15}) {
            menuWorld.placeBuilding(16, row, BuildingType::Ingress, Dir::East, true);
            menuWorld.placeBuilding(17, row, BuildingType::Cable, Dir::East, true);
            menuWorld.placeBuilding(18, row, BuildingType::Cable, Dir::East, true);
            menuWorld.placeBuilding(19, row, BuildingType::Firewall, Dir::East, true);
            menuWorld.placeBuilding(20, row, BuildingType::Cable, Dir::East, true);
            menuWorld.placeBuilding(21, row, BuildingType::Cable, Dir::East, true);
        }
        for (int y = 9; y <= 11; ++y) menuWorld.placeBuilding(22, y, BuildingType::Cable, Dir::South, true);
        for (int y = 15; y >= 13; --y) menuWorld.placeBuilding(22, y, BuildingType::Cable, Dir::North, true);

        menuWorld.placeBuilding(22, 12, BuildingType::Merger, Dir::East, true);
        menuWorld.placeBuilding(23, 12, BuildingType::Fiber, Dir::East, true);
        menuWorld.placeBuilding(24, 12, BuildingType::Fiber, Dir::East, true);
        menuWorld.placeBuilding(25, 12, BuildingType::Splitter, Dir::East, true);

        menuWorld.placeBuilding(25, 11, BuildingType::Fiber, Dir::North, true);
        menuWorld.placeBuilding(25, 10, BuildingType::Fiber, Dir::North, true);
        menuWorld.placeBuilding(25, 9, BuildingType::Parser, Dir::East, true);
        menuWorld.placeBuilding(26, 9, BuildingType::Fiber, Dir::East, true);
        menuWorld.placeBuilding(27, 9, BuildingType::Fiber, Dir::East, true);
        menuWorld.placeBuilding(28, 9, BuildingType::ProdGateway, Dir::North, true);

        menuWorld.placeBuilding(26, 12, BuildingType::Fiber, Dir::East, true);
        menuWorld.placeBuilding(27, 12, BuildingType::Crypto, Dir::East, true);
        menuWorld.placeBuilding(27, 10, BuildingType::Cooler, Dir::North, true);
        menuWorld.placeBuilding(28, 12, BuildingType::Fiber, Dir::East, true);
        menuWorld.placeBuilding(29, 12, BuildingType::ProdGateway, Dir::North, true);

        menuWorld.placeBuilding(25, 13, BuildingType::Fiber, Dir::South, true);
        menuWorld.placeBuilding(25, 14, BuildingType::Fiber, Dir::South, true);
        menuWorld.placeBuilding(25, 15, BuildingType::Parser, Dir::East, true);
        menuWorld.placeBuilding(26, 15, BuildingType::Fiber, Dir::East, true);
        menuWorld.placeBuilding(27, 15, BuildingType::Fiber, Dir::East, true);
        menuWorld.placeBuilding(28, 15, BuildingType::ProdGateway, Dir::North, true);

        menuBaseTarget = {22.5f * TILE_SIZE, 12.0f * TILE_SIZE};
    } else if (menuSceneIdx == 2) {
        menuWorld.ddosEvery = 0;
        paintRect(15, 8, 2, 2, TileGround::ArchiveNode);
        paintRect(15, 15, 2, 2, TileGround::ArchiveNode);
        paintRect(22, 6, 1, 6, TileGround::Wall);
        paintRect(22, 13, 1, 6, TileGround::Wall);

        menuWorld.placeBuilding(18, 6, BuildingType::PowerUnit, Dir::North, true);
        menuWorld.placeBuilding(20, 6, BuildingType::PowerUnit, Dir::North, true);
        menuWorld.placeBuilding(24, 6, BuildingType::PowerUnit, Dir::North, true);

        menuWorld.placeBuilding(16, 8, BuildingType::Ingress, Dir::East, true);
        menuWorld.placeBuilding(17, 8, BuildingType::Cable, Dir::East, true);
        menuWorld.placeBuilding(18, 8, BuildingType::Database, Dir::East, true);
        menuWorld.placeBuilding(18, 10, BuildingType::Cooler, Dir::North, true);
        menuWorld.placeBuilding(19, 8, BuildingType::Fiber, Dir::East, true);
        menuWorld.placeBuilding(20, 8, BuildingType::Fiber, Dir::East, true);
        for (int y = 8; y <= 11; ++y) menuWorld.placeBuilding(21, y, BuildingType::Fiber, Dir::South, true);

        menuWorld.placeBuilding(16, 15, BuildingType::Ingress, Dir::East, true);
        menuWorld.placeBuilding(17, 15, BuildingType::Fiber, Dir::East, true);
        menuWorld.placeBuilding(18, 15, BuildingType::Fiber, Dir::East, true);
        menuWorld.placeBuilding(19, 15, BuildingType::Bridge, Dir::North, true);
        menuWorld.placeBuilding(20, 15, BuildingType::Fiber, Dir::East, true);
        for (int y = 15; y >= 13; --y) menuWorld.placeBuilding(21, y, BuildingType::Fiber, Dir::North, true);

        menuWorld.placeBuilding(16, 16, BuildingType::Ingress, Dir::East, true);
        menuWorld.placeBuilding(17, 16, BuildingType::Cable, Dir::East, true);
        menuWorld.placeBuilding(18, 16, BuildingType::Database, Dir::East, true);
        menuWorld.placeBuilding(18, 14, BuildingType::Cooler, Dir::North, true);
        menuWorld.placeBuilding(19, 16, BuildingType::Fiber, Dir::North, true);
        menuWorld.placeBuilding(19, 14, BuildingType::Fiber, Dir::North, true);
        menuWorld.placeBuilding(19, 13, BuildingType::Fiber, Dir::North, true);
        menuWorld.placeBuilding(19, 12, BuildingType::Fiber, Dir::East, true);
        menuWorld.placeBuilding(20, 12, BuildingType::Fiber, Dir::East, true);

        menuWorld.placeBuilding(21, 12, BuildingType::Merger, Dir::East, true);
        for (int x = 22; x <= 24; ++x) menuWorld.placeBuilding(x, 12, BuildingType::Fiber, Dir::East, true);
        menuWorld.placeBuilding(25, 12, BuildingType::Splitter, Dir::East, true);

        menuWorld.placeBuilding(25, 11, BuildingType::Fiber, Dir::North, true);
        menuWorld.placeBuilding(25, 10, BuildingType::Fiber, Dir::North, true);
        menuWorld.placeBuilding(25, 9, BuildingType::Fiber, Dir::East, true);
        menuWorld.placeBuilding(26, 9, BuildingType::Fiber, Dir::East, true);
        menuWorld.placeBuilding(27, 9, BuildingType::Fiber, Dir::East, true);
        menuWorld.placeBuilding(28, 9, BuildingType::ProdGateway, Dir::North, true);

        menuWorld.placeBuilding(26, 12, BuildingType::Fiber, Dir::East, true);
        menuWorld.placeBuilding(27, 12, BuildingType::Fiber, Dir::East, true);
        menuWorld.placeBuilding(28, 12, BuildingType::ProdGateway, Dir::North, true);

        menuWorld.placeBuilding(25, 13, BuildingType::Fiber, Dir::South, true);
        menuWorld.placeBuilding(25, 14, BuildingType::Fiber, Dir::South, true);
        menuWorld.placeBuilding(25, 15, BuildingType::Fiber, Dir::East, true);
        menuWorld.placeBuilding(26, 15, BuildingType::Fiber, Dir::East, true);
        menuWorld.placeBuilding(27, 15, BuildingType::Fiber, Dir::East, true);
        menuWorld.placeBuilding(28, 15, BuildingType::ProdGateway, Dir::North, true);

        menuBaseTarget = {22.0f * TILE_SIZE, 12.0f * TILE_SIZE};
    } else {
        menuWorld.ddosEvery = 4;
        paintRect(15, 8, 2, 2, TileGround::IspNode);
        paintRect(15, 15, 2, 2, TileGround::ArchiveNode);

        menuWorld.placeBuilding(18, 6, BuildingType::PowerUnit, Dir::North, true);
        menuWorld.placeBuilding(20, 6, BuildingType::PowerUnit, Dir::North, true);
        menuWorld.placeBuilding(22, 6, BuildingType::PowerUnit, Dir::North, true);
        menuWorld.placeBuilding(24, 6, BuildingType::PowerUnit, Dir::North, true);

        menuWorld.placeBuilding(16, 8, BuildingType::Ingress, Dir::East, true);
        menuWorld.placeBuilding(17, 8, BuildingType::Cable, Dir::East, true);
        menuWorld.placeBuilding(18, 8, BuildingType::Firewall, Dir::East, true);
        menuWorld.placeBuilding(19, 8, BuildingType::Cable, Dir::East, true);
        menuWorld.placeBuilding(20, 8, BuildingType::Crypto, Dir::East, true);
        for (int x = 21; x <= 23; ++x) menuWorld.placeBuilding(x, 8, BuildingType::Fiber, Dir::East, true);
        menuWorld.placeBuilding(24, 8, BuildingType::Fiber, Dir::South, true);
        menuWorld.placeBuilding(24, 9, BuildingType::Fiber, Dir::South, true);

        menuWorld.placeBuilding(16, 9, BuildingType::Ingress, Dir::East, true);
        menuWorld.placeBuilding(17, 9, BuildingType::Cable, Dir::East, true);
        menuWorld.placeBuilding(18, 9, BuildingType::Firewall, Dir::East, true);
        menuWorld.placeBuilding(19, 9, BuildingType::Cable, Dir::East, true);
        menuWorld.placeBuilding(20, 9, BuildingType::Crypto, Dir::East, true);
        menuWorld.placeBuilding(21, 9, BuildingType::Fiber, Dir::East, true);
        menuWorld.placeBuilding(22, 9, BuildingType::Fiber, Dir::East, true);
        menuWorld.placeBuilding(23, 9, BuildingType::Fiber, Dir::South, true);
        menuWorld.placeBuilding(23, 10, BuildingType::Bridge, Dir::North, true);
        for (int y = 11; y <= 13; ++y) menuWorld.placeBuilding(23, y, BuildingType::Fiber, Dir::South, true);
        menuWorld.placeBuilding(23, 14, BuildingType::Fiber, Dir::East, true);

        menuWorld.placeBuilding(16, 15, BuildingType::Ingress, Dir::East, true);
        menuWorld.placeBuilding(17, 15, BuildingType::Cable, Dir::East, true);
        menuWorld.placeBuilding(18, 15, BuildingType::Cable, Dir::East, true);
        menuWorld.placeBuilding(19, 15, BuildingType::Database, Dir::East, true);
        menuWorld.placeBuilding(20, 15, BuildingType::Fiber, Dir::East, true);
        menuWorld.placeBuilding(21, 15, BuildingType::Fiber, Dir::East, true);
        for (int y = 15; y >= 11; --y) menuWorld.placeBuilding(22, y, BuildingType::Fiber, Dir::North, true);
        menuWorld.placeBuilding(22, 10, BuildingType::Fiber, Dir::East, true);

        menuWorld.placeBuilding(16, 16, BuildingType::Ingress, Dir::East, true);
        menuWorld.placeBuilding(17, 16, BuildingType::Cable, Dir::East, true);
        menuWorld.placeBuilding(18, 16, BuildingType::Cable, Dir::East, true);
        menuWorld.placeBuilding(19, 16, BuildingType::Database, Dir::East, true);
        for (int x = 20; x <= 23; ++x) menuWorld.placeBuilding(x, 16, BuildingType::Fiber, Dir::East, true);
        menuWorld.placeBuilding(24, 16, BuildingType::Fiber, Dir::North, true);
        menuWorld.placeBuilding(24, 15, BuildingType::Fiber, Dir::North, true);

        menuWorld.placeBuilding(20, 10, BuildingType::Cooler, Dir::North, true);
        menuWorld.placeBuilding(19, 17, BuildingType::Cooler, Dir::North, true);
        menuWorld.placeBuilding(24, 12, BuildingType::Cooler, Dir::North, true);

        menuWorld.placeBuilding(24, 10, BuildingType::AiCluster, Dir::East, true);
        menuWorld.placeBuilding(24, 14, BuildingType::AiCluster, Dir::East, true);

        menuWorld.placeBuilding(25, 10, BuildingType::Fiber, Dir::East, true);
        menuWorld.placeBuilding(26, 10, BuildingType::Fiber, Dir::South, true);
        menuWorld.placeBuilding(26, 11, BuildingType::Fiber, Dir::South, true);

        menuWorld.placeBuilding(25, 14, BuildingType::Fiber, Dir::East, true);
        menuWorld.placeBuilding(26, 14, BuildingType::Fiber, Dir::North, true);
        menuWorld.placeBuilding(26, 13, BuildingType::Fiber, Dir::North, true);

        menuWorld.placeBuilding(26, 12, BuildingType::Merger, Dir::East, true);
        menuWorld.placeBuilding(27, 12, BuildingType::Fiber, Dir::East, true);
        menuWorld.placeBuilding(28, 12, BuildingType::Fiber, Dir::East, true);
        menuWorld.placeBuilding(29, 12, BuildingType::ProdGateway, Dir::North, true);

        menuBaseTarget = {22.5f * TILE_SIZE, 12.0f * TILE_SIZE};
    }

    // Прокручиваем симуляцию вперёд, чтобы пакеты двигались с первого кадра
    for (int i = 0; i < 60 * 14; ++i) {
        menuWorld.step(1.0f / 60.0f);
    }
    menuWorld.popups.clear();

    menuCamera.zoom = 2.0f;
    menuCamera.rotation = 0.0f;
    menuCamera.target = menuBaseTarget;
}

void Game::fitCameraToWorld() {
    float sw = static_cast<float>(GetScreenWidth());
    float sh = static_cast<float>(GetScreenHeight());
    float availW = std::max(320.0f, sw - 48.0f);
    float availH = std::max(240.0f, sh - TOP_BAR_H - HOTBAR_H - 32.0f);
    float worldW = static_cast<float>(world.width * TILE_SIZE);
    float worldH = static_cast<float>(world.height * TILE_SIZE);

    zoomIndex = 0;
    for (int i = static_cast<int>(ZOOM_LEVELS.size()) - 1; i >= 0; --i) {
        float z = ZOOM_LEVELS[static_cast<size_t>(i)];
        if (worldW * z <= availW && worldH * z <= availH) {
            zoomIndex = i;
            break;
        }
    }

    camera.zoom = ZOOM_LEVELS[static_cast<size_t>(zoomIndex)];
    camera.rotation = 0.0f;
    camera.target = {worldW * 0.5f, worldH * 0.5f};
    camera.offset = {sw * 0.5f, TOP_BAR_H + (sh - TOP_BAR_H - HOTBAR_H) * 0.5f};
}

std::vector<BuildingType> Game::getHotbarBuildings() const {
    std::vector<BuildingType> list;
    for (size_t i = 1; i < static_cast<size_t>(BuildingType::Count); ++i) {
        BuildingType bt = static_cast<BuildingType>(i);
        if (bt == BuildingType::ProdGateway) continue;
        if (world.isBuildingAllowed(bt)) {
            list.push_back(bt);
        }
    }
    return list;
}

void Game::showToast(const std::string& msg) {
    toastText = msg;
    toastTimer = 2.0f;
}

void Game::openBriefing(int levelIdx) {
    currentLevelIdx = std::clamp(levelIdx, 0, static_cast<int>(allLevels().size()) - 1);
    selectedLevelIdx = currentLevelIdx;
    transcript.setLines(currentLevel().briefing);
    screen = Screen::Briefing;
    paused = false;
}

void Game::startShift(int levelIdx) {
    isFreeplay = false;
    currentLevelIdx = std::clamp(levelIdx, 0, static_cast<int>(allLevels().size()) - 1);
    selectedLevelIdx = currentLevelIdx;
    const LevelDef& lvl = currentLevel();

    loadLevel(world, lvl);
    fitCameraToWorld();

    paused = false;
    simPaused = false;
    simSpeed = 1;
    simAccumulator = 0.0f;
    winDelayTimer = -1.0f;
    winTime = 0.0f;
    isDraggingBuild = false;
    isDraggingRemove = false;
    lastDragX = -1;
    lastDragY = -1;

    auto hotbar = getHotbarBuildings();
    selectedBuilding = hotbar.empty() ? BuildingType::None : hotbar[0];
    selectedDir = Dir::East;

    tutorialIdx = 0;
    firedEvents.assign(lvl.events.size(), false);
    hintedOverheat = false;
    hintedPower = false;
    hintedPenalty = false;
    hintedStalled = false;

    liveChat.clear();
    if (!lvl.tutorial.empty()) {
        float autoHide = (lvl.tutorial[0].cond == StepCond::Final) ? 10.0f : -1.0f;
        liveChat.show(Speaker::Palych, lvl.tutorial[0].text, autoHide);
    }

    toastText.clear();
    toastTimer = 0.0f;
    screen = Screen::Playing;
}

void Game::startFreeplay() {
    isFreeplay = true;
    uint32_t seed = static_cast<uint32_t>(GetTime() * 1000.0) ^ 0x51A247u;
    freeplay.init(world, seed);
    fitCameraToWorld();

    paused = false;
    simPaused = false;
    simSpeed = 1;
    simAccumulator = 0.0f;
    winDelayTimer = -1.0f;
    winTime = 0.0f;
    isDraggingBuild = false;
    isDraggingRemove = false;
    lastDragX = -1;
    lastDragY = -1;

    auto hotbar = getHotbarBuildings();
    selectedBuilding = hotbar.empty() ? BuildingType::None : hotbar[0];
    selectedDir = Dir::East;

    tutorialIdx = 0;
    firedEvents.clear();
    hintedOverheat = false;
    hintedPower = false;
    hintedPenalty = false;
    hintedStalled = false;

    liveChat.show(Speaker::Palych,
                  "Свободное дежурство 24/7. Бери SLA-контракт, копи модификаторы и держи зал в инцидентах.",
                  9.0f);

    toastText.clear();
    toastTimer = 0.0f;
    screen = Screen::Playing;
}

void Game::enterDebrief(bool success) {
    debriefSuccess = success;
    paused = false;
    if (isFreeplay) {
        progress.recordFreeplay(freeplay.contractsDone);
        if (persistProgress) {
            progress.save();
        }
        transcript.setLines({});
        sounds.playAlert();
        screen = Screen::Debrief;
        return;
    }
    if (success) {
        float finalTime = (winTime > 0.0f) ? winTime : world.simTime;
        progress.recordWin(currentLevel().number, finalTime);
        if (persistProgress) {
            progress.save();
        }
        transcript.setLines(currentLevel().debrief);
        sounds.playVictory();
    } else {
        transcript.setLines({});
        sounds.playAlert();
    }
    screen = Screen::Debrief;
}

void Game::queueAction(UiAction act, int arg) {
    pendingAction = act;
    pendingActionInt = arg;
}

void Game::queueScreen(Screen scr) {
    pendingAction = UiAction::GoScreen;
    pendingActionScreen = scr;
}

void Game::applyPendingUiAction() {
    UiAction act = pendingAction;
    if (act == UiAction::None) return;
    pendingAction = UiAction::None;

    switch (act) {
        case UiAction::OpenBriefing:
            openBriefing(pendingActionInt);
            break;
        case UiAction::StartShift:
            startShift(pendingActionInt);
            break;
        case UiAction::StartFreeplay:
            startFreeplay();
            break;
        case UiAction::PickContract:
            if (isFreeplay && freeplay.pickingContract) {
                freeplay.pickContract(world, pendingActionInt);
                sounds.playPlace();
            }
            break;
        case UiAction::GoScreen:
            paused = false;
            showSettings = false;
            draggingVolume = false;
            screen = pendingActionScreen;
            break;
        case UiAction::SetPaused:
            paused = (pendingActionInt != 0);
            break;
        case UiAction::OpenSettings:
            showSettings = true;
            break;
        case UiAction::CloseSettings:
            showSettings = false;
            draggingVolume = false;
            settings.save();
            break;
        case UiAction::SetTextScale: {
            TextScale ts = static_cast<TextScale>(std::clamp(pendingActionInt, 0, 2));
            if (settings.textScale != ts) {
                settings.textScale = ts;
                fonts.reload(textScaleFactor(ts));
                settings.save();
            }
            break;
        }
        case UiAction::Quit:
            shouldQuit = true;
            break;
        case UiAction::None:
            break;
    }
}

void Game::setupDemoShift1() {
    startShift(0);
    world.placeBuilding(8, 5, BuildingType::PowerUnit, Dir::North);
    tutorialIdx = 2;
    liveChat.show(Speaker::Palych, currentLevel().tutorial[2].text, -1.0f);
    liveChat.finishTyping();
    selectedBuilding = BuildingType::Ingress;
    selectedDir = Dir::East;
}

void Game::setupDemoShift5() {
    startShift(4);
    world.placeBuilding(8, 4, BuildingType::PowerUnit, Dir::North);
    world.placeBuilding(5, 8, BuildingType::Ingress, Dir::East);
    for (int x = 6; x <= 11; ++x) world.placeBuilding(x, 8, BuildingType::Cable, Dir::East);
    world.placeBuilding(12, 8, BuildingType::Database, Dir::East);
    world.placeBuilding(12, 6, BuildingType::Cooler, Dir::North);
    for (int x = 13; x <= 21; ++x) world.placeBuilding(x, 8, BuildingType::Cable, Dir::East);
    for (int i = 0; i < 60 * 14; ++i) {
        world.step(1.0f / 60.0f);
    }
    selectedBuilding = BuildingType::Cable;
}

bool Game::isMouseOverHud(Vector2 mouse) const {
    float sh = static_cast<float>(GetScreenHeight());

    if (paused) return true;
    if (isFreeplay && freeplay.pickingContract) return true;
    if (mouse.y <= TOP_BAR_H) return true;
    if (mouse.y >= sh - HOTBAR_H) return true;

    if (CheckCollisionPointRec(mouse, getObjectivesRect())) return true;

    if (liveChat.active && CheckCollisionPointRec(mouse, getLiveChatRect())) {
        return true;
    }

    return false;
}

void Game::handlePlayingCamera(float dt, bool uiCaptures) {
    float sw = static_cast<float>(GetScreenWidth());
    float sh = static_cast<float>(GetScreenHeight());
    camera.offset = {sw * 0.5f, TOP_BAR_H + (sh - TOP_BAR_H - HOTBAR_H) * 0.5f};

    float panSpeed = (420.0f / camera.zoom) * dt;
    if (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT)) panSpeed *= 1.6f;

    if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP))    camera.target.y -= panSpeed;
    if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN))  camera.target.y += panSpeed;
    if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT))  camera.target.x -= panSpeed;
    if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) camera.target.x += panSpeed;

    if (IsMouseButtonDown(MOUSE_BUTTON_MIDDLE)) {
        Vector2 delta = GetMouseDelta();
        camera.target.x -= delta.x / camera.zoom;
        camera.target.y -= delta.y / camera.zoom;
    }

    if (!uiCaptures) {
        float wheel = GetMouseWheelMove();
        if (std::abs(wheel) > 0.001f) {
            int nextIdx = std::clamp(zoomIndex + (wheel > 0.0f ? 1 : -1),
                                     0, static_cast<int>(ZOOM_LEVELS.size()) - 1);
            if (nextIdx != zoomIndex) {
                Vector2 mouseScreen = GetMousePosition();
                Vector2 before = GetScreenToWorld2D(mouseScreen, camera);
                zoomIndex = nextIdx;
                camera.zoom = ZOOM_LEVELS[static_cast<size_t>(zoomIndex)];
                Vector2 after = GetScreenToWorld2D(mouseScreen, camera);
                camera.target.x += (before.x - after.x);
                camera.target.y += (before.y - after.y);
            }
        }
    }

    float maxW = static_cast<float>(world.width * TILE_SIZE);
    float maxH = static_cast<float>(world.height * TILE_SIZE);
    camera.target.x = std::clamp(camera.target.x, 0.0f, maxW);
    camera.target.y = std::clamp(camera.target.y, 0.0f, maxH);
}

void Game::handlePlayingHotkeys() {
    if (IsKeyPressed(KEY_ESCAPE)) {
        if (showSettings) {
            showSettings = false;
            draggingVolume = false;
            settings.save();
            return;
        }
        paused = !paused;
        return;
    }
    if (paused) return;
    if (isFreeplay && freeplay.pickingContract) return;

    bool awaitingNext = (!isFreeplay && tutorialIdx < currentLevel().tutorial.size() &&
                         currentLevel().tutorial[tutorialIdx].cond == StepCond::Next);

    if (awaitingNext && (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || IsKeyPressed(KEY_SPACE))) {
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
        return;
    }

    if (IsKeyPressed(KEY_SPACE)) {
        simPaused = !simPaused;
    }
    if (IsKeyPressed(KEY_M)) {
        settings.muted = !settings.muted;
        applyAudioSettings(settings, sounds);
        settings.save();
        showToast(settings.muted ? "Звук выключен" : "Звук включён");
    }
    if (IsKeyPressed(KEY_R)) {
        if (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT)) {
            selectedDir = rotateCCW(selectedDir);
        } else {
            selectedDir = rotateCW(selectedDir);
        }
    }

    auto hotbar = getHotbarBuildings();
    const int numKeys[14] = {
        KEY_ONE, KEY_TWO, KEY_THREE, KEY_FOUR, KEY_FIVE,
        KEY_SIX, KEY_SEVEN, KEY_EIGHT, KEY_NINE, KEY_ZERO,
        KEY_MINUS, KEY_EQUAL, KEY_LEFT_BRACKET, KEY_RIGHT_BRACKET
    };
    for (int i = 0; i < 14 && static_cast<size_t>(i) < hotbar.size(); ++i) {
        if (IsKeyPressed(numKeys[i])) {
            selectedBuilding = hotbar[static_cast<size_t>(i)];
        }
    }
}

void Game::handlePlayingBuild(bool uiCaptures) {
    Vector2 worldMouse = GetScreenToWorld2D(GetMousePosition(), camera);
    int tx = static_cast<int>(std::floor(worldMouse.x / TILE_SIZE));
    int ty = static_cast<int>(std::floor(worldMouse.y / TILE_SIZE));

    // Пипетка Q не выбирает заблокированные и недоступные здания (например, Прод)
    if (IsKeyPressed(KEY_Q) && !uiCaptures) {
        if (world.inBounds(tx, ty)) {
            const Tile& t = world.at(tx, ty);
            if (t.type != BuildingType::None && !t.locked && world.isBuildingAllowed(t.type)) {
                selectedBuilding = t.type;
                selectedDir = t.dir;
            } else {
                selectedBuilding = BuildingType::None;
            }
        } else {
            selectedBuilding = BuildingType::None;
        }
    }

    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
        isDraggingBuild = false;
        lastDragX = -1;
        lastDragY = -1;
    }
    if (IsMouseButtonReleased(MOUSE_BUTTON_RIGHT)) {
        isDraggingRemove = false;
    }

    if (uiCaptures || !world.inBounds(tx, ty)) return;

    if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
        isDraggingRemove = true;
    }
    if (isDraggingRemove && IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) {
        if (world.removeBuilding(tx, ty, true)) {
            sounds.playRemove();
        }
        return;
    }

    if (selectedBuilding != BuildingType::None) {
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            isDraggingBuild = true;
            lastDragX = tx;
            lastDragY = ty;
            std::string reason;
            if (world.canPlace(tx, ty, selectedBuilding, &reason)) {
                if (world.placeBuilding(tx, ty, selectedBuilding, selectedDir)) {
                    sounds.playPlace();
                }
            } else if (!reason.empty() && reason != "Клетка занята") {
                showToast(reason);
            }
        } else if (isDraggingBuild && IsMouseButtonDown(MOUSE_BUTTON_LEFT) &&
                   (tx != lastDragX || ty != lastDragY)) {
            if (isBeltLike(selectedBuilding) && lastDragX >= 0 && lastDragY >= 0) {
                // Пошаговая манхэттенская протяжка без пропусков при быстром движении мыши
                int cx = lastDragX;
                int cy = lastDragY;
                int guard = 64;
                while ((cx != tx || cy != ty) && guard-- > 0) {
                    int remX = tx - cx;
                    int remY = ty - cy;
                    int stepX = 0;
                    int stepY = 0;
                    if (std::abs(remX) >= std::abs(remY)) {
                        stepX = (remX > 0) ? 1 : -1;
                    } else {
                        stepY = (remY > 0) ? 1 : -1;
                    }

                    Dir dragDir = selectedDir;
                    if (stepX == 1) dragDir = Dir::East;
                    else if (stepX == -1) dragDir = Dir::West;
                    else if (stepY == 1) dragDir = Dir::South;
                    else if (stepY == -1) dragDir = Dir::North;

                    int nx = cx + stepX;
                    int ny = cy + stepY;
                    bool nextIsWall = !world.inBounds(nx, ny) ||
                                      world.at(nx, ny).ground == TileGround::Wall;

                    if (!nextIsWall) {
                        selectedDir = dragDir;
                        if (world.inBounds(cx, cy) &&
                            isBeltLike(world.at(cx, cy).type) &&
                            !world.at(cx, cy).locked) {
                            world.at(cx, cy).dir = dragDir;
                        }
                    }

                    cx = nx;
                    cy = ny;
                    if (world.inBounds(cx, cy) && world.canPlace(cx, cy, selectedBuilding)) {
                        if (world.placeBuilding(cx, cy, selectedBuilding, selectedDir)) {
                            sounds.playPlace();
                        }
                    }
                }
            } else {
                if (world.canPlace(tx, ty, selectedBuilding)) {
                    if (world.placeBuilding(tx, ty, selectedBuilding, selectedDir)) {
                        sounds.playPlace();
                    }
                }
            }
            lastDragX = tx;
            lastDragY = ty;
        }
    }
}

void Game::updateTutorialAndEvents() {
    bool tutorialBusy = false;
    if (!isFreeplay) {
        const LevelDef& lvl = currentLevel();

        if (tutorialIdx < lvl.tutorial.size()) {
            const TutorialStep& step = lvl.tutorial[tutorialIdx];
            if (isTutorialStepSatisfied(world, step)) {
                ++tutorialIdx;
                if (tutorialIdx < lvl.tutorial.size()) {
                    float autoHide = (lvl.tutorial[tutorialIdx].cond == StepCond::Final) ? 10.0f : -1.0f;
                    liveChat.show(Speaker::Palych, lvl.tutorial[tutorialIdx].text, autoHide);
                } else {
                    liveChat.clear();
                }
            }
        }

        for (size_t i = 0; i < lvl.events.size(); ++i) {
            if (firedEvents[i]) continue;
            const TimedEvent& ev = lvl.events[i];
            if (i > 0 && ev.setDdosEvery == 4 && !firedEvents[i - 1]) continue;

            bool timeReady = (world.simTime >= ev.atTime);
            bool deliveryReady = (ev.atDelivered >= 0 &&
                                  world.delivered[static_cast<size_t>(ev.atPacket)] >= ev.atDelivered);
            if (timeReady || deliveryReady) {
                firedEvents[i] = true;
                liveChat.show(ev.line.who, ev.line.text, 7.0f);
                if (ev.setDdosEvery >= 0) {
                    world.ddosEvery = ev.setDdosEvery;
                }
                if (ev.line.who == Speaker::Roy) {
                    sounds.playAlert();
                }
            }
        }

        tutorialBusy = (tutorialIdx < lvl.tutorial.size() &&
                        lvl.tutorial[tutorialIdx].cond != StepCond::Final);
    }

    // Одноразовые подсказки Палыча не перебивают активный шаг обучения
    if (!tutorialBusy) {
        if (world.events.alertTriggered && !hintedPenalty && world.isBuildingAllowed(BuildingType::Firewall)) {
            hintedPenalty = true;
            liveChat.show(Speaker::Palych, hintFirstPenalty(), 6.5f);
        } else if (world.events.anyOverheat && !hintedOverheat && world.isBuildingAllowed(BuildingType::Cooler)) {
            hintedOverheat = true;
            liveChat.show(Speaker::Palych, hintOverheat(), 6.5f);
        } else if (world.events.anyPowerShortage && !hintedPower) {
            hintedPower = true;
            liveChat.show(Speaker::Palych, hintPowerShortage(), 6.5f);
        } else if (world.events.anyOutputStalled && !hintedStalled) {
            hintedStalled = true;
            liveChat.show(Speaker::Palych, hintOutputStalled(), 6.5f);
        }
    }

    if (world.events.ddosBlocked) {
        sounds.playBlock();
    }
    if (world.events.alertTriggered) {
        sounds.playAlert();
    }
    world.events = {};
}

void Game::update(float frameDt) {
    updateDisplayFocus(settings.displayMode);

    frameDt = std::min(frameDt, 0.1f);
    if (toastTimer > 0.0f) {
        toastTimer = std::max(0.0f, toastTimer - frameDt);
    }

    UpdateStatus upd = updater.snapshot();
    if (upd.state == UpdateState::ReadyToRestart) {
        if (screen == Screen::MainMenu && !showSettings && !updateRestartDeferred) {
            if (updateRestartTimer < 0.0f) {
                updateRestartTimer = 3.0f;
            }
            updateRestartTimer -= frameDt;
            if (updateRestartTimer <= 0.0f) {
                restartIntoUpdate();
                return;
            }
        } else if (screen != Screen::MainMenu && !updateReadyNotified) {
            updateReadyNotified = true;
            showToast("Обновление " + upd.latestVersion + " установлено — перезапустите из меню");
        }
    } else {
        updateRestartTimer = -1.0f;
    }

    switch (screen) {
        case Screen::MainMenu:
            updateMainMenu(frameDt);
            return;
        case Screen::LevelSelect:
            updateLevelSelect(frameDt);
            return;
        case Screen::Briefing:
            updateBriefing(frameDt);
            return;
        case Screen::Debrief:
            updateDebrief(frameDt);
            return;
        case Screen::Ending:
            updateEnding(frameDt);
            return;
        case Screen::Playing:
            break;
    }

    float sw = static_cast<float>(GetScreenWidth());
    float sh = static_cast<float>(GetScreenHeight());
    camera.offset = {sw * 0.5f, TOP_BAR_H + (sh - TOP_BAR_H - HOTBAR_H) * 0.5f};

    bool uiCaptures = isMouseOverHud(GetMousePosition());
    handlePlayingHotkeys();
    if (paused) return;

    liveChat.update(frameDt);
    if (isFreeplay && freeplay.pickingContract) return;

    handlePlayingCamera(frameDt, uiCaptures);
    handlePlayingBuild(uiCaptures);

    float steppedDt = 0.0f;
    if (!simPaused) {
        animTimer += frameDt * static_cast<float>(simSpeed);
        while (animTimer >= 0.12f) {
            animTimer -= 0.12f;
            animFrame = (animFrame + 1) % SpriteBank::ANIM_FRAMES;
        }

        constexpr float FIXED_DT = 1.0f / 60.0f;
        int maxSteps = 12;
        simAccumulator = std::min(simAccumulator + frameDt * static_cast<float>(simSpeed),
                                  FIXED_DT * static_cast<float>(maxSteps));
        while (simAccumulator >= FIXED_DT && maxSteps-- > 0) {
            world.step(FIXED_DT);
            simAccumulator -= FIXED_DT;
            steppedDt += FIXED_DT;
        }
    }

    updateTutorialAndEvents();

    if (isFreeplay) {
        if (steppedDt > 0.0f) {
            FreeplayUpdateResult res = freeplay.update(world, steppedDt);
            if (res.hasChat) {
                liveChat.show(res.chatWho, res.chatText, 7.5f);
            }
            if (res.playVictory) sounds.playVictory();
            if (res.playAlert) sounds.playAlert();
            if (res.contractCompleted) {
                progress.recordFreeplay(freeplay.contractsDone);
                if (persistProgress) progress.save();
            }
            if (res.gameOver) {
                enterDebrief(false);
                return;
            }
        }
        return;
    }

    const LevelDef& lvl = currentLevel();
    if (winDelayTimer >= 0.0f) {
        winDelayTimer -= frameDt;
        if (winDelayTimer <= 0.0f) {
            enterDebrief(true);
            return;
        }
    } else {
        if (isLevelFailed(world, lvl)) {
            enterDebrief(false);
            return;
        }
        if (evaluateObjectives(world, lvl)) {
            winTime = world.simTime;
            winDelayTimer = 1.0f;
        }
    }
}

void Game::drawPacketSprite(PacketType pkt, float worldX, float worldY) {
    if (pkt == PacketType::None) return;
    Texture2D tex = sprites.packet[static_cast<size_t>(pkt)];
    DrawTexture(tex, static_cast<int>(std::round(worldX - 6.0f)),
                     static_cast<int>(std::round(worldY - 6.0f)), WHITE);
}

void Game::drawGhostPreview(int hx, int hy) {
    if (!world.inBounds(hx, hy)) return;

    bool showCoolerArea = (selectedBuilding == BuildingType::Cooler) ||
                          (world.at(hx, hy).type == BuildingType::Cooler);
    if (showCoolerArea) {
        int rad = std::clamp(world.modifiers.coolerRadius, 1, 4);
        int x0 = std::max(0, hx - rad);
        int y0 = std::max(0, hy - rad);
        int x1 = std::min(world.width - 1, hx + rad);
        int y1 = std::min(world.height - 1, hy + rad);
        Rectangle area = {
            static_cast<float>(x0 * TILE_SIZE),
            static_cast<float>(y0 * TILE_SIZE),
            static_cast<float>((x1 - x0 + 1) * TILE_SIZE),
            static_cast<float>((y1 - y0 + 1) * TILE_SIZE)
        };
        Color coolTint = packetMeta(PacketType::Http).color;
        DrawRectangleRec(area, ColorAlpha(coolTint, 0.12f));
        DrawRectangleLinesEx(area, 1.0f, ColorAlpha(coolTint, 0.65f));
    }

    if (selectedBuilding == BuildingType::None) {
        Rectangle hl = {static_cast<float>(hx * TILE_SIZE), static_cast<float>(hy * TILE_SIZE),
                        static_cast<float>(TILE_SIZE), static_cast<float>(TILE_SIZE)};
        DrawRectangleLinesEx(hl, 1.0f, theme::hairlineHover);
        return;
    }

    bool ok = world.canPlace(hx, hy, selectedBuilding);
    Color tint = ok ? ColorAlpha(theme::textPrimary, 0.72f) : ColorAlpha(theme::danger, 0.68f);
    const BuildingMeta& bm = buildingMeta(selectedBuilding);
    Dir d = bm.rotatable ? selectedDir : Dir::North;

    Texture2D tex = sprites.building[static_cast<size_t>(selectedBuilding)][0];
    Rectangle src = {0.0f, 0.0f, 32.0f, 32.0f};
    Rectangle dst = {(hx + 0.5f) * TILE_SIZE, (hy + 0.5f) * TILE_SIZE, 32.0f, 32.0f};
    DrawTexturePro(tex, src, dst, {16.0f, 16.0f}, static_cast<float>(d) * 90.0f, tint);

    Rectangle box = {static_cast<float>(hx * TILE_SIZE), static_cast<float>(hy * TILE_SIZE),
                     static_cast<float>(TILE_SIZE), static_cast<float>(TILE_SIZE)};
    DrawRectangleLinesEx(box, 1.0f, ok ? theme::accent : theme::danger);

    Vector2 center = {(hx + 0.5f) * TILE_SIZE, (hy + 0.5f) * TILE_SIZE};
    if (bm.rotatable) {
        drawArrowIndicator(center, d, 16.0f, 6.0f, theme::accent);
        if (selectedBuilding == BuildingType::Splitter) {
            drawArrowIndicator(center, rotateCCW(d), 16.0f, 5.0f, ColorAlpha(theme::accent, 0.8f));
            drawArrowIndicator(center, rotateCW(d), 16.0f, 5.0f, ColorAlpha(theme::accent, 0.8f));
        }
    }
}

void Game::drawWorldTiles(const World& w, bool showInteractive) {
    for (int y = 0; y < w.height; ++y) {
        for (int x = 0; x < w.width; ++x) {
            const Tile& t = w.at(x, y);
            int px = x * TILE_SIZE;
            int py = y * TILE_SIZE;
            if (t.ground == TileGround::Wall) {
                DrawTexture(sprites.wallTiles[(x + y) & 1], px, py, WHITE);
            } else if (t.ground == TileGround::IspNode) {
                DrawTexture(sprites.ispNode[animFrame], px, py, WHITE);
            } else if (t.ground == TileGround::ArchiveNode) {
                DrawTexture(sprites.archiveNode[animFrame], px, py, WHITE);
            } else {
                DrawTexture(sprites.floorTiles[t.floorVariant & 3], px, py, WHITE);
            }
        }
    }

    Rectangle src = {0.0f, 0.0f, 32.0f, 32.0f};
    for (int y = 0; y < w.height; ++y) {
        for (int x = 0; x < w.width; ++x) {
            const Tile& t = w.at(x, y);
            if (t.type == BuildingType::None) continue;

            if (isBeltLike(t.type)) {
                bool fiber = (t.type == BuildingType::Fiber);
                int bend = w.getBeltVisualBend(x, y);
                Texture2D tex = fiber
                    ? (bend < 0 ? sprites.fiberLeft[animFrame] : (bend > 0 ? sprites.fiberRight[animFrame] : sprites.fiberStraight[animFrame]))
                    : (bend < 0 ? sprites.cableLeft[animFrame] : (bend > 0 ? sprites.cableRight[animFrame] : sprites.cableStraight[animFrame]));

                Rectangle dst = {(x + 0.5f) * TILE_SIZE, (y + 0.5f) * TILE_SIZE, 32.0f, 32.0f};
                DrawTexturePro(tex, src, dst, {16.0f, 16.0f}, static_cast<float>(t.dir) * 90.0f, WHITE);
            } else if (t.type == BuildingType::Bridge) {
                DrawTexture(sprites.building[static_cast<size_t>(BuildingType::Bridge)][animFrame],
                            x * TILE_SIZE, y * TILE_SIZE, WHITE);
            }
        }
    }

    for (int y = 0; y < w.height; ++y) {
        for (int x = 0; x < w.width; ++x) {
            const Tile& t = w.at(x, y);
            if (isBeltLike(t.type)) {
                if (t.slotIn.item != PacketType::None) {
                    Vector2 p = slotWorldPos(x, y, t.slotIn.fromDir, t.dir, false, t.slotIn.progress);
                    drawPacketSprite(t.slotIn.item, p.x, p.y);
                }
                if (t.slotOut.item != PacketType::None) {
                    Vector2 p = slotWorldPos(x, y, t.slotOut.fromDir, t.dir, true, t.slotOut.progress);
                    drawPacketSprite(t.slotOut.item, p.x, p.y);
                }
            } else if (t.type == BuildingType::Bridge) {
                if (t.bridgeH.item != PacketType::None) {
                    Dir outD = oppositeDir(t.bridgeH.fromDir);
                    float cx = (x + 0.5f) * TILE_SIZE;
                    float cy = (y + 0.5f) * TILE_SIZE;
                    float sx = cx + dirDx(t.bridgeH.fromDir) * 16.0f;
                    float ex = cx + dirDx(outD) * 16.0f;
                    drawPacketSprite(t.bridgeH.item, sx + (ex - sx) * t.bridgeH.progress, cy);
                }
                if (t.bridgeV.item != PacketType::None) {
                    Dir outD = oppositeDir(t.bridgeV.fromDir);
                    float cx = (x + 0.5f) * TILE_SIZE;
                    float cy = (y + 0.5f) * TILE_SIZE;
                    float sy = cy + dirDy(t.bridgeV.fromDir) * 16.0f;
                    float ey = cy + dirDy(outD) * 16.0f;
                    drawPacketSprite(t.bridgeV.item, cx, sy + (ey - sy) * t.bridgeV.progress);
                }
            }
        }
    }

    for (int y = 0; y < w.height; ++y) {
        for (int x = 0; x < w.width; ++x) {
            const Tile& t = w.at(x, y);
            if (t.type == BuildingType::None || isBeltLike(t.type) || t.type == BuildingType::Bridge) continue;

            const BuildingMeta& bm = buildingMeta(t.type);
            int frameIdx = t.activeThisTick ? animFrame : 0;
            Texture2D tex = sprites.building[static_cast<size_t>(t.type)][frameIdx];
            float rot = bm.rotatable ? static_cast<float>(t.dir) * 90.0f : 0.0f;
            Rectangle dst = {(x + 0.5f) * TILE_SIZE, (y + 0.5f) * TILE_SIZE, 32.0f, 32.0f};

            Color tint = WHITE;
            if (bm.powerKw > 0 && w.powerRatio < 0.99f) {
                tint = ColorAlpha(WHITE, 0.55f);
            }
            DrawTexturePro(tex, src, dst, {16.0f, 16.0f}, rot, tint);

            if (t.craftProgress > 0.01f) {
                Rectangle pb = {x * TILE_SIZE + 5.0f, y * TILE_SIZE + 27.0f, 22.0f, 2.0f};
                drawProgressLine(pb, t.craftProgress, theme::accent);
            }

            if (t.outputItem != PacketType::None) {
                drawPacketSprite(t.outputItem,
                                 (x + 0.5f) * TILE_SIZE + dirDx(t.dir) * 11.0f,
                                 (y + 0.5f) * TILE_SIZE + dirDy(t.dir) * 11.0f);
            }

            if (t.temperature > 75.0f) {
                DrawRectangle(x * TILE_SIZE + 24, y * TILE_SIZE + 4, 4, 4, theme::danger);
            }
        }
    }

    if (showInteractive) {
        if (!isFreeplay) {
            const LevelDef& lvl = currentLevel();
            if (tutorialIdx < lvl.tutorial.size()) {
                const TutorialStep& step = lvl.tutorial[tutorialIdx];
                if (step.area.width > 0.0f && step.area.height > 0.0f) {
                    Rectangle r = {
                        step.area.x * TILE_SIZE,
                        step.area.y * TILE_SIZE,
                        step.area.width * TILE_SIZE,
                        step.area.height * TILE_SIZE
                    };
                    DrawRectangleRec(r, ColorAlpha(theme::accent, 0.12f));
                    DrawRectangleLinesEx(r, 2.0f, theme::accent);
                }
            }
        }

        Vector2 mouse = GetMousePosition();
        if (!isMouseOverHud(mouse)) {
            Vector2 wm = GetScreenToWorld2D(mouse, camera);
            int hx = static_cast<int>(std::floor(wm.x / TILE_SIZE));
            int hy = static_cast<int>(std::floor(wm.y / TILE_SIZE));
            drawGhostPreview(hx, hy);
        }
    }

    for (const auto& p : w.popups) {
        float alpha = std::clamp(p.life / p.maxLife, 0.0f, 1.0f);
        drawText(fonts.mono13, p.text, p.x - 14.0f, p.y, ColorAlpha(p.color, alpha));
    }

    DrawRectangleLinesEx({0.0f, 0.0f, static_cast<float>(w.width * TILE_SIZE), static_cast<float>(w.height * TILE_SIZE)},
                         1.0f, theme::hairline);
}

void Game::render() {
    BeginDrawing();
    ClearBackground(theme::bg0);

    switch (screen) {
        case Screen::MainMenu:
            drawMainMenu();
            break;
        case Screen::LevelSelect:
            drawLevelSelect();
            break;
        case Screen::Briefing:
            drawBriefing();
            break;
        case Screen::Debrief:
            drawDebrief();
            break;
        case Screen::Ending:
            drawEnding();
            break;
        case Screen::Playing: {
            BeginMode2D(camera);
            drawWorldTiles(world, true);
            EndMode2D();

            Vector2 wm = GetScreenToWorld2D(GetMousePosition(), camera);
            int hx = static_cast<int>(std::floor(wm.x / TILE_SIZE));
            int hy = static_cast<int>(std::floor(wm.y / TILE_SIZE));

            drawTopHud();
            drawObjectivesCard();
            if (!isMouseOverHud(GetMousePosition())) {
                drawInspectorCard(hx, hy);
            }
            drawLiveChat();
            drawBottomHotbar();
            drawToast();
            if (showSettings) {
                drawSettingsModal();
            } else if (paused) {
                drawPauseModal();
            } else if (isFreeplay && freeplay.pickingContract) {
                drawContractModal();
            }
            break;
        }
    }

    EndDrawing();
    applyPendingUiAction();
}

}
