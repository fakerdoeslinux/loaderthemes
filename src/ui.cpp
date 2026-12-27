#include "ui.hpp"
#include <SDL2/SDL_image.h>
#include <algorithm>
#include <cstdio>
#ifdef __WIIU__
#include <vpad/input.h>
#endif

static const int SCREEN_W = 1280;
static const int SCREEN_H = 720;
static const int SIDEBAR_W = 224;
static const int GRID_COLS = 3;
static const int GRID_VIS_ROWS = 2;
static const int CARD_W = 318;
static const int CARD_H = 242;
static const int CARD_GAP_X = 20;
static const int CARD_GAP_Y = 20;
static const int GRID_X = SIDEBAR_W + 30;
static const int GRID_Y = 104;

static SDL_Texture* loadTex(SDL_Renderer* r, const std::string& path) {
    SDL_Surface* s = IMG_Load(path.c_str());
    if (!s) return nullptr;
    SDL_Texture* t = SDL_CreateTextureFromSurface(r, s);
    SDL_FreeSurface(s);
    return t;
}

static void bootLog(const char* msg) {
    FILE* f = fopen("sd:/wiiu/apps/loaderthemes_boot.log", "a");
    if (!f) f = fopen("fs:/vol/external01/wiiu/apps/loaderthemes_boot.log", "a");
    if (f) {
        fprintf(f, "%s\n", msg);
        fflush(f);
        fclose(f);
    }
}

bool ThemeirUI::init(ThemeManager* mgr) {
    m_mgr = mgr;
    m_lastError.clear();
    bootLog("[UI] Starting SDL_Init(SDL_INIT_VIDEO)...");

    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        m_lastError = std::string("SDL_Init(VIDEO) failed: ") + SDL_GetError();
        bootLog(m_lastError.c_str());
        return false;
    }

    // Initialize input subsystems separately so a failure never aborts video startup
#ifndef __WIIU__
    if (SDL_InitSubSystem(SDL_INIT_JOYSTICK) != 0) {
        bootLog((std::string("[UI] WARN joystick: ") + SDL_GetError()).c_str());
    }
    if (SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) != 0) {
        bootLog((std::string("[UI] WARN gamecontroller: ") + SDL_GetError()).c_str());
    }
#else
    // On Wii U we poll the GamePad directly via VPADRead(). Avoid SDL joystick/
    // controller subsystems to prevent duplicate input events.
    (void)m_pad;
    (void)m_joy;
#endif

    int imgFlags = IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);
    if ((imgFlags & IMG_INIT_PNG) == 0) {
        bootLog((std::string("[UI] WARN IMG_Init: ") + IMG_GetError()).c_str());
    }
    if (TTF_Init() != 0) {
        bootLog((std::string("[UI] WARN TTF_Init: ") + TTF_GetError()).c_str());
    }

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");

    // Use 0 (not SDL_WINDOW_FULLSCREEN_DESKTOP) for Wii U wiiu-sdl2 compatibility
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

#ifndef __WIIU__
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
    m_fontTitle   = TTF_OpenFont((cr + "/fonts/Inter-Bold.ttf").c_str(), 26);
    m_fontHeading = TTF_OpenFont((cr + "/fonts/Inter-SemiBold.ttf").c_str(), 18);
    m_fontBody    = TTF_OpenFont((cr + "/fonts/Inter-Medium.ttf").c_str(), 15);
    m_fontCaption = TTF_OpenFont((cr + "/fonts/Inter-Regular.ttf").c_str(), 13);
    if (!m_fontTitle) bootLog((std::string("[UI] WARN fontTitle missing: ") + TTF_GetError()).c_str());

    m_bgTex       = loadTex(m_renderer, cr + "/images/bg_gradient.png");
    m_iconTex     = loadTex(m_renderer, cr + "/images/app_icon.png");
    m_miiFakerTex = loadTex(m_renderer, cr + "/images/mii_fakerhog.png");
    m_miiAveryTex = loadTex(m_renderer, cr + "/images/mii_avery.png");
    m_deepmindTex = loadTex(m_renderer, cr + "/images/deepmind_logo.png");
    m_openbotTex  = loadTex(m_renderer, cr + "/images/openbot_logo.png");
    bootLog("[UI] Init complete!");

    return true;
}

void ThemeirUI::shutdown() {
    for (auto& kv : m_textCache) {
        if (kv.second.tex) SDL_DestroyTexture(kv.second.tex);
    }
    m_textCache.clear();

    for (auto& kv : m_thumbCache) {
        if (kv.second) SDL_DestroyTexture(kv.second);
    }
    m_thumbCache.clear();
    clearRoundCache();

    if (m_bgTex) SDL_DestroyTexture(m_bgTex);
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

void ThemeirUI::run() {
    while (m_running) {
        handleEvents();
        render();
    }
}

void ThemeirUI::showToast(const std::string& msg, bool isError) {
    m_toastMsg = msg;
    m_toastError = isError;
    m_toastUntil = SDL_GetTicks() + 3400;
}

void ThemeirUI::switchTab(AppTab t) {
    m_tab = t;
    m_showDetail = false;
}

void ThemeirUI::clearThumbCache() {
    for (auto& kv : m_thumbCache) {
        if (kv.second) SDL_DestroyTexture(kv.second);
    }
    m_thumbCache.clear();
}

SDL_Texture* ThemeirUI::getThumbTexture(const std::string& path) {
    if (path.empty()) return nullptr;
    auto it = m_thumbCache.find(path);
    if (it != m_thumbCache.end()) return it->second;

    // Bound VRAM usage: previews are large textures. Keep a small LRU-ish cap by
    // clearing when we exceed a safe number for Wii U.
    if (m_thumbCache.size() >= 12) {
        clearThumbCache();
    }

    SDL_Texture* tex = loadTex(m_renderer, path);
    m_thumbCache[path] = tex; // cache even nullptr to avoid repeated load attempts
    return tex;
}

void ThemeirUI::moveGridSelection(int dCol, int dRow) {
    if (m_showWelcome || m_showDetail || m_tab == AppTab::Credits) return;
    const auto& list = (m_tab == AppTab::Store) ? m_mgr->catalogThemes() : m_mgr->installedThemes();
    if (list.empty()) return;
    int& idx = (m_tab == AppTab::Store) ? m_storeIdx : m_instIdx;
    int& scrollRow = (m_tab == AppTab::Store) ? m_storeScrollRow : m_instScrollRow;

    int newIdx = idx + dCol + dRow * GRID_COLS;
    newIdx = std::max(0, std::min((int)list.size() - 1, newIdx));
    idx = newIdx;

    int row = idx / GRID_COLS;
    if (row < scrollRow) scrollRow = row;
    if (row >= scrollRow + GRID_VIS_ROWS) scrollRow = row - GRID_VIS_ROWS + 1;
}

void ThemeirUI::handleActionA() {
    if (m_installing) return;
    if (m_showWelcome) {
        m_showWelcome = false;
        return;
    }
    if (m_tab == AppTab::Credits) return;

    const auto& list = (m_tab == AppTab::Store) ? m_mgr->catalogThemes() : m_mgr->installedThemes();
    int idx = (m_tab == AppTab::Store) ? m_storeIdx : m_instIdx;
    if (idx < 0 || idx >= (int)list.size()) return;

    // First press A opens UTheme/Themiify-style detail preview drawer; second press installs/activates
    if (!m_showDetail) {
        m_showDetail = true;
        return;
    }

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
        m_showDetail = false;
        if (ok) {
            showToast("Installed & activated \"" + t.title + "\"!", false);
        } else {
            showToast(err.empty() ? "Install failed." : err, true);
        }
    } else {
        std::string err;
        m_showDetail = false;
        if (m_mgr->activateTheme(t.themFile, err)) {
            showToast("Activated \"" + t.title + "\" in GXGlobal.cfg", false);
        } else {
            showToast(err, true);
        }
    }
}

void ThemeirUI::handleActionB() {
    if (m_showWelcome) {
        m_showWelcome = false;
    } else if (m_showDetail) {
        m_showDetail = false;
    } else if (m_tab != AppTab::Store) {
        switchTab(AppTab::Store);
    }
}

void ThemeirUI::handleActionX() {
    if (m_installing || m_showWelcome) return;
    if (m_tab == AppTab::Store) {
        const auto& list = m_mgr->catalogThemes();
        if (m_storeIdx < 0 || m_storeIdx >= (int)list.size()) return;
        const ThemeEntry& t = list[m_storeIdx];
        if (!t.isInstalled) {
            showToast("Install this theme first with A.", true);
            return;
        }
        std::string err;
        m_showDetail = false;
        if (m_mgr->activateTheme(t.themFile, err)) {
            showToast("Activated \"" + t.title + "\"!", false);
        } else {
            showToast(err, true);
        }
    } else if (m_tab == AppTab::Installed) {
        m_mgr->refreshAll();
        showToast("Refreshed SD card themes.", false);
    }
}

void ThemeirUI::handleTouch(int x, int y) {
    if (m_showWelcome) {
        if (x >= 480 && x <= 800 && y >= 548 && y <= 608) {
            m_showWelcome = false;
        }
        return;
    }

    if (m_showDetail) {
        // Detail modal buttons
        if (x >= 290 && x <= 570 && y >= 566 && y <= 616) {
            handleActionA();
        } else if (x >= 590 && x <= 800 && y >= 566 && y <= 616) {
            handleActionX();
        } else if (x >= 820 && x <= 990 && y >= 566 && y <= 616) {
            m_showDetail = false;
        } else if (x < 240 || x > 1040 || y < 80 || y > 640) {
            m_showDetail = false;
        }
        return;
    }

    // Left sidebar navigation
    if (x >= 16 && x <= SIDEBAR_W - 16) {
        if (y >= 116 && y < 170) { switchTab(AppTab::Store); return; }
        if (y >= 176 && y < 230) { switchTab(AppTab::Installed); return; }
        if (y >= 236 && y < 290) { switchTab(AppTab::Credits); return; }
    }

    if (m_tab == AppTab::Credits) return;

    // Visual card grid hit testing
    const auto& list = (m_tab == AppTab::Store) ? m_mgr->catalogThemes() : m_mgr->installedThemes();
    int& idx = (m_tab == AppTab::Store) ? m_storeIdx : m_instIdx;
    int& scrollRow = (m_tab == AppTab::Store) ? m_storeScrollRow : m_instScrollRow;

    for (int r = 0; r < GRID_VIS_ROWS; ++r) {
        for (int c = 0; c < GRID_COLS; ++c) {
            int i = (scrollRow + r) * GRID_COLS + c;
            if (i < 0 || i >= (int)list.size()) continue;
            int cx = GRID_X + c * (CARD_W + CARD_GAP_X);
            int cy = GRID_Y + r * (CARD_H + CARD_GAP_Y);
            if (x >= cx && x <= cx + CARD_W && y >= cy && y <= cy + CARD_H) {
                idx = i;
                m_showDetail = true;
                return;
            }
        }
    }
}

void ThemeirUI::handleEvents() {
#ifdef __WIIU__
    // Direct Wii U GamePad polling for instant button & touch response.
    // We intentionally do NOT also consume SDL joystick/controller events on Wii U
    // because wiiu-sdl2 can report the same GamePad press through SDL, causing
    // double actions (e.g. A opening and immediately confirming).
    static bool lastTouch = false;
    VPADStatus vpad;
    VPADReadError vpadErr = VPAD_READ_SUCCESS;
    int readCount = VPADRead(VPAD_CHAN_0, &vpad, 1, &vpadErr);
    if (readCount > 0 && vpadErr == VPAD_READ_SUCCESS) {
        if (!m_installing) {
            uint32_t trig = vpad.trigger;
            if (trig & VPAD_BUTTON_LEFT)  moveGridSelection(-1, 0);
            if (trig & VPAD_BUTTON_RIGHT) moveGridSelection(1, 0);
            if (trig & VPAD_BUTTON_UP)    moveGridSelection(0, -1);
            if (trig & VPAD_BUTTON_DOWN)  moveGridSelection(0, 1);
            if (trig & VPAD_BUTTON_L) {
                if (!m_showWelcome && !m_showDetail) switchTab((AppTab)(((int)m_tab + 2) % 3));
            }
            if (trig & VPAD_BUTTON_R) {
                if (!m_showWelcome && !m_showDetail) switchTab((AppTab)(((int)m_tab + 1) % 3));
            }
            if (trig & VPAD_BUTTON_A)     handleActionA();
            if (trig & VPAD_BUTTON_B)     handleActionB();
            if (trig & VPAD_BUTTON_X)     handleActionX();
            if (trig & VPAD_BUTTON_Y) {
                if (!m_showWelcome) switchTab(AppTab::Credits);
            }
            if (trig & VPAD_BUTTON_PLUS)  m_running = false;

            bool touching = (vpad.tpNormal.touched != 0) && (vpad.tpNormal.validity == VPAD_VALID);
            if (touching && !lastTouch) {
                VPADTouchData cal;
                VPADGetTPCalibratedPoint(VPAD_CHAN_0, &cal, &vpad.tpNormal);
                int tx = (int)cal.x;
                int ty = (int)cal.y;
                // VPAD calibrated coordinates map to the 1280x720 GamePad screen.
                if (tx >= 0 && tx < SCREEN_W && ty >= 0 && ty < SCREEN_H) {
                    handleTouch(tx, ty);
                }
            }
            lastTouch = touching;
        } else {
            // Ignore inputs while install is in progress.
            lastTouch = (vpad.tpNormal.touched != 0);
        }
    }
#endif

    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        if (ev.type == SDL_QUIT || ev.type == SDL_APP_TERMINATING) {
            m_running = false;
            continue;
        }

#ifdef __WIIU__
        // On Wii U, VPAD is the authoritative input source. Drain SDL events but
        // don't act on them to avoid duplicate triggers.
        continue;
#else
        if (m_installing) continue;

        if (ev.type == SDL_JOYBUTTONDOWN) {
            // Fallback for Pro Controller / Classic Controller / Wiimote
            switch (ev.jbutton.button) {
                case 0:  handleActionA(); break;
                case 1:  handleActionB(); break;
                case 2:  handleActionX(); break;
                case 3:  if (!m_showWelcome) switchTab(AppTab::Credits); break;
                case 4:  if (!m_showWelcome && !m_showDetail) switchTab((AppTab)(((int)m_tab + 2) % 3)); break;
                case 5:  if (!m_showWelcome && !m_showDetail) switchTab((AppTab)(((int)m_tab + 1) % 3)); break;
                case 10: m_running = false; break;
                case 12: moveGridSelection(-1, 0); break;
                case 13: moveGridSelection(0, -1); break;
                case 14: moveGridSelection(1, 0); break;
                case 15: moveGridSelection(0, 1); break;
            }
        } else if (ev.type == SDL_CONTROLLERBUTTONDOWN) {
            switch (ev.cbutton.button) {
                case SDL_CONTROLLER_BUTTON_DPAD_LEFT:  moveGridSelection(-1, 0); break;
                case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: moveGridSelection(1, 0); break;
                case SDL_CONTROLLER_BUTTON_DPAD_UP:    moveGridSelection(0, -1); break;
                case SDL_CONTROLLER_BUTTON_DPAD_DOWN:  moveGridSelection(0, 1); break;
                case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:
                    if (!m_showWelcome && !m_showDetail) switchTab((AppTab)(((int)m_tab + 2) % 3));
                    break;
                case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:
                    if (!m_showWelcome && !m_showDetail) switchTab((AppTab)(((int)m_tab + 1) % 3));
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
                case SDLK_LEFT:   moveGridSelection(-1, 0); break;
                case SDLK_RIGHT:  moveGridSelection(1, 0); break;
                case SDLK_UP:     moveGridSelection(0, -1); break;
                case SDLK_DOWN:   moveGridSelection(0, 1); break;
                case SDLK_RETURN:
                case SDLK_SPACE:  handleActionA(); break;
                case SDLK_BACKSPACE: handleActionB(); break;
                case SDLK_ESCAPE: m_running = false; break;
            }
        } else if (ev.type == SDL_FINGERDOWN) {
            handleTouch((int)(ev.tfinger.x * SCREEN_W), (int)(ev.tfinger.y * SCREEN_H));
        } else if (ev.type == SDL_MOUSEBUTTONDOWN) {
            handleTouch(ev.button.x, ev.button.y);
        }
#endif
    }
}

void ThemeirUI::drawTextUncached(TTF_Font* font, const std::string& text, int x, int y, SDL_Color col, int maxW, bool centerX) {
    if (!font || text.empty()) return;
    SDL_Surface* surf = (maxW > 0)
        ? TTF_RenderUTF8_Blended_Wrapped(font, text.c_str(), col, (Uint32)maxW)
        : TTF_RenderUTF8_Blended(font, text.c_str(), col);
    if (!surf) return;
    SDL_Texture* tex = SDL_CreateTextureFromSurface(m_renderer, surf);
    SDL_Rect dst{ centerX ? (x - surf->w / 2) : x, y, surf->w, surf->h };
    SDL_FreeSurface(surf);
    if (!tex) return;
    SDL_RenderCopy(m_renderer, tex, nullptr, &dst);
    SDL_DestroyTexture(tex);
}

void ThemeirUI::drawText(TTF_Font* font, const std::string& text, int x, int y, SDL_Color col, int maxW, bool centerX, bool cache) {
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
        // Keep cache bounded. Clear when large to avoid unbounded VRAM growth.
        if (m_textCache.size() > 512) {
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

void ThemeirUI::clearRoundCache() {
    for (auto& kv : m_roundCache) {
        if (kv.second) SDL_DestroyTexture(kv.second);
    }
    m_roundCache.clear();
}

SDL_Texture* ThemeirUI::getRoundedTexture(int w, int h, int rad, SDL_Color fill, SDL_Color border) {
    if (w <= 0 || h <= 0 || rad <= 0) return nullptr;
    if (rad > w / 2) rad = w / 2;
    if (rad > h / 2) rad = h / 2;

    char keyBuf[128];
    snprintf(keyBuf, sizeof(keyBuf), "%d|%d|%d|%u|%u|%u|%u|%u|%u|%u|%u",
             w, h, rad, fill.r, fill.g, fill.b, fill.a,
             border.r, border.g, border.b, border.a);
    std::string key = keyBuf;
    auto it = m_roundCache.find(key);
    if (it != m_roundCache.end()) return it->second;

    if (m_roundCache.size() >= 64) clearRoundCache();

    SDL_Surface* surf = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_RGBA8888);
    if (!surf) return nullptr;

    auto insideRounded = [&](int px, int py, int r) -> bool {
        if (r <= 0) return true;
        int cx = (px < r) ? r : ((px >= w - r) ? w - r - 1 : px);
        int cy = (py < r) ? r : ((py >= h - r) ? h - r - 1 : py);
        int dx = px - cx;
        int dy = py - cy;
        return dx * dx + dy * dy <= r * r;
    };

    Uint32* pixels = (Uint32*)surf->pixels;
    for (int py = 0; py < h; ++py) {
        for (int px = 0; px < w; ++px) {
            Uint32 col = 0;
            if (insideRounded(px, py, rad)) {
                bool edge = (px == 0 || py == 0 || px == w - 1 || py == h - 1 ||
                             !insideRounded(px - 1, py, rad) ||
                             !insideRounded(px + 1, py, rad) ||
                             !insideRounded(px, py - 1, rad) ||
                             !insideRounded(px, py + 1, rad));
                SDL_Color c = edge ? border : fill;
                col = ((Uint32)c.r << 24) | ((Uint32)c.g << 16) |
                      ((Uint32)c.b << 8)  | (Uint32)c.a;
            }
            pixels[py * surf->pitch / 4 + px] = col;
        }
    }

    SDL_Texture* tex = SDL_CreateTextureFromSurface(m_renderer, surf);
    SDL_FreeSurface(surf);
    if (tex) SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
    m_roundCache[key] = tex;
    return tex;
}

void ThemeirUI::drawGlassCard(int x, int y, int w, int h, int rad, SDL_Color fill, SDL_Color border) {
    SDL_Texture* tex = getRoundedTexture(w, h, rad, fill, border);
    if (tex) {
        SDL_Rect rc{ x, y, w, h };
        SDL_RenderCopy(m_renderer, tex, nullptr, &rc);
        return;
    }
    // Fallback when rounded texture cannot be created.
    fillRectRGBA(m_renderer, x, y, w, h, fill.r, fill.g, fill.b, fill.a);
    strokeRectRGBA(m_renderer, x, y, w, h, border.r, border.g, border.b, border.a);
}

void ThemeirUI::drawPill(int x, int y, int w, int h, SDL_Color fill, SDL_Color border) {
    drawGlassCard(x, y, w, h, h / 2, fill, border);
}

void ThemeirUI::renderSidebar() {
    fillRectRGBA(m_renderer, 0, 0, SIDEBAR_W, SCREEN_H, 10, 12, 18, 230);
    SDL_SetRenderDrawColor(m_renderer, 255, 255, 255, 24);
    SDL_RenderDrawLine(m_renderer, SIDEBAR_W, 0, SIDEBAR_W, SCREEN_H);

    if (m_iconTex) {
        SDL_Rect r{ 22, 26, 42, 42 };
        SDL_RenderCopy(m_renderer, m_iconTex, nullptr, &r);
    }
    drawText(m_fontTitle, "LoaderThemes", 74, 28, {248, 250, 255, 255});
    drawText(m_fontCaption, "GX Theme Manager", 74, 56, {136, 146, 166, 255});

    const char* labels[3] = { "Theme Store", "Installed", "Credits" };
    for (int i = 0; i < 3; ++i) {
        int by = 118 + i * 58;
        bool active = ((int)m_tab == i);
        SDL_Color fill = active ? SDL_Color{59, 130, 246, 235} : SDL_Color{255, 255, 255, 10};
        SDL_Color bord = active ? SDL_Color{147, 197, 253, 180} : SDL_Color{255, 255, 255, 16};
        drawGlassCard(18, by, SIDEBAR_W - 36, 46, 12, fill, bord);
        SDL_Color tc = active ? SDL_Color{255, 255, 255, 255} : SDL_Color{180, 188, 206, 255};
        drawText(m_fontBody, labels[i], 36, by + 13, tc);
    }

    // Bottom active theme status card
    drawGlassCard(18, SCREEN_H - 156, SIDEBAR_W - 36, 108, 14, {20, 24, 34, 235}, {56, 189, 248, 65});
    drawText(m_fontCaption, "ACTIVE THEME", 32, SCREEN_H - 142, {56, 189, 248, 255});
    std::string act = m_mgr->activeThemFile().empty() ? "None" : m_mgr->activeThemFile();
    if (act.size() > 19) act = act.substr(0, 16) + "...";
    drawText(m_fontBody, act, 32, SCREEN_H - 120, {245, 247, 252, 255});
    drawText(m_fontCaption, "sd:/apps/usbloader_gx/", 32, SCREEN_H - 90, {126, 136, 156, 255});
    drawText(m_fontCaption, "theme/", 32, SCREEN_H - 72, {126, 136, 156, 255});
    if (m_deepmindTex) {
        SDL_Rect dmSide{ 39, SCREEN_H - 36, 146, 20 };
        SDL_RenderCopy(m_renderer, m_deepmindTex, nullptr, &dmSide);
    }
}

void ThemeirUI::renderCardGrid(const std::vector<ThemeEntry>& list, int& idx, int& scrollRow, bool isStore) {
    // Top page header inside main content pane
    std::string heading = isStore ? "Theme Store" : "Installed Themes";
    std::string sub = isStore
        ? std::to_string(list.size()) + " curated themes ready to preview & install"
        : std::to_string(list.size()) + " themes found on sd:/apps/usbloader_gx/theme/";
    drawText(m_fontTitle, heading, GRID_X, 26, {248, 250, 255, 255});
    drawText(m_fontCaption, sub, GRID_X, 60, {148, 158, 178, 255});

    // Subtle control hint on right
    drawPill(SCREEN_W - 350, 34, 320, 34, {22, 26, 36, 210}, {255, 255, 255, 26});
    drawText(m_fontCaption, "A: Preview  •  L/R: Tabs  •  +: Exit", SCREEN_W - 190, 42, {180, 188, 206, 255}, 0, true);

    if (list.empty()) {
        drawGlassCard(GRID_X, GRID_Y, 994, 504, 20, {20, 23, 31, 210}, {255, 255, 255, 26});
        drawText(m_fontHeading, isStore ? "No bundled themes found." : "No themes on SD card.",
                 GRID_X + 497, 330, {215, 222, 235, 255}, 0, true);
        return;
    }

    if (idx >= (int)list.size()) idx = (int)list.size() - 1;
    if (idx < 0) idx = 0;
    int totalRows = ((int)list.size() + GRID_COLS - 1) / GRID_COLS;
    if (scrollRow >= totalRows) scrollRow = std::max(0, totalRows - GRID_VIS_ROWS);
    if (scrollRow < 0) scrollRow = 0;

    for (int r = 0; r < GRID_VIS_ROWS; ++r) {
        for (int c = 0; c < GRID_COLS; ++c) {
            int i = (scrollRow + r) * GRID_COLS + c;
            if (i < 0 || i >= (int)list.size()) continue;
            const ThemeEntry& t = list[i];

            int cx = GRID_X + c * (CARD_W + CARD_GAP_X);
            int cy = GRID_Y + r * (CARD_H + CARD_GAP_Y);
            bool sel = (i == idx);

            SDL_Color fill = sel ? SDL_Color{32, 40, 58, 245} : SDL_Color{20, 23, 32, 220};
            SDL_Color bord = sel ? SDL_Color{59, 130, 246, 255} : SDL_Color{255, 255, 255, 24};
            drawGlassCard(cx, cy, CARD_W, CARD_H, 16, fill, bord);
            if (sel) {
                strokeRectRGBA(m_renderer, cx - 1, cy - 1, CARD_W + 2, CARD_H + 2, 96, 165, 250, 220);
            }

            // Large visual thumbnail (Themiify/UTheme card style)
            drawGlassCard(cx + 10, cy + 10, CARD_W - 20, 158, 11, {8, 10, 15, 255}, {255, 255, 255, 18});
            SDL_Texture* thumb = getThumbTexture(t.previewPath);
            if (thumb) {
                SDL_Rect dst{ cx + 12, cy + 12, CARD_W - 24, 154 };
                SDL_RenderCopy(m_renderer, thumb, nullptr, &dst);
            } else {
                drawText(m_fontCaption, "No Preview", cx + CARD_W / 2, cy + 80, {120, 130, 150, 255}, 0, true);
            }

            // Card status pill overlaid at top-right of thumbnail
            if (t.isActive) {
                drawPill(cx + CARD_W - 92, cy + 18, 74, 24, {16, 185, 129, 225}, {167, 243, 208, 220});
                drawText(m_fontCaption, "Active", cx + CARD_W - 55, cy + 22, {255, 255, 255, 255}, 0, true);
            } else if (t.isInstalled && isStore) {
                drawPill(cx + CARD_W - 100, cy + 18, 82, 24, {59, 130, 246, 220}, {191, 219, 254, 200});
                drawText(m_fontCaption, "Installed", cx + CARD_W - 59, cy + 22, {255, 255, 255, 255}, 0, true);
            }

            std::string title = t.title;
            if (title.size() > 24) title = title.substr(0, 21) + "...";
            drawText(m_fontHeading, title, cx + 14, cy + 180, {245, 247, 252, 255});
            drawText(m_fontCaption, "by " + t.author + "  •  v" + t.version, cx + 14, cy + 209, {148, 158, 178, 255});
        }
    }

    // Bottom pagination indicator
    std::string pageInfo = "Row " + std::to_string(scrollRow + 1) + "-" +
                           std::to_string(std::min(totalRows, scrollRow + GRID_VIS_ROWS)) +
                           " of " + std::to_string(totalRows) +
                           "   •   Press A to preview & install";
    drawText(m_fontCaption, pageInfo, GRID_X + 497, 652, {126, 136, 156, 255}, 0, true);
}

void ThemeirUI::renderDetailModal(const ThemeEntry& cur, bool isStore) {
    fillRectRGBA(m_renderer, 0, 0, SCREEN_W, SCREEN_H, 4, 5, 9, 195);
    drawGlassCard(240, 80, 800, 560, 24, {18, 21, 30, 248}, {255, 255, 255, 36});

    // Hero preview image
    drawGlassCard(272, 112, 736, 316, 16, {8, 10, 15, 255}, {255, 255, 255, 26});
    SDL_Texture* thumb = getThumbTexture(cur.previewPath);
    if (thumb) {
        SDL_Rect pr{ 278, 118, 724, 304 };
        SDL_RenderCopy(m_renderer, thumb, nullptr, &pr);
    }

    drawText(m_fontTitle, cur.title, 276, 444, {248, 250, 255, 255});
    drawText(m_fontBody, "Creator: " + cur.author + "   •   Version: " + cur.version, 276, 482, {172, 182, 202, 255});
    drawText(m_fontCaption, "Source: " + (cur.source.empty() ? "Local SD Card" : cur.source), 276, 510, {147, 197, 253, 255});
    drawText(m_fontCaption, "Install Path: sd:/apps/usbloader_gx/theme/" + cur.themFile, 276, 532, {122, 132, 152, 255});

    if (isStore) {
        drawPill(290, 566, 280, 48, {59, 130, 246, 255}, {147, 197, 253, 200});
        drawText(m_fontBody, cur.isInstalled ? "Reinstall & Activate  (A)" : "Install & Activate  (A)",
                 430, 581, {255, 255, 255, 255}, 0, true);
        drawPill(590, 566, 210, 48, {34, 40, 56, 240}, {255, 255, 255, 45});
        drawText(m_fontBody, "Activate Only  (X)", 695, 581, {225, 232, 245, 255}, 0, true);
    } else {
        drawPill(290, 566, 280, 48, {16, 185, 129, 235}, {110, 231, 183, 200});
        drawText(m_fontBody, cur.isActive ? "Currently Active  (A)" : "Set Active Theme  (A)",
                 430, 581, {255, 255, 255, 255}, 0, true);
        drawPill(590, 566, 210, 48, {34, 40, 56, 240}, {255, 255, 255, 45});
        drawText(m_fontBody, "Refresh List  (X)", 695, 581, {225, 232, 245, 255}, 0, true);
    }

    drawPill(820, 566, 170, 48, {28, 32, 44, 240}, {255, 255, 255, 36});
    drawText(m_fontBody, "Close  (B)", 905, 581, {210, 216, 230, 255}, 0, true);
}

void ThemeirUI::renderCreditsView(bool isModal) {
    if (isModal) {
        fillRectRGBA(m_renderer, 0, 0, SCREEN_W, SCREEN_H, 4, 5, 8, 210);
    }

    int cx = isModal ? 170 : GRID_X;
    int cy = isModal ? 64 : 60;
    int cw = isModal ? 940 : 994;
    int ch = isModal ? 590 : 596;
    drawGlassCard(cx, cy, cw, ch, 26, {18, 21, 29, 242}, {255, 255, 255, 36});

    if (m_iconTex) {
        SDL_Rect ir{ cx + 44, cy + 34, 72, 72 };
        SDL_RenderCopy(m_renderer, m_iconTex, nullptr, &ir);
    }
    drawText(m_fontTitle, "Welcome to LoaderThemes", cx + 134, cy + 38, {248, 250, 255, 255});
    drawText(m_fontBody, "USB Loader GX Theme Manager for Wii U (Aroma)", cx + 134, cy + 74, {158, 168, 188, 255});

    drawGlassCard(cx + 44, cy + 124, cw - 88, 76, 16, {24, 30, 44, 240}, {59, 130, 246, 120});
    if (m_deepmindTex) {
        SDL_Rect dm{ cx + 70, cy + 136, 210, 29 };
        SDL_RenderCopy(m_renderer, m_deepmindTex, nullptr, &dm);
    }
    if (m_deepmindTex && m_openbotTex) {
        // Vertical divider separating the two partner logos.
        fillRectRGBA(m_renderer, cx + 293, cy + 136, 2, 34, 138, 146, 160, 140);
    }
    if (m_openbotTex) {
        SDL_Rect ob{ cx + 310, cy + 134, 190, 36 };
        SDL_RenderCopy(m_renderer, m_openbotTex, nullptr, &ob);
    }
    if (!m_deepmindTex && !m_openbotTex) {
        drawText(m_fontHeading, "App Built by Google DeepMind  •  Fixes by OpenBot", cx + 70, cy + 138, {147, 197, 253, 255});
    }
    drawText(m_fontCaption, "App Engineering & Design by Google DeepMind  •  Bug fixes, audit & polish by OpenBot",
             cx + 70, cy + 176, {185, 195, 215, 255}, cw - 140);

    drawText(m_fontHeading, "Theme Curators & Contributors", cx + 44, cy + 214, {238, 242, 250, 255});

    int cardW = (cw - 108) / 2;
    // Card 1: FAKERH0G (arms-down Mii portrait)
    drawGlassCard(cx + 44, cy + 250, cardW, 186, 18, {24, 28, 39, 235}, {255, 255, 255, 30});
    if (m_miiFakerTex) {
        SDL_Rect mr{ cx + 66, cy + 286, 112, 112 };
        SDL_RenderCopy(m_renderer, m_miiFakerTex, nullptr, &mr);
    }
    drawText(m_fontHeading, "FAKERH0G", cx + 194, cy + 294, {248, 250, 255, 255});
    drawText(m_fontBody, "Creator & SD Theme Curator", cx + 194, cy + 324, {147, 197, 253, 255});
    drawText(m_fontCaption, "Provided local SD themes &", cx + 194, cy + 356, {158, 168, 188, 255});
    drawText(m_fontCaption, "directed LoaderThemes' vision.", cx + 194, cy + 375, {158, 168, 188, 255});

    // Card 2: Avery / The Smash Hawk (PNID removed, arms-down Mii portrait)
    int c2x = cx + 64 + cardW;
    drawGlassCard(c2x, cy + 250, cardW, 186, 18, {24, 28, 39, 235}, {255, 255, 255, 30});
    if (m_miiAveryTex) {
        SDL_Rect mr{ c2x + 22, cy + 286, 112, 112 };
        SDL_RenderCopy(m_renderer, m_miiAveryTex, nullptr, &mr);
    }
    drawText(m_fontHeading, "Avery / The Smash Hawk", c2x + 150, cy + 294, {248, 250, 255, 255});
    drawText(m_fontBody, "Custom Theme Contributor", c2x + 150, cy + 324, {110, 231, 183, 255});
    drawText(m_fontCaption, "Provided the Custom USB", c2x + 150, cy + 356, {158, 168, 188, 255});
    drawText(m_fontCaption, "Loader GX Theme Collection.", c2x + 150, cy + 375, {158, 168, 188, 255});

    if (isModal) {
        drawPill(480, cy + 484, 320, 52, {59, 130, 246, 255}, {147, 197, 253, 200});
        drawText(m_fontHeading, "Continue  (A)", 640, cy + 499, {255, 255, 255, 255}, 0, true);
    } else {
        drawText(m_fontCaption, "Web Sources: drive.google.com (Avery)  •  archive.org/details/nintendo-s-wiich  •  archive.org/details/darkcity_202506",
                 cx + cw / 2, cy + 474, {147, 197, 253, 255}, 0, true);
        drawText(m_fontCaption, "Installs to sd:/apps/usbloader_gx/theme/  & updates GXGlobal.cfg automatically",
                 cx + cw / 2, cy + 502, {136, 146, 166, 255}, 0, true);
    }
}

void ThemeirUI::renderProgressOverlay() {
    if (!m_installing) return;
    fillRectRGBA(m_renderer, 0, 0, SCREEN_W, SCREEN_H, 0, 0, 0, 180);
    drawGlassCard(340, 270, 600, 160, 20, {22, 25, 34, 245}, {255, 255, 255, 40});
    drawText(m_fontHeading, "Installing Theme...", 640, 298, {245, 247, 252, 255}, 0, true);
    // Progress message changes frequently; don't cache it.
    drawText(m_fontCaption, m_progMsg, 640, 332, {168, 178, 198, 255}, 0, true, false);
    drawPill(390, 372, 500, 18, {12, 14, 20, 255}, {255, 255, 255, 25});
    float frac = (float)m_progDone / (float)std::max(1, m_progTotal);
    if (frac < 0.0f) frac = 0.0f;
    if (frac > 1.0f) frac = 1.0f;
    int fillW = std::max(18, (int)(500 * frac));
    // Dynamic width: draw directly so we don't churn the rounded-texture cache.
    fillRectRGBA(m_renderer, 390, 372, fillW, 18, 59, 130, 246, 255);
    strokeRectRGBA(m_renderer, 390, 372, fillW, 18, 147, 197, 253, 180);
}

void ThemeirUI::renderToast() {
    if (m_toastMsg.empty() || SDL_GetTicks() > m_toastUntil) return;
    SDL_Color fill = m_toastError ? SDL_Color{153, 27, 27, 235} : SDL_Color{16, 120, 86, 235};
    SDL_Color bord = m_toastError ? SDL_Color{248, 113, 113, 200} : SDL_Color{110, 231, 183, 200};
    drawPill(380, 650, 600, 42, fill, bord);
    drawText(m_fontBody, m_toastMsg, 680, 661, {255, 255, 255, 255}, 0, true);
}

void ThemeirUI::render() {
    SDL_SetRenderDrawColor(m_renderer, 8, 9, 13, 255);
    SDL_RenderClear(m_renderer);

    if (m_bgTex) {
        SDL_RenderCopy(m_renderer, m_bgTex, nullptr, nullptr);
    }

    renderSidebar();

    if (m_tab == AppTab::Store) {
        renderCardGrid(m_mgr->catalogThemes(), m_storeIdx, m_storeScrollRow, true);
    } else if (m_tab == AppTab::Installed) {
        renderCardGrid(m_mgr->installedThemes(), m_instIdx, m_instScrollRow, false);
    } else {
        renderCreditsView(false);
    }

    if (m_showDetail) {
        const auto& list = (m_tab == AppTab::Store) ? m_mgr->catalogThemes() : m_mgr->installedThemes();
        int idx = (m_tab == AppTab::Store) ? m_storeIdx : m_instIdx;
        if (idx >= 0 && idx < (int)list.size()) {
            renderDetailModal(list[idx], m_tab == AppTab::Store);
        }
    }

    if (m_showWelcome) {
        renderCreditsView(true);
    }

    renderProgressOverlay();
    renderToast();

    SDL_RenderPresent(m_renderer);
}
