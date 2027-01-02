#include "ui.hpp"
#include "bootlog.hpp"
#include <SDL2/SDL_image.h>
#include <algorithm>
#include <cstdio>
#ifdef __WIIU__
#include <vpad/input.h>
#include <padscore/kpad.h>
#include <padscore/wpad.h>
#endif

static const int SCREEN_W = 1280;
static const int SCREEN_H = 720;

// Google Material 3 Two-Pane + Material Dark (#202124 / #292A2D) + Google Blue (#4285F4) + Sharp 0px Corners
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

static const int LIST_X        = 32;
static const int LIST_Y        = 86;
static const int LIST_W        = 356;
static const int ROW_H         = 66;
static const int ROW_GAP       = 8;
static const int VIS_ROWS      = 8;
static const int PANE_X        = 408;
static const int PANE_Y        = 86;
static const int PANE_W        = 840;
static const int PANE_H        = 588;

static void bootLog(const char* msg) {
    bootLogLine("UI", msg);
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

    bootLog("[UI] SDL_Init(VIDEO) done");
#ifndef __WIIU__
    bootLog("[UI] SDL_InitSubSystem(JOYSTICK) begin");
    if (SDL_InitSubSystem(SDL_INIT_JOYSTICK) != 0) {
        bootLog((std::string("[UI] WARN joystick: ") + SDL_GetError()).c_str());
    }
    bootLog("[UI] SDL_InitSubSystem(GAMECONTROLLER) begin");
    if (SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) != 0) {
        bootLog((std::string("[UI] WARN gamecontroller: ") + SDL_GetError()).c_str());
    }
#else
    bootLog("[UI] Skipping SDL JOYSTICK/GAMECONTROLLER on Wii U (using direct VPAD+KPAD for 60 FPS)");
#endif

    bootLog("[UI] IMG_Init begin");
    int imgFlags = IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);
    if ((imgFlags & IMG_INIT_PNG) == 0) {
        bootLog((std::string("[UI] WARN IMG_Init: ") + IMG_GetError()).c_str());
    }
    bootLog("[UI] TTF_Init begin");
    if (TTF_Init() != 0) {
        bootLog((std::string("[UI] WARN TTF_Init: ") + TTF_GetError()).c_str());
    }
    bootLog("[UI] IMG/TTF init done");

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

    bootLog("[UI] Window+renderer done");
    SDL_RenderSetLogicalSize(m_renderer, SCREEN_W, SCREEN_H);
    SDL_SetRenderDrawBlendMode(m_renderer, SDL_BLENDMODE_BLEND);

#ifndef __WIIU__
    bootLog("[UI] Opening SDL gamepads begin");
    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        if (!m_pad && SDL_IsGameController(i)) {
            m_pad = SDL_GameControllerOpen(i);
        }
        if (!m_joy) {
            m_joy = SDL_JoystickOpen(i);
        }
    }
#endif

    const std::string& cr = m_mgr->contentRoot();
    bootLog((std::string("[UI] contentRoot = ") + cr).c_str());
    bootLog("[UI] Opening fonts begin");
    m_fontTitle   = TTF_OpenFont((cr + "/fonts/Inter-Bold.ttf").c_str(), 26);
    m_fontHeading = TTF_OpenFont((cr + "/fonts/Inter-SemiBold.ttf").c_str(), 18);
    m_fontBody    = TTF_OpenFont((cr + "/fonts/Inter-Medium.ttf").c_str(), 15);
    m_fontCaption = TTF_OpenFont((cr + "/fonts/Inter-Regular.ttf").c_str(), 13);
    bootLog("[UI] Fonts done");

    bootLog("[UI] Loading images begin");
    m_iconTex     = loadTex(m_renderer, cr + "/images/app_icon.png");
    m_miiFakerTex = loadTex(m_renderer, cr + "/images/mii_fakerhog.png");
    m_miiAveryTex = loadTex(m_renderer, cr + "/images/mii_avery.png");
    m_deepmindTex = loadTex(m_renderer, cr + "/images/deepmind_logo.png");
    m_openbotTex  = loadTex(m_renderer, cr + "/images/openbot_logo.png");
    bootLog("[UI] Images done");

    // Create a crisp, hardware-accelerated Wii-style pointer cursor texture (32x36)
    {
        const int cw = 32, ch = 36;
        SDL_Surface* cs = SDL_CreateRGBSurfaceWithFormat(0, cw, ch, 32, SDL_PIXELFORMAT_RGBA32);
        if (cs) {
            SDL_FillRect(cs, nullptr, SDL_MapRGBA(cs->format, 0, 0, 0, 0));
            // Classic Wii pointer arrow silhouette with Google Blue (#4285F4) border & bright white core
            for (int y = 0; y < ch; ++y) {
                for (int x = 0; x < cw; ++x) {
                    // Right edge slopes from (0,0) to (26,22); bottom-left edge slopes from (0,0) to (8,32)
                    float edgeRight = (float)x * 22.0f - (float)y * 26.0f;
                    float edgeLeft  = (float)x * 32.0f - (float)y * 8.0f;
                    float notch     = (float)(x - 8) * 10.0f + (float)(y - 32) * 18.0f;
                    bool inside = (y >= 0 && edgeLeft >= -20.0f && edgeRight <= 20.0f &&
                                   (y < 22 || notch <= 240.0f) && x < 28 && y < 33);
                    if (!inside) continue;
                    // Check if on border (within ~3px of edge)
                    bool border = (edgeLeft < 105.0f || edgeRight > -105.0f || (y > 20 && notch > 155.0f) || y <= 2);
                    Uint32 col = border
                        ? SDL_MapRGBA(cs->format, 66, 133, 244, 255)   // Google Blue rim
                        : SDL_MapRGBA(cs->format, 248, 250, 255, 255); // Crisp white fill
                    ((Uint32*)cs->pixels)[y * (cs->pitch / 4) + x] = col;
                }
            }
            m_cursorTex = SDL_CreateTextureFromSurface(m_renderer, cs);
            SDL_FreeSurface(cs);
        }
    }

    bootLog("[UI] Cursor texture done");
#ifdef __WIIU__
    // Controller setup order matters on CafeOS: KPADInit first, then a
    // single KPADSetMaxControllers(4). IR/DPD is enabled lazily per channel
    // only when a Wii Remote (not Pro/Classic) is actually connected.
    bootLog("[UI] KPADInit begin");
    KPADInit();
    bootLog("[UI] KPADInit done");
    KPADSetMaxControllers(4);
    bootLog("[UI] KPADSetMaxControllers(4) done");
    WPADEnableURCC(1);
    bootLog("[UI] WPADEnableURCC done");
#endif
    m_audioDir = cr + "/audio";
    if (!m_audio.init(m_audioDir)) {
        bootLog("[UI] WARN audio init failed (UI continues silently)");
    }
    bootLog("[UI] Init complete! (audio clips deferred until after first frame)");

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
    bootLog(("[UI] shutdown begin textCache=" + std::to_string(m_textCache.size()) +
             " thumbCache=" + std::to_string(m_thumbCache.size())).c_str());

    // Do NOT destroy cached textures one by one: SDL_DestroyRenderer would
    // destroy them anyway, and on the Wii U GX2 driver each texture destroy
    // calls GX2Flush() + GX2WaitTimeStamp() + GX2RDestroySurfaceEx(), so
    // ~160 cached textures turn exit into a multi-second GPU wait/hang.
    m_textCache.clear();
    m_thumbCache.clear();
    m_thumbOrder.clear();
    m_iconTex = m_miiFakerTex = m_miiAveryTex = nullptr;
    m_deepmindTex = m_openbotTex = m_cursorTex = nullptr;
    bootLog("[UI] texture caches dropped (skipping per-texture GPU waits)");

    bootLog("[UI] audio shutdown begin");
    m_audio.shutdown();
    bootLog("[UI] audio shutdown done");

    bootLog("[UI] closing fonts begin");
    if (m_fontTitle) TTF_CloseFont(m_fontTitle);
    if (m_fontHeading) TTF_CloseFont(m_fontHeading);
    if (m_fontBody) TTF_CloseFont(m_fontBody);
    if (m_fontCaption) TTF_CloseFont(m_fontCaption);
    bootLog("[UI] fonts closed");

    bootLog("[UI] closing SDL pad/joystick begin");
    if (m_pad) { SDL_GameControllerClose(m_pad); m_pad = nullptr; }
    if (m_joy) { SDL_JoystickClose(m_joy); m_joy = nullptr; }
    bootLog("[UI] SDL pad/joystick closed");
    // NOTE: no manual KPADShutdown() / WPADShutdown() here. libSDL2's Wii U
    // joystick driver already shuts KPAD/WPAD down inside SDL_Quit();
    // calling KPADShutdown() beforehand double-shuts the CafeOS Bluetooth
    // stack and stalls the return to the Wii U Menu.

    bootLog("[UI] TTF_Quit begin");
    TTF_Quit();
    bootLog("[UI] IMG_Quit begin");
    IMG_Quit();
#ifdef __WIIU__
    // On Wii U we deliberately skip SDL_DestroyRenderer(), SDL_DestroyWindow()
    // and SDL_Quit(). They are the confirmed exit hang:
    //  - WIIU_SDL_DestroyRenderer() destroys every cached texture (each waiting
    //    on a GX2 timestamp), then calls GX2DrawDone();
    //  - WIIU_VideoQuit() calls GX2Shutdown() and, on '+' exits,
    //    SYSLaunchMenu() plus a blocking ProcUI loop.
    // CafeOS/ProcUI reclaims the process resources on exit. main() performs
    // only the clean ProcUI exit handshake after flushing the SD card.
    bootLog("[UI] skipping SDL_DestroyRenderer/Window/SDL_Quit on Wii U (OS reclaims on exit)");
#else
    bootLog("[UI] SDL_DestroyRenderer begin");
    if (m_renderer) SDL_DestroyRenderer(m_renderer);
    bootLog("[UI] SDL_DestroyRenderer done");
    bootLog("[UI] SDL_DestroyWindow begin");
    if (m_window) SDL_DestroyWindow(m_window);
    bootLog("[UI] SDL_DestroyWindow done");
    bootLog("[UI] SDL_Quit begin");
    SDL_Quit();
    bootLog("[UI] SDL_Quit done");
#endif
    bootLog("[UI] shutdown complete");
}

void LoaderThemesUI::run() {
    bootLog("[UI] run loop begin");
    while (m_running) {
        handleEvents();
        if (!m_running) {
            bootLog("[UI] run loop exit requested, finishing current frame");
        }
        render();
        if (!m_firstFrameDone) {
            m_firstFrameDone = true;
            bootLog("[UI] first frame presented");
            // Audio clips (3 MB BGM + SFX from the .wuhb romfs) load only
            // now, after the UI is on screen, so a slow romfs read can no
            // longer look like a frozen/black startup.
            if (!m_audioClipsLoaded) {
                m_audioClipsLoaded = true;
                m_audio.loadClips(m_audioDir);
                bootLog("[UI] deferred audio clips done");
            }
        }
    }
}

void LoaderThemesUI::showToast(const std::string& msg, bool isError) {
    m_toastMsg = msg;
    m_toastError = isError;
    m_toastUntil = SDL_GetTicks() + 3400;
    m_audio.playSfx(isError ? SfxId::Error : SfxId::Success);
}

void LoaderThemesUI::switchTab(AppTab t) {
    if (m_tab != t) {
        m_audio.playSfx(SfxId::Tab);
    }
    m_tab = t;
}

SDL_Texture* LoaderThemesUI::getThumbTexture(const std::string& path) {
    if (path.empty()) return nullptr;
    auto it = m_thumbCache.find(path);
    if (it != m_thumbCache.end()) return it->second;

    if (m_thumbOrder.size() >= 96) {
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

void LoaderThemesUI::moveListSelection(int delta) {
    if (m_showWelcome || m_tab == AppTab::Credits) return;
    const auto& list = (m_tab == AppTab::Store) ? m_mgr->catalogThemes() : m_mgr->installedThemes();
    if (list.empty()) return;

    int& idx = (m_tab == AppTab::Store) ? m_storeIdx : m_instIdx;
    int& scroll = (m_tab == AppTab::Store) ? m_storeScroll : m_instScroll;

    int prevIdx = idx;
    idx = std::max(0, std::min((int)list.size() - 1, idx + delta));
    if (idx != prevIdx) {
        m_audio.playSfx(SfxId::Move);
    }
    if (idx < scroll) scroll = idx;
    if (idx >= scroll + VIS_ROWS) scroll = idx - VIS_ROWS + 1;
    m_lastScrollTick = SDL_GetTicks();
}

void LoaderThemesUI::handleActionA() {
    if (m_showWelcome) {
        m_audio.playSfx(SfxId::Select);
        m_showWelcome = false;
        return;
    }
    if (m_tab == AppTab::Credits) return;

    const auto& list = (m_tab == AppTab::Store) ? m_mgr->catalogThemes() : m_mgr->installedThemes();
    int idx = (m_tab == AppTab::Store) ? m_storeIdx : m_instIdx;
    if (idx < 0 || idx >= (int)list.size()) return;

    m_audio.playSfx(SfxId::Select);

    const ThemeEntry t = list[idx];
    if (m_tab == AppTab::Store) {
        m_installing = true;
        Uint32 lastPaint = 0;
        std::string err;
        bool ok = m_mgr->installTheme(t, true, [&](int done, int total, const std::string& msg) {
            m_progDone = done;
            m_progTotal = std::max(1, total);
            m_progMsg = msg;
            Uint32 now = SDL_GetTicks();
            if (now - lastPaint >= 60 || done == total || done <= 1) {
                lastPaint = now;
                SDL_Event ev;
                while (SDL_PollEvent(&ev)) {
                    if (ev.type == SDL_QUIT) m_running = false;
                }
                render();
            }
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
        m_audio.playSfx(SfxId::Back);
        m_showWelcome = false;
    } else if (m_tab != AppTab::Store) {
        m_audio.playSfx(SfxId::Back);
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

bool LoaderThemesUI::handlePointerClick(int x, int y) {
    if (m_showWelcome) {
        if (x >= 480 && x <= 800 && y >= 546 && y <= 602) {
            m_audio.playSfx(SfxId::Select);
            m_showWelcome = false;
            return true;
        }
        return false;
    }

    // Top bar tabs: x in [576, 972], y in [10, 60]
    if (y >= 10 && y <= 60) {
        if (x >= 576 && x < 708) { switchTab(AppTab::Store); return true; }
        if (x >= 708 && x < 840) { switchTab(AppTab::Installed); return true; }
        if (x >= 840 && x < 972) { switchTab(AppTab::Credits); return true; }
    }

    if (m_tab == AppTab::Credits) return false;

    // Left compact list rows
    const auto& list = (m_tab == AppTab::Store) ? m_mgr->catalogThemes() : m_mgr->installedThemes();
    int& idx = (m_tab == AppTab::Store) ? m_storeIdx : m_instIdx;
    int& scroll = (m_tab == AppTab::Store) ? m_storeScroll : m_instScroll;

    if (x >= LIST_X && x <= LIST_X + LIST_W && y >= LIST_Y && y < LIST_Y + VIS_ROWS * (ROW_H + ROW_GAP)) {
        int row = (y - LIST_Y) / (ROW_H + ROW_GAP);
        int target = scroll + row;
        if (target >= 0 && target < (int)list.size()) {
            if (idx != target) {
                idx = target;
                m_lastScrollTick = SDL_GetTicks();
                m_audio.playSfx(SfxId::Move);
            }
            return true;
        }
    }

    // Right pane primary action button
    if (x >= 432 && x <= 742 && y >= 580 && y <= 624) {
        handleActionA();
        return true;
    }
    // Right pane secondary action button
    if (x >= 760 && x <= 1020 && y >= 580 && y <= 624) {
        handleActionX();
        return true;
    }
    return false;
}

void LoaderThemesUI::handleTouch(int x, int y) {
    handlePointerClick(x, y);
}

void LoaderThemesUI::handleEvents() {
#ifdef __WIIU__
    static bool lastTouch = false;
    VPADStatus vpad;
    VPADReadError vpadErr = VPAD_READ_SUCCESS;
    int readCount = VPADRead(VPAD_CHAN_0, &vpad, 1, &vpadErr);
    if (readCount > 0 && vpadErr == VPAD_READ_SUCCESS) {
        uint32_t trig = vpad.trigger;
        if (trig & VPAD_BUTTON_UP)    moveListSelection(-1);
        if (trig & VPAD_BUTTON_DOWN)  moveListSelection(1);
        if (trig & VPAD_BUTTON_LEFT)  moveListSelection(-VIS_ROWS);
        if (trig & VPAD_BUTTON_RIGHT) moveListSelection(VIS_ROWS);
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
        if (trig & VPAD_BUTTON_PLUS) { bootLog("[UI] + pressed (GamePad), exiting"); m_running = false; }
        if (trig & VPAD_BUTTON_MINUS) m_audio.toggleBgmMute();

        // GamePad left analog stick scrolling
        static Uint32 lastStickTick = 0;
        if (SDL_GetTicks() - lastStickTick >= 150) {
            if (vpad.leftStick.y > 0.55f)       { moveListSelection(-1); lastStickTick = SDL_GetTicks(); }
            else if (vpad.leftStick.y < -0.55f) { moveListSelection(1);  lastStickTick = SDL_GetTicks(); }
            else if (vpad.leftStick.x < -0.65f) { moveListSelection(-VIS_ROWS); lastStickTick = SDL_GetTicks(); }
            else if (vpad.leftStick.x > 0.65f)  { moveListSelection(VIS_ROWS);  lastStickTick = SDL_GetTicks(); }
        }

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

    // Wii U Pro Controller, Wii Remote (Wiimote), & Classic Controller via KPAD
    // Gate KPADRead with cached WPADProbe state so disconnected channels are
    // skipped completely and DPD/IR is only enabled on Wii Remotes (keeping 60 FPS).
    static Uint32 lastProbeTick = 0;
    static bool chanConnected[4] = { false, false, false, false };
    static bool chanDpdEnabled[4] = { false, false, false, false };
    static Uint32 lastProStickTick = 0;
    static KPADStatus kpad;

    Uint32 nowTick = SDL_GetTicks();
    if (lastProbeTick == 0 || (nowTick - lastProbeTick) >= 250) {
        lastProbeTick = nowTick;
        for (int ch = 0; ch < 4; ++ch) {
            WPADExtensionType ext = WPAD_EXT_CORE;
            if (WPADProbe((KPADChan)ch, &ext) == WPAD_ERROR_NONE) {
                chanConnected[ch] = true;
                bool isWiimote = (ext != WPAD_EXT_PRO_CONTROLLER &&
                                  ext != WPAD_EXT_CLASSIC &&
                                  ext != WPAD_EXT_MPLUS_CLASSIC);
                if (isWiimote && !chanDpdEnabled[ch]) {
                    KPADEnableDPD((KPADChan)ch);
                    KPADSetPosParam((KPADChan)ch, 0.05f, 0.5f);
                    chanDpdEnabled[ch] = true;
                }
            } else {
                chanConnected[ch] = false;
                chanDpdEnabled[ch] = false;
            }
        }
    }

    for (int ch = 0; ch < 4; ++ch) {
        if (!chanConnected[ch]) continue;
        int kread = KPADRead((KPADChan)ch, &kpad, 1);
        if (kread <= 0 || kpad.error != 0) continue;

        if (kpad.extensionType == WPAD_EXT_PRO_CONTROLLER) {
            uint32_t pt = kpad.pro.trigger;
            if (pt & WPAD_PRO_BUTTON_UP)    moveListSelection(-1);
            if (pt & WPAD_PRO_BUTTON_DOWN)  moveListSelection(1);
            if (pt & WPAD_PRO_BUTTON_LEFT)  moveListSelection(-VIS_ROWS);
            if (pt & WPAD_PRO_BUTTON_RIGHT) moveListSelection(VIS_ROWS);
            if (pt & WPAD_PRO_BUTTON_L)     { if (!m_showWelcome) switchTab((AppTab)(((int)m_tab + 2) % 3)); }
            if (pt & WPAD_PRO_BUTTON_R)     { if (!m_showWelcome) switchTab((AppTab)(((int)m_tab + 1) % 3)); }
            if (pt & WPAD_PRO_BUTTON_A)     handleActionA();
            if (pt & WPAD_PRO_BUTTON_B)     handleActionB();
            if (pt & WPAD_PRO_BUTTON_X)     handleActionX();
            if (pt & WPAD_PRO_BUTTON_Y)     { if (!m_showWelcome) switchTab(AppTab::Credits); }
            if (pt & WPAD_PRO_BUTTON_PLUS)  { bootLog("[UI] + pressed (Pro), exiting"); m_running = false; }
            if (pt & WPAD_PRO_BUTTON_MINUS) m_audio.toggleBgmMute();

            if (nowTick - lastProStickTick >= 150) {
                if (kpad.pro.leftStick.y > 0.55f)       { moveListSelection(-1); lastProStickTick = nowTick; }
                else if (kpad.pro.leftStick.y < -0.55f) { moveListSelection(1);  lastProStickTick = nowTick; }
                else if (kpad.pro.leftStick.x < -0.65f) { moveListSelection(-VIS_ROWS); lastProStickTick = nowTick; }
                else if (kpad.pro.leftStick.x > 0.65f)  { moveListSelection(VIS_ROWS);  lastProStickTick = nowTick; }
            }
        } else if (kpad.extensionType == WPAD_EXT_CLASSIC || kpad.extensionType == WPAD_EXT_MPLUS_CLASSIC) {
            uint32_t ct = kpad.classic.trigger;
            if (ct & WPAD_CLASSIC_BUTTON_UP)    moveListSelection(-1);
            if (ct & WPAD_CLASSIC_BUTTON_DOWN)  moveListSelection(1);
            if (ct & WPAD_CLASSIC_BUTTON_LEFT)  moveListSelection(-VIS_ROWS);
            if (ct & WPAD_CLASSIC_BUTTON_RIGHT) moveListSelection(VIS_ROWS);
            if (ct & WPAD_CLASSIC_BUTTON_L)     { if (!m_showWelcome) switchTab((AppTab)(((int)m_tab + 2) % 3)); }
            if (ct & WPAD_CLASSIC_BUTTON_R)     { if (!m_showWelcome) switchTab((AppTab)(((int)m_tab + 1) % 3)); }
            if (ct & WPAD_CLASSIC_BUTTON_A)     handleActionA();
            if (ct & WPAD_CLASSIC_BUTTON_B)     handleActionB();
            if (ct & WPAD_CLASSIC_BUTTON_X)     handleActionX();
            if (ct & WPAD_CLASSIC_BUTTON_Y)     { if (!m_showWelcome) switchTab(AppTab::Credits); }
            if (ct & WPAD_CLASSIC_BUTTON_PLUS)  { bootLog("[UI] + pressed (Classic), exiting"); m_running = false; }
            if (ct & WPAD_CLASSIC_BUTTON_MINUS) m_audio.toggleBgmMute();
        } else {
            // Core Wii Remote (with or without Nunchuk / MotionPlus) + IR Sensor Bar Pointer
            bool hasPtr = (kpad.posValid != 0);
            if (hasPtr) {
                int rawX = (int)((kpad.pos.x + 1.0f) * 0.5f * (float)SCREEN_W);
                int rawY = (int)((kpad.pos.y + 1.0f) * 0.5f * (float)SCREEN_H);
                rawX = std::max(0, std::min(SCREEN_W - 1, rawX));
                rawY = std::max(0, std::min(SCREEN_H - 1, rawY));
                // Smooth low-pass filter so cursor feels silky like the real Wii Menu
                m_ptrX = m_ptrVisible ? (m_ptrX * 2 + rawX * 3) / 5 : rawX;
                m_ptrY = m_ptrVisible ? (m_ptrY * 2 + rawY * 3) / 5 : rawY;
                m_ptrVisible = true;
                m_ptrLastSeen = nowTick;
            }

            uint32_t wt = kpad.trigger;
            if (wt & WPAD_BUTTON_UP)    moveListSelection(-1);
            if (wt & WPAD_BUTTON_DOWN)  moveListSelection(1);
            if (wt & WPAD_BUTTON_LEFT)  moveListSelection(-VIS_ROWS);
            if (wt & WPAD_BUTTON_RIGHT) moveListSelection(VIS_ROWS);
            if (wt & WPAD_BUTTON_A) {
                if (m_ptrVisible && (nowTick - m_ptrLastSeen < 500)) {
                    if (!handlePointerClick(m_ptrX, m_ptrY)) {
                        handleActionA();
                    }
                } else {
                    handleActionA();
                }
            }
            if (wt & WPAD_BUTTON_B)     handleActionB();
            if (wt & WPAD_BUTTON_1)     handleActionX();
            if (wt & WPAD_BUTTON_2)     { if (!m_showWelcome) switchTab((AppTab)(((int)m_tab + 1) % 3)); }
            if (wt & WPAD_BUTTON_PLUS)  { bootLog("[UI] + pressed (Wiimote), exiting"); m_running = false; }
            if (wt & WPAD_BUTTON_MINUS) m_audio.toggleBgmMute();
        }
    }

    // Hide pointer after 1.5s without sensor bar sight
    if (m_ptrVisible && (nowTick - m_ptrLastSeen > 1500)) {
        m_ptrVisible = false;
    }
#endif

    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        if (ev.type == SDL_QUIT) {
            if (m_running) bootLog("[UI] SDL_QUIT received (HOME/ProcUI exit), leaving run loop");
            m_running = false;
#ifndef __WIIU__
        } else if (ev.type == SDL_JOYBUTTONDOWN) {
            switch (ev.jbutton.button) {
                case 0:  handleActionA(); break;
                case 1:  handleActionB(); break;
                case 2:  handleActionX(); break;
                case 3:  if (!m_showWelcome) switchTab(AppTab::Credits); break;
                case 4:  if (!m_showWelcome) switchTab((AppTab)(((int)m_tab + 2) % 3)); break;
                case 5:  if (!m_showWelcome) switchTab((AppTab)(((int)m_tab + 1) % 3)); break;
                case 10: bootLog("[UI] + pressed (SDL joy), exiting"); m_running = false; break;
                case 12: moveListSelection(-VIS_ROWS); break;
                case 13: moveListSelection(-1); break;
                case 14: moveListSelection(VIS_ROWS); break;
                case 15: moveListSelection(1); break;
            }
        } else if (ev.type == SDL_CONTROLLERBUTTONDOWN) {
            switch (ev.cbutton.button) {
                case SDL_CONTROLLER_BUTTON_DPAD_LEFT:  moveListSelection(-VIS_ROWS); break;
                case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: moveListSelection(VIS_ROWS); break;
                case SDL_CONTROLLER_BUTTON_DPAD_UP:    moveListSelection(-1); break;
                case SDL_CONTROLLER_BUTTON_DPAD_DOWN:  moveListSelection(1); break;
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
                    bootLog("[UI] START pressed (SDL controller), exiting");
                    m_running = false;
                    break;
            }
#endif
        } else if (ev.type == SDL_KEYDOWN) {
            switch (ev.key.keysym.sym) {
                case SDLK_LEFT:   moveListSelection(-VIS_ROWS); break;
                case SDLK_RIGHT:  moveListSelection(VIS_ROWS); break;
                case SDLK_UP:     moveListSelection(-1); break;
                case SDLK_DOWN:   moveListSelection(1); break;
                case SDLK_RETURN:
                case SDLK_SPACE:  handleActionA(); break;
                case SDLK_BACKSPACE: handleActionB(); break;
                case SDLK_ESCAPE: bootLog("[UI] ESC pressed, exiting"); m_running = false; break;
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
        if (m_textCache.size() > 1200) {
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

    // Leave top-left (x: 0..330) completely clear for Aroma FPS/battery/clock HUD
    if (m_iconTex) {
        SDL_Rect r{ 340, 16, 36, 36 };
        SDL_RenderCopy(m_renderer, m_iconTex, nullptr, &r);
    }
    drawText(m_fontTitle, "LoaderThemes", 386, 18, COL_TEXT);

    const char* labels[3] = { "Theme Store", "Installed", "Credits" };
    drawSharpBox(576, 12, 396, 44, COL_SURFACE, COL_BORDER);
    for (int i = 0; i < 3; ++i) {
        int tx = 578 + i * 131;
        bool active = ((int)m_tab == i);
        if (active) {
            fillRectRGBA(m_renderer, tx, 14, 130, 40, COL_ACCENT.r, COL_ACCENT.g, COL_ACCENT.b, 255);
        }
        drawText(m_fontBody, labels[i], tx + 65, 24, active ? SDL_Color{255,255,255,255} : COL_TEXT_MUTED, 0, true);
    }

    std::string act = m_mgr->activeThemFile().empty() ? "None" : m_mgr->activeThemFile();
    if (act.size() > 18) act = act.substr(0, 15) + "...";
    drawSharpBox(992, 15, 256, 38, COL_SURFACE, {66, 133, 244, 120});
    drawText(m_fontCaption, "Active: " + act, 1120, 26, COL_ACCENT_HI, 0, true);
}

void LoaderThemesUI::renderTwoPane(const std::vector<ThemeEntry>& list, int& idx, int& scroll, bool isStore) {
    if (list.empty()) {
        drawSharpBox(32, 86, 1216, 588, COL_SURFACE, COL_BORDER);
        drawText(m_fontHeading, isStore ? "No bundled themes found." : "No themes found on SD card.",
                 640, 356, COL_TEXT, 0, true);
        drawText(m_fontBody, "Check sd:/apps/usbloader_gx/theme/ or install from Theme Store.",
                 640, 390, COL_TEXT_MUTED, 0, true);
        return;
    }

    if (idx >= (int)list.size()) idx = (int)list.size() - 1;
    if (idx < 0) idx = 0;
    if (scroll > idx) scroll = idx;
    if (scroll + VIS_ROWS <= idx) scroll = idx - VIS_ROWS + 1;

    // 1. Left Compact List Pane (Google Material 3 Two-Pane, 0px sharp corners)
    int end = std::min((int)list.size(), scroll + VIS_ROWS);
    for (int i = scroll; i < end; ++i) {
        int row = i - scroll;
        int ry = LIST_Y + row * (ROW_H + ROW_GAP);
        bool sel = (i == idx);

        drawSharpBox(LIST_X, ry, LIST_W, ROW_H, sel ? COL_SURFACE_HI : COL_SURFACE, sel ? COL_ACCENT : COL_BORDER);
        if (sel) {
            // Crisp Google Blue left indicator bar
            fillRectRGBA(m_renderer, LIST_X, ry, 4, ROW_H, COL_ACCENT.r, COL_ACCENT.g, COL_ACCENT.b, 255);
        }

        const ThemeEntry& t = list[i];
        std::string title = t.title;
        if (title.size() > 22) title = title.substr(0, 19) + "...";
        drawText(m_fontBody, title, LIST_X + 16, ry + 12, sel ? SDL_Color{255,255,255,255} : COL_TEXT);

        std::string author = "by " + t.author;
        if (author.size() > 24) author = author.substr(0, 21) + "...";
        drawText(m_fontCaption, author, LIST_X + 16, ry + 36, COL_TEXT_MUTED);

        if (t.isActive) {
            drawSharpBox(LIST_X + LIST_W - 76, ry + 20, 64, 24, COL_EMERALD, { 129, 201, 149, 255 });
            drawText(m_fontCaption, "ACTIVE", LIST_X + LIST_W - 44, ry + 24, { 255, 255, 255, 255 }, 0, true);
        } else if (t.isInstalled && isStore) {
            drawSharpBox(LIST_X + LIST_W - 88, ry + 20, 76, 24, COL_ACCENT, COL_ACCENT_HI);
            drawText(m_fontCaption, "INSTALLED", LIST_X + LIST_W - 50, ry + 24, { 255, 255, 255, 255 }, 0, true);
        }
    }

    // 2. Right Full-Height Live Preview & Install Panel
    const ThemeEntry& cur = list[idx];
    drawSharpBox(PANE_X, PANE_Y, PANE_W, PANE_H, COL_SURFACE, COL_BORDER);

    // Widescreen preview image inside right pane (debounced + fast 480x270 JPEG for 59.9 FPS lock)
    drawSharpBox(PANE_X + 24, PANE_Y + 20, PANE_W - 48, 356, { 16, 17, 20, 255 }, COL_BORDER);
    SDL_Texture* prevTex = nullptr;
    if (!cur.previewPath.empty()) {
        auto cit = m_thumbCache.find(cur.previewPath);
        if (cit != m_thumbCache.end()) {
            prevTex = cit->second;
        } else if (SDL_GetTicks() - m_lastScrollTick >= 120) {
            prevTex = getThumbTexture(cur.previewPath);
        }
    }
    if (prevTex) {
        SDL_Rect pr{ PANE_X + 25, PANE_Y + 21, PANE_W - 50, 354 };
        SDL_RenderCopy(m_renderer, prevTex, nullptr, &pr);
    } else if (cur.previewPath.empty()) {
        drawText(m_fontHeading, "No Preview Image Available", PANE_X + PANE_W / 2, PANE_Y + 188, COL_TEXT_MUTED, 0, true);
    } else {
        drawText(m_fontCaption, "Loading preview...", PANE_X + PANE_W / 2, PANE_Y + 190, COL_TEXT_MUTED, 0, true);
    }

    // Theme counter badge
    std::string countStr = std::to_string(idx + 1) + " / " + std::to_string(list.size());
    drawSharpBox(PANE_X + PANE_W - 116, PANE_Y + 392, 92, 28, COL_TOPBAR, COL_BORDER);
    drawText(m_fontCaption, countStr, PANE_X + PANE_W - 70, PANE_Y + 398, COL_TEXT_MUTED, 0, true);

    // Metadata
    std::string pTitle = cur.title;
    if (pTitle.size() > 38) pTitle = pTitle.substr(0, 35) + "...";
    drawText(m_fontTitle, pTitle, PANE_X + 24, PANE_Y + 390, COL_TEXT);
    drawText(m_fontBody, "Creator: " + cur.author + "   •   Version: " + cur.version, PANE_X + 24, PANE_Y + 426, COL_TEXT_MUTED, 680);

    std::string srcLine = "Source: " + (cur.source.empty() ? "Local SD Card" : cur.source);
    if (srcLine.size() > 86) srcLine = srcLine.substr(0, 83) + "...";
    drawText(m_fontCaption, srcLine, PANE_X + 24, PANE_Y + 454, COL_ACCENT_HI);
    drawText(m_fontCaption, "Install Path: sd:/apps/usbloader_gx/theme/" + cur.themFile, PANE_X + 24, PANE_Y + 474, COL_TEXT_MUTED);

    // Primary & Secondary Sharp Action Buttons (cleanly above toast area)
    if (isStore) {
        drawSharpBox(432, 580, 310, 44, COL_ACCENT, COL_ACCENT_HI);
        drawText(m_fontBody, cur.isInstalled ? "Reinstall & Activate  (A)" : "Install & Activate  (A)",
                 587, 593, { 255, 255, 255, 255 }, 0, true);

        drawSharpBox(760, 580, 260, 44, COL_SURFACE_HI, COL_BORDER);
        drawText(m_fontBody, "Activate Only  (X)", 890, 593, cur.isInstalled ? COL_TEXT : COL_TEXT_MUTED, 0, true);
    } else {
        drawSharpBox(432, 580, 310, 44, COL_EMERALD, { 129, 201, 149, 255 });
        drawText(m_fontBody, cur.isActive ? "Currently Active  (A)" : "Set Active Theme  (A)",
                 587, 593, { 255, 255, 255, 255 }, 0, true);

        drawSharpBox(760, 580, 260, 44, COL_SURFACE_HI, COL_BORDER);
        drawText(m_fontBody, "Refresh SD List  (X)", 890, 593, COL_TEXT, 0, true);
    }

    drawText(m_fontCaption, "Up/Down: Browse  •  A: Install  •  L/R or 2: Tab  •  -: Mute BGM  •  +: Exit",
             640, 690, COL_TEXT_MUTED, 0, true);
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
    drawSharpBox(340, 634, 600, 38, fill, bord);
    drawText(m_fontBody, m_toastMsg, 640, 643, {255, 255, 255, 255}, 0, true, false);
}

void LoaderThemesUI::renderPointer() {
    if (!m_ptrVisible || !m_cursorTex) return;
    SDL_Rect dst{ m_ptrX, m_ptrY, 32, 36 };
    SDL_RenderCopy(m_renderer, m_cursorTex, nullptr, &dst);
}

void LoaderThemesUI::render() {
    SDL_SetRenderDrawColor(m_renderer, COL_BG.r, COL_BG.g, COL_BG.b, 255);
    SDL_RenderClear(m_renderer);

    renderTopBar();

    if (m_tab == AppTab::Store) {
        renderTwoPane(m_mgr->catalogThemes(), m_storeIdx, m_storeScroll, true);
    } else if (m_tab == AppTab::Installed) {
        renderTwoPane(m_mgr->installedThemes(), m_instIdx, m_instScroll, false);
    } else {
        renderCreditsView(false);
    }

    if (m_showWelcome) {
        renderCreditsView(true);
    }

    renderProgressOverlay();
    renderToast();
    renderPointer();

    SDL_RenderPresent(m_renderer);
}
