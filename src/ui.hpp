#pragma once
#include "theme_manager.hpp"
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <string>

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

private:
    ThemeManager* m_mgr = nullptr;
    SDL_Window* m_window = nullptr;
    SDL_Renderer* m_renderer = nullptr;
    SDL_GameController* m_pad = nullptr;

    TTF_Font* m_fontTitle = nullptr;
    TTF_Font* m_fontHeading = nullptr;
    TTF_Font* m_fontBody = nullptr;
    TTF_Font* m_fontCaption = nullptr;

    SDL_Texture* m_bgTex = nullptr;
    SDL_Texture* m_iconTex = nullptr;
    SDL_Texture* m_miiFakerTex = nullptr;
    SDL_Texture* m_miiAveryTex = nullptr;

    // Cached theme preview texture
    SDL_Texture* m_previewTex = nullptr;
    std::string m_previewLoadedPath;

    bool m_running = true;
    bool m_showWelcome = true;
    AppTab m_tab = AppTab::Store;

    int m_storeIdx = 0;
    int m_storeScroll = 0;
    int m_instIdx = 0;
    int m_instScroll = 0;

    std::string m_toastMsg;
    Uint32 m_toastUntil = 0;
    bool m_toastError = false;

    // Progress overlay state
    bool m_installing = false;
    int m_progDone = 0;
    int m_progTotal = 1;
    std::string m_progMsg;

    void handleEvents();
    void handleActionA();
    void handleActionX();
    void handleTouch(int x, int y);
    void moveSelection(int delta);
    void switchTab(AppTab t);

    void render();
    void renderHeader();
    void renderBrowser(const std::vector<ThemeEntry>& list, int& idx, int& scroll, bool isStore);
    void renderCreditsView(bool isModal);
    void renderProgressOverlay();
    void renderToast();
    void renderFooter();

    void drawText(TTF_Font* font, const std::string& text, int x, int y, SDL_Color col, int maxW = 0, bool centerX = false);
    void drawGlassCard(int x, int y, int w, int h, int rad, SDL_Color fill, SDL_Color border);
    void drawPill(int x, int y, int w, int h, SDL_Color fill, SDL_Color border);
    void updatePreviewTexture(const std::string& path);
    void showToast(const std::string& msg, bool isError = false);
};
