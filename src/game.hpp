#pragma once

#include <string>
#include <vector>
#include <raylib.h>
#include "chat.hpp"
#include "font_ui.hpp"
#include "freeplay.hpp"
#include "levels.hpp"
#include "progress.hpp"
#include "settings.hpp"
#include "sprites.hpp"
#include "updater.hpp"
#include "world.hpp"

namespace df {

enum class Screen {
    MainMenu,
    LevelSelect,
    Briefing,
    Playing,
    Debrief,
    Ending
};

class Game {
public:
    Screen screen = Screen::MainMenu;
    bool paused = false;
    bool showSettings = false;
    bool draggingVolume = false;
    bool shouldQuit = false;
    bool persistProgress = true;

    World world;
    World menuWorld;
    CampaignProgress progress;
    GameSettings settings;
    Fonts fonts;
    SpriteBank sprites;
    SoundBank sounds;
    UpdateChecker updater;

    ChatTranscript transcript;
    LiveChatBox liveChat;

    int currentLevelIdx = 0;
    int selectedLevelIdx = 0;
    bool isFreeplay = false;
    FreeplayState freeplay;
    bool debriefSuccess = true;
    float winDelayTimer = -1.0f;
    float winTime = 0.0f;

    size_t tutorialIdx = 0;
    std::vector<bool> firedEvents;
    bool hintedOverheat = false;
    bool hintedPower = false;
    bool hintedPenalty = false;
    bool hintedStalled = false;

    Camera2D camera{};
    Camera2D menuCamera{};
    int zoomIndex = 2;

    static constexpr int MENU_SCENE_COUNT = 4;
    static constexpr float MENU_SCENE_DURATION = 14.0f;
    static constexpr float MENU_FADE_DURATION = 0.6f;

    int menuSceneIdx = 0;
    int menuNextSceneIdx = 0;
    float menuSceneTimer = 0.0f;
    float menuFadeAlpha = 0.0f;
    int menuFadeDir = 0; // 0 — показ, +1 — затухание, -1 — появление
    Vector2 menuBaseTarget{22.5f * TILE_SIZE, 12.0f * TILE_SIZE};

    BuildingType selectedBuilding = BuildingType::None;
    Dir selectedDir = Dir::East;
    bool isDraggingBuild = false;
    bool isDraggingRemove = false;
    int lastDragX = -1;
    int lastDragY = -1;

    bool simPaused = false;
    int simSpeed = 1;

    std::string toastText;
    float toastTimer = 0.0f;

    bool updateRestartDeferred = false;
    bool updateReadyNotified = false;
    float updateRestartTimer = -1.0f;

    float animTimer = 0.0f;
    int animFrame = 0;
    float simAccumulator = 0.0f;

    void init(bool loadSavedProgress = true);
    void shutdown();

    void openBriefing(int levelIdx);
    void startShift(int levelIdx);
    void startFreeplay();
    void enterDebrief(bool success);

    void update(float frameDt);
    void render();

    const LevelDef& currentLevel() const { return allLevels()[static_cast<size_t>(currentLevelIdx)]; }
    std::vector<BuildingType> getHotbarBuildings() const;
    void showToast(const std::string& msg);
    void restartIntoUpdate();
    static std::string formatTime(float seconds);
    static const char* appVersion();

    void setupDemoShift1();
    void setupDemoShift5();

private:
    static constexpr float TOP_BAR_H = 48.0f;
    static constexpr float HOTBAR_H = 88.0f;

    enum class UiAction {
        None,
        OpenBriefing,
        StartShift,
        StartFreeplay,
        PickContract,
        GoScreen,
        SetPaused,
        OpenSettings,
        CloseSettings,
        SetTextScale,
        Quit
    };
    UiAction pendingAction = UiAction::None;
    int pendingActionInt = 0;
    Screen pendingActionScreen = Screen::MainMenu;

    void queueAction(UiAction act, int arg = 0);
    void queueScreen(Screen scr);
    void applyPendingUiAction();

    void loadMenuScene(int sceneIdx);
    static const char* menuSceneTitle(int sceneIdx);
    void fitCameraToWorld();

    Rectangle getObjectivesRect() const;
    Rectangle getLiveChatRect() const;
    bool isMouseOverHud(Vector2 mouse) const;
    void handlePlayingCamera(float dt, bool uiCaptures);
    void handlePlayingHotkeys();
    void handlePlayingBuild(bool uiCaptures);
    void updateTutorialAndEvents();

    void drawWorldTiles(const World& w, bool showInteractive);
    void drawPacketSprite(PacketType pkt, float worldX, float worldY);
    void drawGhostPreview(int hx, int hy);

    void drawTopHud();
    void drawObjectivesCard();
    void drawInspectorCard(int hx, int hy);
    void drawBottomHotbar();
    void drawLiveChat();
    void drawToast();

    void updateMainMenu(float dt);
    void updateLevelSelect(float dt);
    void updateBriefing(float dt);
    void updateDebrief(float dt);
    void updateEnding(float dt);

    void drawMainMenu();
    void drawLevelSelect();
    void drawBriefing();
    void drawDebrief();
    void drawPauseModal();
    void drawSettingsModal();
    void drawContractModal();
    void drawEnding();
};

}
