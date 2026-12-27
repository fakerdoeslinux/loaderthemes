#include "ui.hpp"
#include <SDL2/SDL_image.h>
#include <algorithm>
#include <cstdio>
#ifdef __WIIU__
#include <vpad/input.h>
#endif

static const int SCREEN_W = 1280;
static const int SCREEN_H = 720;

// Apple TV / Switch-style Showcase + Google Material Dark (#202124 / #292A2D) + Google Blue (#4285F4)
static const SDL_Color COL_BG          = { 32,  33,  36, 255 }; // #202124
static const SDL_Color COL_TOPBAR      = { 23,  24,  27, 255 }; // #17181B
static const SDL_Color COL_SURFACE     = { 41,  42,  45, 255 }; // #292A2D
static const SDL_Color COL_SURFACE_HI  = { 54,  56,  60, 255 }; // #36383C
static const SDL_Color COL_BORDER      = { 232, 234, 237, 28 };
static const SDL_Color COL_ACCENT      = { 66,  133, 244, 255 }; // #4285F4 Google Blue
static const SDL_Color COL_ACCENT_HI   = { 138, 180, 248, 255 }; // #8AB4F8
static const SDL_Color COL_EMERALD     = { 52,  168, 83,  255 }; // #34A853
static const SDL_Color COL_TEXT        = { 232, 234, 237, 255 }; // #E8EAED
static const SDL_Color COL_TEXT_MUTED  = { 154, 160, 166, 255 }; // #9AA0A6

static const int SHELF_COLS   = 4;
static const int SHELF_X      = 36;
static const int SHELF_Y      = 482;
static const int CARD_W       = 287;
static const int CARD_H       = 196;
static const int CARD_GAP     = 20;

static void bootLog(const char* msg) {
    FILE* f = fopen("sd:/wiiu/apps/loaderthemes_boot.log", "a");
    if (!f) f = fopen("fs:/vol/external01/wiiu/apps/loaderthemes_boot.log", "a");
    if (f) {
        fprintf(f, "%s\n", msg);
        fflush(f);
        fclose(f);
    }
}

static SDL_Texture* loadTex(SDL_Renderer* r, const std::string& path) {
    SDL_Surface* s = IMG_Load(path.c_str());
    if (!s) return nullptr;
    SDL_Texture* t = SDL_CreateTextureFromSurface(r, s);
    SDL_FreeSurface(s);
    return t;
}

static inline void fillRectRGBA(SDL_Renderer* r, int x, int y, int w, int h, Uint8 R, Uint8 G, Uint8 B, Uint8 A) {
    SDL_SetRenderDrawColor(r, R, G, B, A);
    SDL_Rect rc{ x, y, w, h };
    SDL_RenderFillRect(r, &rc);
}

static inline void strokeRectRGBA(SDL_Renderer* r, int x, int y, int w, int h, Uint8 R, Uint8 G, Uint8 B, Uint8 A) {
    SDL_SetRenderDrawColor(r, R, G, B, A);
    SDL_Rect rc{ x, y, w, h };
    SDL_RenderDrawRect(r, &rc);
}

bool LoaderThemesUI::init(ThemeManager* mgr) {
    m_mgr = mgr;
    m_lastError.clear();
    bootLog("[UI] Starting SDL_Init(SDL_INIT_VIDEO)...");

    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        m_lastError = std::string("SDL_Init(VIDEO) failed: ") + SDL_GetError();
        bootLog(m_lastError.c_str());
        return false;
    }

    if (SDL_InitSubSystem(SDL_INIT_JOYSTICK) != 0) {
        bootLog((std::string("[UI] WARN joystick: ") + SDL_GetError()).c_str());
    }
    if (SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) != 0) {
        bootLog((std::string("[UI] WARN gamecontroller: ") + SDL_GetError()).c_str());
    }

    int imgFlags = IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);
    if ((imgFlags & IMG_INIT_PNG) == 0) {
        bootLog((std::string("[UI] WARN IMG_Init: ") + IMG_GetError()).c_str());
    }
    if (TTF_Init() != 0) {
        bootLog((std::string("[UI] WARN TTF_Init: ") + TTF_GetError()).c_str());
    }

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");

    bootLog("[UI] Creating 1280x720 window...");
    m_window = SDL_CreateWindow("LoaderThemes", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                SCREEN_W, SCREEN_H, 0);
    if (!m_window) {
        m_lastError = std::string("SDL_CreateWindow failed: ") + SDL_GetError();
        bootLog(m_lastError.c_str());
        return false;
    }

    bootLog("[UI] Creating renderer...");
    m_renderer = SDL_CreateRenderer(m_window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!m_renderer) m_renderer = SDL_CreateRenderer(m_window, -1, SDL_RENDERER_ACCELERATED);
    if (!m_renderer) m_renderer = SDL_CreateRenderer(m_window, -1, 0);
    if (!m_renderer) m_renderer = SDL_CreateRenderer(m_window, -1, SDL_RENDERER_SOFTWARE);
    if (!m_renderer) {
        m_lastError = std::string("SDL_CreateRenderer failed: ") + SDL_GetError();
        bootLog(m_lastError.c_str());
        return false;
    }

    SDL_RenderSetLogicalSize(m_renderer, SCREEN_W, SCREEN_H);
    SDL_SetRenderDrawBlendMode(m_renderer, SDL_BLENDMODE_BLEND);

    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        if (!m_pad && SDL_IsGameController(i)) {
            m_pad = SDL_GameControllerOpen(i);
        }
        if (!m_joy) {
            m_joy = SDL_JoystickOpen(i);
        }
    }

    const std::string& cr = m_mgr->contentRoot();
    bootLog((std::string("[UI] contentRoot = ") + cr).c_str());
    m_fontTitle   = TTF_OpenFont((cr + "/fonts/Inter-Bold.ttf").c_str(), 26);
    m_fontHeading = TTF_OpenFont((cr + "/fonts/Inter-SemiBold.ttf").c_str(), 18);
    m_fontBody    = TTF_OpenFont((cr + "/fonts/Inter-Medium.ttf").c_str(), 15);
    m_fontCaption = TTF_OpenFont((cr + "/fonts/Inter-Regular.ttf").c_str(), 13);

    m_iconTex     = loadTex(m_renderer, cr + "/images/app_icon.png");
    m_miiFakerTex = loadTex(m_renderer, cr + "/images/mii_fakerhog.png");
    m_miiAveryTex = loadTex(m_renderer, cr + "/images/mii_avery.png");
    m_deepmindTex = loadTex(m_renderer, cr + "/images/deepmind_logo.png");
    m_openbotTex  = loadTex(m_renderer, cr + "/images/openbot_logo.png");
    bootLog("[UI] Init complete!");

    return true;
}

void LoaderThemesUI::clearThumbCache() {
    for (auto& kv : m_thumbCache) {
        if (kv.second) SDL_DestroyTexture(kv.second);
    }
    m_thumbCache.clear();
    m_thumbOrder.clear();
}

void LoaderThemesUI::shutdown() {
    for (auto& kv : m_textCache) {
        if (kv.second.tex) SDL_DestroyTexture(kv.second.tex);
    }
    m_textCache.clear();
    clearThumbCache();

    if (m_iconTex) SDL_DestroyTexture(m_iconTex);
    if (m_miiFakerTex) SDL_DestroyTexture(m_miiFakerTex);
    if (m_miiAveryTex) SDL_DestroyTexture(m_miiAveryTex);
    if (m_deepmindTex) SDL_DestroyTexture(m_deepmindTex);
    if (m_openbotTex) SDL_DestroyTexture(m_openbotTex);

    if (m_fontTitle) TTF_CloseFont(m_fontTitle);
    if (m_fontHeading) TTF_CloseFont(m_fontHeading);
    if (m_fontBody) TTF_CloseFont(m_fontBody);
    if (m_fontCaption) TTF_CloseFont(m_fontCaption);

    if (m_pad) SDL_GameControllerClose(m_pad);
    if (m_joy) SDL_JoystickClose(m_joy);
    if (m_renderer) SDL_DestroyRenderer(m_renderer);
    if (m_window) SDL_DestroyWindow(m_window);

    TTF_Quit();
    IMG_Quit();
    SDL_Quit();
}

void LoaderThemesUI::run() {
    while (m_running) {
        handleEvents();
        render();
    }
}

void LoaderThemesUI::showToast(const std::string& msg, bool isError) {
    m_toastMsg = msg;
    m_toastError = isError;
    m_toastUntil = SDL_GetTicks() + 3400;
}

void LoaderThemesUI::switchTab(AppTab t) {
    m_tab = t;
    clearThumbCache();
}

SDL_Texture* LoaderThemesUI::getThumbTexture(const std::string& path) {
    if (path.empty()) return nullptr;
    auto it = m_thumbCache.find(path);
    if (it != m_thumbCache.end()) return it->second;

    if (m_thumbOrder.size() >= 24) {
        std::string oldest = m_thumbOrder.front();
        m_thumbOrder.erase(m_thumbOrder.begin());
        auto oit = m_thumbCache.find(oldest);
        if (oit != m_thumbCache.end()) {
            if (oit->second) SDL_DestroyTexture(oit->second);
            m_thumbCache.erase(oit);
        }
    }

    SDL_Texture* tex = loadTex(m_renderer, path);
    m_thumbCache[path] = tex;
    m_thumbOrder.push_back(path);
    return tex;
}

void LoaderThemesUI::moveShelfSelection(int delta) {
    if (m_showWelcome || m_tab == AppTab::Credits) return;
    const auto& list = (m_tab == AppTab::Store) ? m_mgr->catalogThemes() : m_mgr->installedThemes();
    if (list.empty()) return;

    int& idx = (m_tab == AppTab::Store) ? m_storeIdx : m_instIdx;
    int& scroll = (m_tab == AppTab::Store) ? m_storeScroll : m_instScroll;

    idx = std::max(0, std::min((int)list.size() - 1, idx + delta));
    if (idx < scroll) scroll = idx;
    if (idx >= scroll + SHELF_COLS) scroll = idx - SHELF_COLS + 1;
}

void LoaderThemesUI::handleActionA() {
    if (m_showWelcome) {
        m_showWelcome = false;
        return;
    }
    if (m_tab == AppTab::Credits) return;

    const auto& list = (m_tab == AppTab::Store) ? m_mgr->catalogThemes() : m_mgr->installedThemes();
    int idx = (m_tab == AppTab::Store) ? m_storeIdx : m_instIdx;
    if (idx < 0 || idx >= (int)list.size()) return;

    const ThemeEntry t = list[idx];
    if (m_tab == AppTab::Store) {
        m_installing = true;
        std::string err;
        bool ok = m_mgr->installTheme(t, true, [&](int done, int total, const std::string& msg) {
            m_progDone = done;
            m_progTotal = std::max(1, total);
            m_progMsg = msg;
            render();
        }, err);
        m_installing = false;
        if (ok) {
            showToast("Installed & activated \"" + t.title + "\"!", false);
        } else {
            showToast(err.empty() ? "Install failed." : err, true);
        }
    } else {
        std::string err;
        if (m_mgr->activateTheme(t.themFile, err)) {
            showToast("Activated \"" + t.title + "\" in GXGlobal.cfg", false);
        } else {
            showToast(err, true);
        }
    }
}

void LoaderThemesUI::handleActionB() {
    if (m_showWelcome) {
        m_showWelcome = false;
    } else if (m_tab != AppTab::Store) {
        switchTab(AppTab::Store);
    }
}

void LoaderThemesUI::handleActionX() {
    if (m_showWelcome) return;
    if (m_tab == AppTab::Store) {
        const auto& list = m_mgr->catalogThemes();
        if (m_storeIdx < 0 || m_storeIdx >= (int)list.size()) return;
        const ThemeEntry& t = list[m_storeIdx];
        if (!t.isInstalled) {
            showToast("Install this theme first with A.", true);
            return;
        }
        std::string err;
        if (m_mgr->activateTheme(t.themFile, err)) {
            showToast("Activated \"" + t.title + "\"!", false);
        } else {
            showToast(err, true);
        }
    } else if (m_tab == AppTab::Installed) {
        m_mgr->refreshAll();
        clearThumbCache();
        showToast("Refreshed SD card themes.", false);
    }
}

void LoaderThemesUI::handleTouch(int x, int y) {
    if (m_showWelcome) {
        if (x >= 480 && x <= 800 && y >= 546 && y <= 602) {
            m_showWelcome = false;
        }
        return;
    }

    // Top bar tabs: x in [390, 870], y in [12, 56]
    if (y >= 10 && y <= 60) {
        if (x >= 390 && x < 550) { switchTab(AppTab::Store); return; }
        if (x >= 550 && x < 710) { switchTab(AppTab::Installed); return; }
        if (x >= 710 && x < 870) { switchTab(AppTab::Credits); return; }
    }

    if (m_tab == AppTab::Credits) return;

    // Hero primary action button: x in [820, 1216], y in [346, 392]
    if (x >= 820 && x <= 1216 && y >= 346 && y <= 392) {
        handleActionA();
        return;
    }
    // Hero secondary action button: x in [820, 1216], y in [402, 444]
    if (x >= 820 && x <= 1216 && y >= 402 && y <= 444) {
        handleActionX();
        return;
    }

    // Bottom horizontal shelf cards
    const auto& list = (m_tab == AppTab::Store) ? m_mgr->catalogThemes() : m_mgr->installedThemes();
    int& idx = (m_tab == AppTab::Store) ? m_storeIdx : m_instIdx;
    for (int c = 0; c < SHELF_COLS; ++c) {
        int& scroll = (m_tab == AppTab::Store) ? m_storeScroll : m_instScroll;
        int i = scroll + c;
        if (i < 0 || i >= (int)list.size()) continue;
        int cx = SHELF_X + c * (CARD_W + CARD_GAP);
        if (x >= cx && x <= cx + CARD_W && y >= SHELF_Y && y <= SHELF_Y + CARD_H) {
            idx = i;
            return;
        }
    }
}

void LoaderThemesUI::handleEvents() {
#ifdef __WIIU__
    static bool lastTouch = false;
    VPADStatus vpad;
    VPADReadError vpadErr = VPAD_READ_SUCCESS;
    int readCount = VPADRead(VPAD_CHAN_0, &vpad, 1, &vpadErr);
    if (readCount > 0 && vpadErr == VPAD_READ_SUCCESS) {
        uint32_t trig = vpad.trigger;
        if (trig & VPAD_BUTTON_LEFT)  moveShelfSelection(-1);
        if (trig & VPAD_BUTTON_RIGHT) moveShelfSelection(1);
        if (trig & VPAD_BUTTON_UP)    moveShelfSelection(-SHELF_COLS);
        if (trig & VPAD_BUTTON_DOWN)  moveShelfSelection(SHELF_COLS);
        if (trig & VPAD_BUTTON_L) {
            if (!m_showWelcome) switchTab((AppTab)(((int)m_tab + 2) % 3));
        }
        if (trig & VPAD_BUTTON_R) {
            if (!m_showWelcome) switchTab((AppTab)(((int)m_tab + 1) % 3));
        }
        if (trig & VPAD_BUTTON_A)    handleActionA();
        if (trig & VPAD_BUTTON_B)    handleActionB();
        if (trig & VPAD_BUTTON_X)    handleActionX();
        if (trig & VPAD_BUTTON_Y) {
            if (!m_showWelcome) switchTab(AppTab::Credits);
        }
        if (trig & VPAD_BUTTON_PLUS) m_running = false;

        bool touching = (vpad.tpNormal.touched != 0);
        if (touching && !lastTouch) {
            VPADTouchData cal;
            VPADGetTPCalibratedPoint(VPAD_CHAN_0, &cal, &vpad.tpNormal);
            int tx = (int)cal.x;
            int ty = (int)cal.y;
            if (tx >= 0 && tx < SCREEN_W && ty >= 0 && ty < SCREEN_H) {
                handleTouch(tx, ty);
            }
        }
        lastTouch = touching;
    }
#endif

    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        if (ev.type == SDL_QUIT) {
            m_running = false;
        } else if (ev.type == SDL_JOYBUTTONDOWN) {
#ifdef __WIIU__
            if (ev.jbutton.which == 0) continue;
#endif
            switch (ev.jbutton.button) {
                case 0:  handleActionA(); break;
                case 1:  handleActionB(); break;
                case 2:  handleActionX(); break;
                case 3:  if (!m_showWelcome) switchTab(AppTab::Credits); break;
                case 4:  if (!m_showWelcome) switchTab((AppTab)(((int)m_tab + 2) % 3)); break;
                case 5:  if (!m_showWelcome) switchTab((AppTab)(((int)m_tab + 1) % 3)); break;
                case 10: m_running = false; break;
                case 12: moveShelfSelection(-1); break;
                case 13: moveShelfSelection(-SHELF_COLS); break;
                case 14: moveShelfSelection(1); break;
                case 15: moveShelfSelection(SHELF_COLS); break;
            }
        } else if (ev.type == SDL_CONTROLLERBUTTONDOWN) {
#ifdef __WIIU__
            if (ev.cbutton.which == 0) continue;
#endif
            switch (ev.cbutton.button) {
                case SDL_CONTROLLER_BUTTON_DPAD_LEFT:  moveShelfSelection(-1); break;
                case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: moveShelfSelection(1); break;
                case SDL_CONTROLLER_BUTTON_DPAD_UP:    moveShelfSelection(-SHELF_COLS); break;
                case SDL_CONTROLLER_BUTTON_DPAD_DOWN:  moveShelfSelection(SHELF_COLS); break;
                case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:
                    if (!m_showWelcome) switchTab((AppTab)(((int)m_tab + 2) % 3));
                    break;
                case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:
                    if (!m_showWelcome) switchTab((AppTab)(((int)m_tab + 1) % 3));
                    break;
                case SDL_CONTROLLER_BUTTON_A: handleActionA(); break;
                case SDL_CONTROLLER_BUTTON_B: handleActionB(); break;
                case SDL_CONTROLLER_BUTTON_X: handleActionX(); break;
                case SDL_CONTROLLER_BUTTON_Y:
                    if (!m_showWelcome) switchTab(AppTab::Credits);
                    break;
                case SDL_CONTROLLER_BUTTON_START:
                    m_running = false;
                    break;
            }
        } else if (ev.type == SDL_KEYDOWN) {
            switch (ev.key.keysym.sym) {
                case SDLK_LEFT:   moveShelfSelection(-1); break;
                case SDLK_RIGHT:  moveShelfSelection(1); break;
                case SDLK_UP:     moveShelfSelection(-SHELF_COLS); break;
                case SDLK_DOWN:   moveShelfSelection(SHELF_COLS); break;
                case SDLK_RETURN:
                case SDLK_SPACE:  handleActionA(); break;
                case SDLK_BACKSPACE: handleActionB(); break;
                case SDLK_ESCAPE: m_running = false; break;
            }
        } else if (ev.type == SDL_FINGERDOWN) {
#ifndef __WIIU__
            handleTouch((int)(ev.tfinger.x * SCREEN_W), (int)(ev.tfinger.y * SCREEN_H));
#endif
        } else if (ev.type == SDL_MOUSEBUTTONDOWN) {
#ifndef __WIIU__
            handleTouch(ev.button.x, ev.button.y);
#endif
        }
    }
}

void LoaderThemesUI::drawTextUncached(TTF_Font* font, const std::string& text, int x, int y, SDL_Color col, int maxW, bool centerX) {
    if (!font || text.empty()) return;
    SDL_Surface* surf = (maxW > 0)
        ? TTF_RenderUTF8_Blended_Wrapped(font, text.c_str(), col, (Uint32)maxW)
        : TTF_RenderUTF8_Blended(font, text.c_str(), col);
    if (!surf) return;
    SDL_Texture* tex = SDL_CreateTextureFromSurface(m_renderer, surf);
    if (tex) {
        SDL_Rect dst{ centerX ? (x - surf->w / 2) : x, y, surf->w, surf->h };
        SDL_RenderCopy(m_renderer, tex, nullptr, &dst);
        SDL_DestroyTexture(tex);
    }
    SDL_FreeSurface(surf);
}

void LoaderThemesUI::drawText(TTF_Font* font, const std::string& text, int x, int y, SDL_Color col, int maxW, bool centerX, bool cache) {
    if (!font || text.empty()) return;
    if (!cache) {
        drawTextUncached(font, text, x, y, col, maxW, centerX);
        return;
    }

    char keyBuf[96];
    snprintf(keyBuf, sizeof(keyBuf), "%p|%u|%u|%u|%u|%d|", (void*)font, col.r, col.g, col.b, col.a, maxW);
    std::string key = std::string(keyBuf) + text;

    auto it = m_textCache.find(key);
    if (it == m_textCache.end()) {
        SDL_Surface* surf = (maxW > 0)
            ? TTF_RenderUTF8_Blended_Wrapped(font, text.c_str(), col, (Uint32)maxW)
            : TTF_RenderUTF8_Blended(font, text.c_str(), col);
        CachedText ct;
        if (surf) {
            ct.tex = SDL_CreateTextureFromSurface(m_renderer, surf);
            ct.w = surf->w;
            ct.h = surf->h;
            SDL_FreeSurface(surf);
        }
        if (m_textCache.size() > 320) {
            for (auto& kv : m_textCache) {
                if (kv.second.tex) SDL_DestroyTexture(kv.second.tex);
            }
            m_textCache.clear();
        }
        it = m_textCache.emplace(key, ct).first;
    }

    if (it->second.tex) {
        SDL_Rect dst{ centerX ? (x - it->second.w / 2) : x, y, it->second.w, it->second.h };
        SDL_RenderCopy(m_renderer, it->second.tex, nullptr, &dst);
    }
}

void LoaderThemesUI::drawSharpBox(int x, int y, int w, int h, SDL_Color fill, SDL_Color border) {
    fillRectRGBA(m_renderer, x, y, w, h, fill.r, fill.g, fill.b, fill.a);
    strokeRectRGBA(m_renderer, x, y, w, h, border.r, border.g, border.b, border.a);
}

void LoaderThemesUI::renderTopBar() {
    fillRectRGBA(m_renderer, 0, 0, SCREEN_W, 68, COL_TOPBAR.r, COL_TOPBAR.g, COL_TOPBAR.b, 255);
    fillRectRGBA(m_renderer, 0, 67, SCREEN_W, 1, 255, 255, 255, 24);

    if (m_iconTex) {
        SDL_Rect r{ 36, 15, 38, 38 };
        SDL_RenderCopy(m_renderer, m_iconTex, nullptr, &r);
    }
    drawText(m_fontTitle, "LoaderThemes", 86, 18, COL_TEXT);

    // Sharp segmented top navigation tabs (Apple TV / Switch style)
    const char* labels[3] = { "Theme Store", "Installed", "Credits" };
    drawSharpBox(390, 12, 480, 44, COL_SURFACE, COL_BORDER);
    for (int i = 0; i < 3; ++i) {
        int tx = 392 + i * 159;
        bool active = ((int)m_tab == i);
        if (active) {
            fillRectRGBA(m_renderer, tx, 14, 158, 40, COL_ACCENT.r, COL_ACCENT.g, COL_ACCENT.b, 255);
        }
        drawText(m_fontBody, labels[i], tx + 79, 24, active ? SDL_Color{255,255,255,255} : COL_TEXT_MUTED, 0, true);
    }

    // Active theme chip on right
    std::string act = m_mgr->activeThemFile().empty() ? "None" : m_mgr->activeThemFile();
    if (act.size() > 22) act = act.substr(0, 19) + "...";
    drawSharpBox(936, 15, 308, 38, COL_SURFACE, {66, 133, 244, 110});
    drawText(m_fontCaption, "Active: " + act, 1090, 26, COL_ACCENT_HI, 0, true);
}

void LoaderThemesUI::renderShowcase(const std::vector<ThemeEntry>& list, int& idx, int& scroll, bool isStore) {
    if (list.empty()) {
        drawSharpBox(36, 86, 1208, 588, COL_SURFACE, COL_BORDER);
        drawText(m_fontHeading, isStore ? "No bundled themes found." : "No themes found on SD card.",
                 640, 356, COL_TEXT, 0, true);
        drawText(m_fontBody, "Check sd:/apps/usbloader_gx/theme/ or install from Theme Store.",
                 640, 390, COL_TEXT_MUTED, 0, true);
        return;
    }

    if (idx >= (int)list.size()) idx = (int)list.size() - 1;
    if (idx < 0) idx = 0;
    if (scroll > idx) scroll = idx;
    if (scroll + SHELF_COLS <= idx) scroll = idx - SHELF_COLS + 1;

    const ThemeEntry& cur = list[idx];

    // 1. Widescreen Hero Showcase (y: 84..462)
    drawSharpBox(36, 84, 744, 378, { 14, 15, 18, 255 }, COL_BORDER);
    SDL_Texture* heroTex = getThumbTexture(cur.previewPath);
    if (heroTex) {
        SDL_Rect dst{ 38, 86, 740, 374 };
        SDL_RenderCopy(m_renderer, heroTex, nullptr, &dst);
    } else {
        drawText(m_fontHeading, "No Preview Available", 408, 262, COL_TEXT_MUTED, 0, true);
    }

    // 2. Hero Right Details & Action Panel (x: 798..1244, y: 84..462)
    drawSharpBox(798, 84, 446, 378, COL_SURFACE, COL_BORDER);

    // Status tag at top of detail panel
    if (cur.isActive) {
        drawSharpBox(822, 106, 92, 26, COL_EMERALD, { 129, 201, 149, 255 });
        drawText(m_fontCaption, "ACTIVE", 868, 111, { 255, 255, 255, 255 }, 0, true);
    } else if (cur.isInstalled && isStore) {
        drawSharpBox(822, 106, 106, 26, COL_ACCENT, COL_ACCENT_HI);
        drawText(m_fontCaption, "INSTALLED", 875, 111, { 255, 255, 255, 255 }, 0, true);
    } else {
        drawSharpBox(822, 106, 128, 26, COL_SURFACE_HI, COL_BORDER);
        drawText(m_fontCaption, isStore ? "THEME STORE" : "LOCAL SD", 886, 111, COL_TEXT_MUTED, 0, true);
    }

    std::string countStr = std::to_string(idx + 1) + " / " + std::to_string(list.size());
    drawText(m_fontCaption, countStr, 1185, 111, COL_TEXT_MUTED);

    std::string title = cur.title;
    if (title.size() > 26) title = title.substr(0, 23) + "...";
    drawText(m_fontTitle, title, 822, 150, COL_TEXT);
    drawText(m_fontBody, "Creator: " + cur.author + "  •  v" + cur.version, 822, 192, COL_TEXT_MUTED, 400);

    std::string src = cur.source.empty() ? "Local SD Card" : cur.source;
    if (src.size() > 46) src = src.substr(0, 43) + "...";
    drawText(m_fontCaption, "Source: " + src, 822, 238, COL_ACCENT_HI, 400);
    drawText(m_fontCaption, "File: " + cur.themFile, 822, 266, COL_TEXT_MUTED, 400);
    drawText(m_fontCaption, "Path: sd:/apps/usbloader_gx/theme/", 822, 288, COL_TEXT_MUTED, 400);

    // Sharp Architectural Action Buttons
    if (isStore) {
        drawSharpBox(822, 346, 396, 46, COL_ACCENT, COL_ACCENT_HI);
        drawText(m_fontBody, cur.isInstalled ? "Reinstall & Activate  (A)" : "Install & Activate  (A)",
                 1020, 360, { 255, 255, 255, 255 }, 0, true);

        drawSharpBox(822, 402, 396, 42, COL_SURFACE_HI, COL_BORDER);
        drawText(m_fontBody, "Activate Only  (X)", 1020, 414, cur.isInstalled ? COL_TEXT : COL_TEXT_MUTED, 0, true);
    } else {
        drawSharpBox(822, 346, 396, 46, COL_EMERALD, { 129, 201, 149, 255 });
        drawText(m_fontBody, cur.isActive ? "Currently Active  (A)" : "Set Active Theme  (A)",
                 1020, 360, { 255, 255, 255, 255 }, 0, true);

        drawSharpBox(822, 402, 396, 42, COL_SURFACE_HI, COL_BORDER);
        drawText(m_fontBody, "Refresh SD List  (X)", 1020, 414, COL_TEXT, 0, true);
    }

    // 3. Bottom Horizontal Showcase Shelf (4 sharp cards)
    for (int c = 0; c < SHELF_COLS; ++c) {
        int i = scroll + c;
        if (i < 0 || i >= (int)list.size()) continue;
        const ThemeEntry& t = list[i];

        int cx = SHELF_X + c * (CARD_W + CARD_GAP);
        int cy = SHELF_Y;
        bool sel = (i == idx);

        drawSharpBox(cx, cy, CARD_W, CARD_H, sel ? COL_SURFACE_HI : COL_SURFACE, sel ? COL_ACCENT : COL_BORDER);
        if (sel) {
            strokeRectRGBA(m_renderer, cx - 1, cy - 1, CARD_W + 2, CARD_H + 2, COL_ACCENT_HI.r, COL_ACCENT_HI.g, COL_ACCENT_HI.b, 255);
            fillRectRGBA(m_renderer, cx, cy + CARD_H - 4, CARD_W, 4, COL_ACCENT.r, COL_ACCENT.g, COL_ACCENT.b, 255);
        }

        drawSharpBox(cx + 8, cy + 8, CARD_W - 16, 124, { 16, 17, 20, 255 }, COL_BORDER);
        SDL_Texture* thumb = getThumbTexture(t.previewPath);
        if (thumb) {
            SDL_Rect dst{ cx + 9, cy + 9, CARD_W - 18, 122 };
            SDL_RenderCopy(m_renderer, thumb, nullptr, &dst);
        }

        if (t.isActive) {
            drawSharpBox(cx + CARD_W - 76, cy + 14, 62, 22, COL_EMERALD, { 129, 201, 149, 255 });
            drawText(m_fontCaption, "Active", cx + CARD_W - 45, cy + 17, { 255, 255, 255, 255 }, 0, true);
        } else if (t.isInstalled && isStore) {
            drawSharpBox(cx + CARD_W - 86, cy + 14, 72, 22, COL_ACCENT, COL_ACCENT_HI);
            drawText(m_fontCaption, "Installed", cx + CARD_W - 50, cy + 17, { 255, 255, 255, 255 }, 0, true);
        }

        std::string ctitle = t.title;
        if (ctitle.size() > 23) ctitle = ctitle.substr(0, 20) + "...";
        drawText(m_fontBody, ctitle, cx + 10, cy + 140, COL_TEXT);
        drawText(m_fontCaption, "by " + t.author, cx + 10, cy + 164, COL_TEXT_MUTED);
    }

    drawText(m_fontCaption, "Left/Right: Browse   •   Up/Down: Jump 4   •   A: Install & Activate   •   L/R: Switch Tab   •   +: Exit",
             640, 692, COL_TEXT_MUTED, 0, true);
}

void LoaderThemesUI::renderCreditsView(bool isModal) {
    if (isModal) {
        fillRectRGBA(m_renderer, 0, 0, SCREEN_W, SCREEN_H, 12, 13, 16, 225);
    }

    int cx = 140;
    int cy = isModal ? 64 : 92;
    int cw = 1000;
    int ch = 590;
    drawSharpBox(cx, cy, cw, ch, COL_SURFACE, COL_BORDER);

    if (m_iconTex) {
        SDL_Rect ir{ cx + 40, cy + 32, 68, 68 };
        SDL_RenderCopy(m_renderer, m_iconTex, nullptr, &ir);
    }
    drawText(m_fontTitle, "Welcome to LoaderThemes", cx + 128, cy + 36, COL_TEXT);
    drawText(m_fontBody, "USB Loader GX Theme Manager for Wii U (Aroma)", cx + 128, cy + 72, COL_TEXT_MUTED);

    drawSharpBox(cx + 40, cy + 122, cw - 80, 78, COL_TOPBAR, { 66, 133, 244, 130 });
    if (m_deepmindTex) {
        SDL_Rect dm{ cx + 64, cy + 134, 210, 29 };
        SDL_RenderCopy(m_renderer, m_deepmindTex, nullptr, &dm);
    }
    if (m_deepmindTex && m_openbotTex) {
        fillRectRGBA(m_renderer, cx + 288, cy + 134, 2, 34, 154, 160, 166, 140);
    }
    if (m_openbotTex) {
        SDL_Rect ob{ cx + 306, cy + 132, 190, 36 };
        SDL_RenderCopy(m_renderer, m_openbotTex, nullptr, &ob);
    }
    drawText(m_fontCaption, "App Engineering & Design by Google DeepMind  •  Bug fixes, audit & polish by OpenBot",
             cx + 64, cy + 174, COL_TEXT_MUTED, cw - 128);

    drawText(m_fontHeading, "Theme Curators & Contributors", cx + 40, cy + 216, COL_TEXT);

    int cardW = (cw - 100) / 2;
    drawSharpBox(cx + 40, cy + 250, cardW, 184, COL_TOPBAR, COL_BORDER);
    if (m_miiFakerTex) {
        SDL_Rect mr{ cx + 60, cy + 286, 112, 112 };
        SDL_RenderCopy(m_renderer, m_miiFakerTex, nullptr, &mr);
    }
    drawText(m_fontHeading, "FAKERH0G", cx + 190, cy + 292, COL_TEXT);
    drawText(m_fontBody, "Creator & SD Theme Curator", cx + 190, cy + 322, COL_ACCENT_HI);
    drawText(m_fontCaption, "Provided local SD themes &", cx + 190, cy + 354, COL_TEXT_MUTED);
    drawText(m_fontCaption, "directed LoaderThemes' vision.", cx + 190, cy + 374, COL_TEXT_MUTED);

    int c2x = cx + 60 + cardW;
    drawSharpBox(c2x, cy + 250, cardW, 184, COL_TOPBAR, COL_BORDER);
    if (m_miiAveryTex) {
        SDL_Rect mr{ c2x + 20, cy + 286, 112, 112 };
        SDL_RenderCopy(m_renderer, m_miiAveryTex, nullptr, &mr);
    }
    drawText(m_fontHeading, "Avery / The Smash Hawk", c2x + 148, cy + 292, COL_TEXT);
    drawText(m_fontBody, "Custom Theme Contributor", c2x + 148, cy + 322, { 129, 201, 149, 255 });
    drawText(m_fontCaption, "Provided the Custom USB", c2x + 148, cy + 354, COL_TEXT_MUTED);
    drawText(m_fontCaption, "Loader GX Theme Collection.", c2x + 148, cy + 374, COL_TEXT_MUTED);

    if (isModal) {
        drawSharpBox(480, cy + 482, 320, 52, COL_ACCENT, COL_ACCENT_HI);
        drawText(m_fontHeading, "Continue  (A)", 640, cy + 497, { 255, 255, 255, 255 }, 0, true);
    } else {
        drawText(m_fontCaption, "Web Sources: drive.google.com (Avery)  •  archive.org  •  gbatemp.net",
                 640, cy + 474, COL_ACCENT_HI, 0, true);
        drawText(m_fontCaption, "Installs to sd:/apps/usbloader_gx/theme/  & updates GXGlobal.cfg automatically",
                 640, cy + 502, COL_TEXT_MUTED, 0, true);
    }
}

void LoaderThemesUI::renderProgressOverlay() {
    if (!m_installing) return;
    fillRectRGBA(m_renderer, 0, 0, SCREEN_W, SCREEN_H, 0, 0, 0, 190);
    drawSharpBox(340, 270, 600, 160, COL_SURFACE, COL_ACCENT);
    drawText(m_fontHeading, "Installing Theme...", 640, 298, COL_TEXT, 0, true);
    drawText(m_fontCaption, m_progMsg, 640, 332, COL_TEXT_MUTED, 0, true, false);
    drawSharpBox(390, 372, 500, 18, COL_TOPBAR, COL_BORDER);
    float frac = std::max(0.0f, std::min(1.0f, (float)m_progDone / (float)std::max(1, m_progTotal)));
    int fillW = std::max(12, (int)(500 * frac));
    drawSharpBox(390, 372, fillW, 18, COL_ACCENT, COL_ACCENT_HI);
}

void LoaderThemesUI::renderToast() {
    if (m_toastMsg.empty() || SDL_GetTicks() > m_toastUntil) return;
    SDL_Color fill = m_toastError ? SDL_Color{185, 28, 28, 240} : COL_EMERALD;
    SDL_Color bord = m_toastError ? SDL_Color{248, 113, 113, 255} : SDL_Color{129, 201, 149, 255};
    drawSharpBox(340, 636, 600, 42, fill, bord);
    drawText(m_fontBody, m_toastMsg, 640, 647, {255, 255, 255, 255}, 0, true, false);
}

void LoaderThemesUI::render() {
    SDL_SetRenderDrawColor(m_renderer, COL_BG.r, COL_BG.g, COL_BG.b, 255);
    SDL_RenderClear(m_renderer);

    renderTopBar();

    if (m_tab == AppTab::Store) {
        renderShowcase(m_mgr->catalogThemes(), m_storeIdx, m_storeScroll, true);
    } else if (m_tab == AppTab::Installed) {
        renderShowcase(m_mgr->installedThemes(), m_instIdx, m_instScroll, false);
    } else {
        renderCreditsView(false);
    }

    if (m_showWelcome) {
        renderCreditsView(true);
    }

    renderProgressOverlay();
    renderToast();

    SDL_RenderPresent(m_renderer);
}
