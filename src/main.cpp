#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>
#include <raylib.h>

#include "freeplay.hpp"
#include "game.hpp"
#include "levels.hpp"
#include "progress.hpp"
#include "settings.hpp"
#include "updater.hpp"
#include "win_console.hpp"
#include "world.hpp"

namespace {

int runHeadlessSelfTest() {
    using namespace df;
    std::cout << "[SelfTest] Starting campaign & simulation checks...\n";

    // Проверка геометрии и настроек всех 8 смен
    const auto& levels = allLevels();
    if (levels.size() != 8) {
        std::cerr << "[SelfTest] FAIL: Expected 8 levels, got " << levels.size() << "\n";
        return 1;
    }

    for (const auto& lvl : levels) {
        if (lvl.width != 28 || lvl.height != 18) {
            std::cerr << "[SelfTest] FAIL: Shift " << lvl.number << " bad size\n";
            return 1;
        }
        if (lvl.prods.empty()) {
            std::cerr << "[SelfTest] FAIL: Shift " << lvl.number << " missing Prod\n";
            return 1;
        }
        if (lvl.isp.empty() && lvl.archive.empty()) {
            std::cerr << "[SelfTest] FAIL: Shift " << lvl.number << " missing source\n";
            return 1;
        }

        World w;
        loadLevel(w, lvl);

        for (int x = 0; x < w.width; ++x) {
            if (w.at(x, 0).ground != TileGround::Wall || w.at(x, w.height - 1).ground != TileGround::Wall) {
                std::cerr << "[SelfTest] FAIL: Shift " << lvl.number << " perimeter wall gap X\n";
                return 1;
            }
        }
        for (int y = 0; y < w.height; ++y) {
            if (w.at(0, y).ground != TileGround::Wall || w.at(w.width - 1, y).ground != TileGround::Wall) {
                std::cerr << "[SelfTest] FAIL: Shift " << lvl.number << " perimeter wall gap Y\n";
                return 1;
            }
        }

        for (const auto& step : lvl.tutorial) {
            if (step.area.width > 0 && step.area.height > 0) {
                int x0 = static_cast<int>(step.area.x);
                int y0 = static_cast<int>(step.area.y);
                int x1 = x0 + static_cast<int>(step.area.width) - 1;
                int y1 = y0 + static_cast<int>(step.area.height) - 1;
                if (!w.inBounds(x0, y0) || !w.inBounds(x1, y1)) {
                    std::cerr << "[SelfTest] FAIL: Shift " << lvl.number << " tutorial area out of bounds\n";
                    return 1;
                }
                if (step.cond == StepCond::PlacedAt) {
                    TileGround g = w.at(x0, y0).ground;
                    if (g != TileGround::IspNode && g != TileGround::ArchiveNode) {
                        std::cerr << "[SelfTest] FAIL: Shift " << lvl.number << " PlacedAt not on ISP/Archive\n";
                        return 1;
                    }
                }
            }
        }
    }

    // Скриптовое прохождение смен 1 и 2
    {
        World w;
        const LevelDef& s1 = levels[0];
        loadLevel(w, s1);
        bool ok = true;
        ok &= w.placeBuilding(8, 4, BuildingType::PowerUnit, Dir::North);
        ok &= w.placeBuilding(5, 8, BuildingType::Ingress, Dir::East);
        for (int x = 6; x <= 19; ++x) {
            ok &= w.placeBuilding(x, 8, BuildingType::Cable, Dir::East);
        }
        if (!ok) {
            std::cerr << "[SelfTest] FAIL: Shift 1 placement failed (money=" << w.money << ")\n";
            return 1;
        }
        for (int i = 0; i < 30 * 60; ++i) {
            w.step(1.0f / 60.0f);
        }
        std::cout << "[SelfTest] Shift 1 RAW=" << w.delivered[static_cast<size_t>(PacketType::Raw)]
                  << " spent=$" << w.spent << " left=$" << w.money << "\n";
        if (!evaluateObjectives(w, s1)) {
            std::cerr << "[SelfTest] FAIL: Shift 1 objectives not met in 30s\n";
            return 1;
        }
    }

    {
        World w;
        const LevelDef& s2 = levels[1];
        loadLevel(w, s2);
        bool ok = true;
        ok &= w.placeBuilding(8, 4, BuildingType::PowerUnit, Dir::North);
        ok &= w.placeBuilding(5, 8, BuildingType::Ingress, Dir::East);
        for (int x = 6; x <= 9; ++x) ok &= w.placeBuilding(x, 8, BuildingType::Cable, Dir::East);
        ok &= w.placeBuilding(10, 8, BuildingType::Firewall, Dir::East);
        for (int x = 11; x <= 21; ++x) ok &= w.placeBuilding(x, 8, BuildingType::Cable, Dir::East);
        if (!ok) {
            std::cerr << "[SelfTest] FAIL: Shift 2 placement failed (money=" << w.money << ")\n";
            return 1;
        }
        for (int i = 0; i < 60 * 60; ++i) {
            w.step(1.0f / 60.0f);
        }
        std::cout << "[SelfTest] Shift 2 HTTP=" << w.delivered[static_cast<size_t>(PacketType::Http)]
                  << " blocked=" << w.ddosBlocked << " penalties=" << w.ddosPenalties << "\n";
        if (!evaluateObjectives(w, s2) || isLevelFailed(w, s2)) {
            std::cerr << "[SelfTest] FAIL: Shift 2 objectives not met in 60s\n";
            return 1;
        }
    }

    // Полный пайплайн: Firewall, Parser, Splitter+Lab, Bridge, AiCluster, Cooler
    {
        World w;
        w.resetEmpty(40, 40);
        w.allowAllBuildings();
        w.money = 5000;
        w.ddosEvery = 4;
        w.at(10, 15).ground = TileGround::IspNode;

        bool ok = true;
        ok &= w.placeBuilding(9, 13, BuildingType::PowerUnit, Dir::North);
        ok &= w.placeBuilding(11, 13, BuildingType::PowerUnit, Dir::North);
        ok &= w.placeBuilding(10, 15, BuildingType::Ingress, Dir::East);
        ok &= w.placeBuilding(11, 15, BuildingType::Cable, Dir::East);
        ok &= w.placeBuilding(12, 15, BuildingType::Firewall, Dir::East);
        ok &= w.placeBuilding(13, 15, BuildingType::Cable, Dir::East);
        ok &= w.placeBuilding(14, 15, BuildingType::Parser, Dir::East);
        ok &= w.placeBuilding(15, 15, BuildingType::Splitter, Dir::East);
        ok &= w.placeBuilding(15, 14, BuildingType::ResearchLab, Dir::North);
        ok &= w.placeBuilding(16, 15, BuildingType::Bridge, Dir::East);
        ok &= w.placeBuilding(17, 15, BuildingType::ProdGateway, Dir::North);

        ok &= w.placeBuilding(25, 25, BuildingType::AiCluster, Dir::East);
        ok &= w.placeBuilding(26, 25, BuildingType::ProdGateway, Dir::North);
        ok &= w.placeBuilding(25, 24, BuildingType::Cooler, Dir::North);
        Tile& aiTile = w.at(25, 25);
        aiTile.temperature = 86.0f;
        aiTile.inBuf[static_cast<size_t>(PacketType::Sql)] = 3;
        aiTile.inBuf[static_cast<size_t>(PacketType::Auth)] = 3;

        // Проверка Crypto: принимает только HTTP (не JSON) и выпускает AUTH
        w.at(10, 22).ground = TileGround::IspNode;
        w.at(10, 25).ground = TileGround::ArchiveNode;
        ok &= w.placeBuilding(10, 22, BuildingType::Ingress, Dir::East);
        ok &= w.placeBuilding(11, 22, BuildingType::Firewall, Dir::East);
        ok &= w.placeBuilding(12, 22, BuildingType::Crypto, Dir::East);
        ok &= w.placeBuilding(13, 22, BuildingType::ProdGateway, Dir::North);
        ok &= w.placeBuilding(10, 25, BuildingType::Ingress, Dir::East);
        ok &= w.placeBuilding(11, 25, BuildingType::Crypto, Dir::East);
        ok &= w.placeBuilding(12, 25, BuildingType::ProdGateway, Dir::North);
        ok &= w.placeBuilding(12, 20, BuildingType::PowerUnit, Dir::North);

        if (!ok) {
            std::cerr << "[SelfTest] FAIL: Sandbox pipeline placement failed\n";
            return 1;
        }

        for (int i = 0; i < 45 * 60; ++i) {
            w.step(1.0f / 60.0f);
        }

        if (w.ddosBlocked < 3 || w.researchPoints < 5 ||
            w.delivered[static_cast<size_t>(PacketType::Json)] < 4 ||
            w.delivered[static_cast<size_t>(PacketType::Auth)] < 4 ||
            w.at(11, 25).inBuf[static_cast<size_t>(PacketType::Json)] != 0 ||
            w.delivered[static_cast<size_t>(PacketType::Ai)] < 2 ||
            aiTile.temperature >= 65.0f) {
            std::cerr << "[SelfTest] FAIL: Pipeline metrics invalid (blocked=" << w.ddosBlocked
                      << " rp=" << w.researchPoints
                      << " json=" << w.delivered[static_cast<size_t>(PacketType::Json)]
                      << " auth=" << w.delivered[static_cast<size_t>(PacketType::Auth)]
                      << " ai=" << w.delivered[static_cast<size_t>(PacketType::Ai)]
                      << " aiTemp=" << aiTile.temperature << ")\n";
            return 1;
        }
    }

    // Сохранение и загрузка прогресса
    {
        const std::string tmpPath = "selftest_progress.tmp";
        CampaignProgress p1;
        p1.reset();
        p1.recordWin(1, 42.5f);
        p1.recordWin(2, 95.2f);
        p1.recordFreeplay(4);
        if (!p1.save(tmpPath)) {
            std::cerr << "[SelfTest] FAIL: progress save failed\n";
            return 1;
        }
        CampaignProgress p2;
        p2.reset();
        if (!p2.load(tmpPath)) {
            std::cerr << "[SelfTest] FAIL: progress load failed\n";
            return 1;
        }
        std::remove(tmpPath.c_str());
        if (p2.unlocked != 3 || !p2.completed[0] || !p2.completed[1] || p2.completed[2] ||
            p2.bestFreeplayContracts != 4) {
            std::cerr << "[SelfTest] FAIL: progress roundtrip mismatch\n";
            return 1;
        }

        // Атомарность загрузки при усечённом файле
        const std::string badPath = "selftest_progress_bad.tmp";
        {
            std::ofstream bad(badPath, std::ios::trunc);
            bad << "DATAFLOW_PROGRESS_V1\n5\n1 1 1\n";
        }
        bool badOk = p2.load(badPath);
        std::remove(badPath.c_str());
        if (badOk || p2.unlocked != 3 || p2.completed[2]) {
            std::cerr << "[SelfTest] FAIL: truncated progress corrupted state\n";
            return 1;
        }
    }

    // Сохранение и загрузка настроек
    {
        const std::string tmpSet = "selftest_settings.tmp";
        GameSettings s1;
        s1.volume = 0.45f;
        s1.muted = true;
        s1.displayMode = DisplayMode::Borderless;
        s1.textScale = TextScale::Large;
        if (!s1.save(tmpSet)) {
            std::cerr << "[SelfTest] FAIL: settings save failed\n";
            return 1;
        }
        GameSettings s2;
        if (!s2.load(tmpSet)) {
            std::cerr << "[SelfTest] FAIL: settings load failed\n";
            return 1;
        }
        std::remove(tmpSet.c_str());
        if (s2.muted != true || s2.displayMode != DisplayMode::Borderless ||
            s2.textScale != TextScale::Large ||
            s2.volume < 0.44f || s2.volume > 0.46f) {
            std::cerr << "[SelfTest] FAIL: settings roundtrip mismatch\n";
            return 1;
        }
    }

    // Проверка свободного режима: SLA-контракты, апгрейды и живые инциденты
    {
        World w;
        FreeplayState fp;
        fp.init(w, 0x12345u);
        if (w.width != 34 || w.height != 22 || !fp.pickingContract) {
            std::cerr << "[SelfTest] FAIL: freeplay init state invalid\n";
            return 1;
        }
        fp.pickContract(w, 0);
        if (fp.pickingContract || fp.activeContract.target1 <= 0) {
            std::cerr << "[SelfTest] FAIL: freeplay contract pick failed\n";
            return 1;
        }
        // Доводим первый контракт до выполнения
        int moneyBefore = w.money;
        w.delivered[static_cast<size_t>(fp.activeContract.packet1)] += fp.activeContract.target1;
        auto res = fp.update(w, 0.5f);
        if (!res.contractCompleted || fp.contractsDone != 1 || !fp.pickingContract ||
            w.money <= moneyBefore) {
            std::cerr << "[SelfTest] FAIL: freeplay contract completion failed\n";
            return 1;
        }
        // Проверяем срабатывание и завершение инцидента
        fp.pickContract(w, 0);
        fp.nextIncidentCooldown = 0.1f;
        auto rWarn = fp.update(w, 0.2f);
        if (!fp.incidentWarning || fp.incidentKind == IncidentKind::None || !rWarn.hasChat) {
            std::cerr << "[SelfTest] FAIL: freeplay incident warning failed\n";
            return 1;
        }
        fp.update(w, 12.5f);
        if (fp.incidentWarning || fp.incidentKind == IncidentKind::None) {
            std::cerr << "[SelfTest] FAIL: freeplay incident activation failed\n";
            return 1;
        }
        fp.update(w, 35.0f);
        if (fp.incidentKind != IncidentKind::None) {
            std::cerr << "[SelfTest] FAIL: freeplay incident cleanup failed\n";
            return 1;
        }
    }

    // Проверка сравнения версий и парсинга ассета для автообновления
    if (!isNewerVersion("v1.1.0", "1.0.0") ||
        !isNewerVersion("1.0.1", "1.0.0") ||
        !isNewerVersion("v2.0.0", "1.9.9") ||
        isNewerVersion("v1.0.0", "1.0.0") ||
        isNewerVersion("v0.9.9", "1.0.0")) {
        std::cerr << "[SelfTest] FAIL: semver comparison mismatch\n";
        return 1;
    }

    {
        const std::string sampleRelease =
            R"({"tag_name":"v1.2.1","assets":[)"
            R"({"name":"DataFlowFactory-Setup-v1.2.1.exe","uploader":{"id":1},"size":2545391,"browser_download_url":"https://github.com/skaywhay/DataFlowFactory/releases/download/v1.2.1/DataFlowFactory-Setup-v1.2.1.exe"},)"
            R"({"name":"DataFlowFactory-v1.2.1-win64-portable.zip","uploader":{"id":1},"size":623316,"browser_download_url":"https://github.com/skaywhay/DataFlowFactory/releases/download/v1.2.1/DataFlowFactory-v1.2.1-win64-portable.zip"}]})";
        std::string zipUrl;
        uint64_t zipSize = 0;
        if (!findPortableZipAsset(sampleRelease, zipUrl, zipSize) ||
            zipSize != 623316ULL ||
            zipUrl.find("DataFlowFactory-v1.2.1-win64-portable.zip") == std::string::npos) {
            std::cerr << "[SelfTest] FAIL: findPortableZipAsset mismatch\n";
            return 1;
        }
        if (formatBytes(512).find("512") == std::string::npos ||
            formatBytes(2048).find("КБ") == std::string::npos ||
            formatBytes(2ULL * 1024 * 1024).find("МБ") == std::string::npos ||
            formatSpeed(500.0).find("Б/с") == std::string::npos ||
            formatSpeed(4096.0).find("КБ/с") == std::string::npos ||
            formatSpeed(2.0 * 1024.0 * 1024.0).find("МБ/с") == std::string::npos) {
            std::cerr << "[SelfTest] FAIL: formatBytes/formatSpeed mismatch\n";
            return 1;
        }
    }

    std::cout << "SELF_TEST_PASSED\n";
    return 0;
}

}

int main(int argc, char** argv) {
    bool smokeGui = false;
    std::string shotMode;
    std::string shotPath;

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--self-test") == 0) {
            df::attachParentConsole();
            return runHeadlessSelfTest();
        }
        if (std::strcmp(argv[i], "--smoke-gui") == 0) {
            df::attachParentConsole();
            smokeGui = true;
        }
        if (std::strcmp(argv[i], "--shot") == 0 && i + 2 < argc) {
            shotMode = argv[i + 1];
            shotPath = argv[i + 2];
            i += 2;
        }
    }

    if (!smokeGui && shotMode.empty()) {
        df::cleanupOldUpdateBinary();
    }

    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
    InitWindow(1440, 900, "DATAFLOW");
    SetWindowMinSize(1100, 700);
    SetExitKey(KEY_NULL);
    SetTargetFPS(60);

    InitAudioDevice();

    df::Game game;
    bool loadProgress = shotMode.empty() && !smokeGui;
    game.init(loadProgress);

    if (smokeGui) {
        auto runFrames = [&](int n) {
            for (int f = 0; f < n && !WindowShouldClose(); ++f) {
                game.update(1.0f / 60.0f);
                game.render();
            }
        };

        game.screen = df::Screen::MainMenu;
        runFrames(10);

        game.screen = df::Screen::LevelSelect;
        runFrames(10);

        game.openBriefing(0);
        runFrames(10);

        game.startShift(0);
        runFrames(10);

        game.enterDebrief(true);
        runFrames(10);

        game.screen = df::Screen::Ending;
        runFrames(10);

        bool fontOk = game.fonts.ui15.glyphCount > 200 && game.fonts.mono13.glyphCount > 200;
        bool texOk = game.sprites.floorTiles[0].id != 0 &&
                     game.sprites.portraitPalych.id != 0 &&
                     game.sprites.portraitRoy.id != 0;

        game.shutdown();
        if (IsAudioDeviceReady()) CloseAudioDevice();
        CloseWindow();

        if (!fontOk || !texOk) {
            std::cerr << "SMOKE_GUI_FAILED fontOk=" << fontOk << " texOk=" << texOk << "\n";
            return 1;
        }
        std::cout << "SMOKE_GUI_PASSED\n";
        return 0;
    }

    if (!shotMode.empty()) {
        game.progress.reset();
        game.progress.recordWin(1, 142.0f);
        game.progress.recordWin(2, 218.0f);
        game.selectedLevelIdx = 2;

        if (shotMode == "menu") {
            game.screen = df::Screen::MainMenu;
        } else if (shotMode == "settings") {
            game.screen = df::Screen::MainMenu;
            game.showSettings = true;
        } else if (shotMode == "select") {
            game.screen = df::Screen::LevelSelect;
        } else if (shotMode == "briefing") {
            game.openBriefing(6); // в 7-й смене есть портреты и Палыча, и «Роя»
            game.transcript.revealAll();
        } else if (shotMode == "play1") {
            game.setupDemoShift1();
        } else if (shotMode == "play5") {
            game.setupDemoShift5();
        } else if (shotMode == "debrief") {
            game.startShift(1);
            game.world.simTime = 164.0f;
            game.world.totalDelivered = 25;
            game.world.ddosBlocked = 11;
            game.world.ddosPenalties = 1;
            game.world.spent = 215;
            game.debriefSuccess = true;
            game.transcript.setLines(game.currentLevel().debrief);
            game.transcript.revealAll();
            game.screen = df::Screen::Debrief;
        }

        for (int f = 0; f < 60 && !WindowShouldClose(); ++f) {
            game.update(1.0f / 60.0f);
            game.render();
        }

        Image img = LoadImageFromScreen();
        bool exported = ExportImage(img, shotPath.c_str());
        UnloadImage(img);

        game.shutdown();
        if (IsAudioDeviceReady()) CloseAudioDevice();
        CloseWindow();
        return exported ? 0 : 1;
    }

    while (!WindowShouldClose() && !game.shouldQuit) {
        if (IsWindowMinimized() || GetScreenWidth() <= 0 || GetScreenHeight() <= 0) {
            BeginDrawing();
            EndDrawing();
            continue;
        }
        game.update(GetFrameTime());
        game.render();
    }

    game.shutdown();
    if (IsAudioDeviceReady()) {
        CloseAudioDevice();
    }
    CloseWindow();
    return 0;
}
