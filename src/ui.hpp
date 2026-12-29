#pragma once
#include "theme_manager.hpp"
#include "audio.hpp"
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <string>
#include <unordered_map>
#include <vector>

struct CachedText {
    SDL_Texture* tex = nullptr;
    int w = 0;
    int h = 0;
};

enum class AppTab {
    Store = 0,
    Installed = 1,
    Credits = 2
};

class LoaderThemesUI {
public:
    bool init(ThemeManager* mgr);
    void run();
    void shutdown();
    const std::string& lastError() const { return m_lastError; }

private:
    ThemeManager* m_mgr = nullptr;
    AudioEngine m_audio;
    SDL_Window* m_window = nullptr;
    SDL_Renderer* m_renderer = nullptr;
    SDL_GameController* m_pad = nullptr;
    SDL_Joystick* m_joy = nullptr;

    TTF_Font* m_fontTitle = nullptr;
    TTF_Font* m_fontHeading = nullptr;
    TTF_Font* m_fontBody = nullptr;
    TTF_Font* m_fontCaption = nullptr;

    SDL_Texture* m_iconTex = nullptr;
    SDL_Texture* m_miiFakerTex = nullptr;
    SDL_Texture* m_miiAveryTex = nullptr;
    SDL_Texture* m_deepmindTex = nullptr;
    SDL_Texture* m_openbotTex = nullptr;
    SDL_Texture* m_cursorTex = nullptr;

    // Bounded texture cache for 60 FPS rendering on Wii U
    std::unordered_map<std::string, SDL_Texture*> m_thumbCache;
    std::vector<std::string> m_thumbOrder;
    std::unordered_map<std::string, CachedText> m_textCache;

    bool m_running = true;
    bool m_showWelcome = true;
    AppTab m_tab = AppTab::Store;

    int m_storeIdx = 0;
    int m_storeScroll = 0;
    int m_instIdx = 0;
    int m_instScroll = 0;

    std::string m_toastMsg;
    std::string m_lastError;
    Uint32 m_toastUntil = 0;
    Uint32 m_lastScrollTick = 0;
    bool m_toastError = false;

    std::string m_audioDir;
    bool m_audioClipsLoaded = false;
    bool m_firstFrameDone = false;

    bool m_installing = false;
    int m_progDone = 0;
    int m_progTotal = 1;
    std::string m_progMsg;

    // Wii Remote IR Pointer state
    bool m_ptrVisible = false;
    int m_ptrX = 640;
    int m_ptrY = 360;
    Uint32 m_ptrLastSeen = 0;

    void handleEvents();
    void handleActionA();
    void handleActionB();
    void handleActionX();
    void handleTouch(int x, int y);
    void moveListSelection(int delta);
    void switchTab(AppTab t);

    void render();
    void renderTopBar();
    void renderTwoPane(const std::vector<ThemeEntry>& list, int& idx, int& scroll, bool isStore);
    void renderCreditsView(bool isModal);
    void renderProgressOverlay();
    void renderToast();
    void renderPointer();
    bool handlePointerClick(int x, int y);

    SDL_Texture* getThumbTexture(const std::string& path);
    void clearThumbCache();
    void drawText(TTF_Font* font, const std::string& text, int x, int y, SDL_Color col, int maxW = 0, bool centerX = false, bool cache = true);
    void drawTextUncached(TTF_Font* font, const std::string& text, int x, int y, SDL_Color col, int maxW = 0, bool centerX = false);
    void drawSharpBox(int x, int y, int w, int h, SDL_Color fill, SDL_Color border);
    void showToast(const std::string& msg, bool isError = false);
};
