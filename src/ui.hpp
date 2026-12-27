#pragma once
#include "theme_manager.hpp"
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <string>
#include <unordered_map>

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

class ThemeirUI {
public:
    bool init(ThemeManager* mgr);
    void run();
    void shutdown();
    const std::string& lastError() const { return m_lastError; }

private:
    ThemeManager* m_mgr = nullptr;
    SDL_Window* m_window = nullptr;
    SDL_Renderer* m_renderer = nullptr;
    SDL_GameController* m_pad = nullptr;
    SDL_Joystick* m_joy = nullptr;

    TTF_Font* m_fontTitle = nullptr;
    TTF_Font* m_fontHeading = nullptr;
    TTF_Font* m_fontBody = nullptr;
    TTF_Font* m_fontCaption = nullptr;

    SDL_Texture* m_bgTex = nullptr;
    SDL_Texture* m_iconTex = nullptr;
    SDL_Texture* m_miiFakerTex = nullptr;
    SDL_Texture* m_miiAveryTex = nullptr;
    SDL_Texture* m_deepmindTex = nullptr;
    SDL_Texture* m_openbotTex = nullptr;

    // Texture caches for 60 FPS rendering on Wii U
    std::unordered_map<std::string, SDL_Texture*> m_thumbCache;
    std::unordered_map<std::string, CachedText> m_textCache;
    std::unordered_map<std::string, SDL_Texture*> m_roundCache;

    bool m_running = true;
    bool m_showWelcome = true;
    bool m_showDetail = false;
    AppTab m_tab = AppTab::Store;

    int m_storeIdx = 0;
    int m_storeScrollRow = 0;
    int m_instIdx = 0;
    int m_instScrollRow = 0;

    std::string m_toastMsg;
    std::string m_lastError;
    Uint32 m_toastUntil = 0;
    bool m_toastError = false;

    bool m_installing = false;
    int m_progDone = 0;
    int m_progTotal = 1;
    std::string m_progMsg;

    void handleEvents();
    void handleActionA();
    void handleActionB();
    void handleActionX();
    void handleTouch(int x, int y);
    void moveGridSelection(int dCol, int dRow);
    void switchTab(AppTab t);

    void render();
    void renderSidebar();
    void renderCardGrid(const std::vector<ThemeEntry>& list, int& idx, int& scrollRow, bool isStore);
    void renderDetailModal(const ThemeEntry& cur, bool isStore);
    void renderCreditsView(bool isModal);
    void renderProgressOverlay();
    void renderToast();

    SDL_Texture* getThumbTexture(const std::string& path);
    void drawText(TTF_Font* font, const std::string& text, int x, int y, SDL_Color col, int maxW = 0, bool centerX = false, bool cache = true);
    void drawTextUncached(TTF_Font* font, const std::string& text, int x, int y, SDL_Color col, int maxW = 0, bool centerX = false);
    void drawGlassCard(int x, int y, int w, int h, int rad, SDL_Color fill, SDL_Color border);
    void drawPill(int x, int y, int w, int h, SDL_Color fill, SDL_Color border);
    SDL_Texture* getRoundedTexture(int w, int h, int rad, SDL_Color fill, SDL_Color border);
    void clearRoundCache();
    void showToast(const std::string& msg, bool isError = false);
    void clearThumbCache();
};
