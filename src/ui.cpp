#include "ui.hpp"
#include <SDL2/SDL_image.h>
#include <SDL2/SDL2_gfxPrimitives.h>
#include <algorithm>

static const int SCREEN_W = 1280;
static const int SCREEN_H = 720;

static SDL_Texture* loadTex(SDL_Renderer* r, const std::string& path) {
    SDL_Surface* s = IMG_Load(path.c_str());
    if (!s) return nullptr;
    SDL_Texture* t = SDL_CreateTextureFromSurface(r, s);
    SDL_FreeSurface(s);
    return t;
}

bool ThemeirUI::init(ThemeManager* mgr) {
    m_mgr = mgr;
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_JOYSTICK) != 0) {
        return false;
    }
    IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);
    TTF_Init();

    m_window = SDL_CreateWindow("Themeir", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                SCREEN_W, SCREEN_H, SDL_WINDOW_FULLSCREEN_DESKTOP);
    if (!m_window) return false;

    m_renderer = SDL_CreateRenderer(m_window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!m_renderer) {
        m_renderer = SDL_CreateRenderer(m_window, -1, SDL_RENDERER_SOFTWARE);
    }
    if (!m_renderer) return false;

    SDL_RenderSetLogicalSize(m_renderer, SCREEN_W, SCREEN_H);
    SDL_SetRenderDrawBlendMode(m_renderer, SDL_BLENDMODE_BLEND);

    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        if (SDL_IsGameController(i)) {
            m_pad = SDL_GameControllerOpen(i);
            if (m_pad) break;
        }
    }

    const std::string& cr = m_mgr->contentRoot();
    m_fontTitle   = TTF_OpenFont((cr + "/fonts/Inter-Bold.ttf").c_str(), 26);
    m_fontHeading = TTF_OpenFont((cr + "/fonts/Inter-SemiBold.ttf").c_str(), 19);
    m_fontBody    = TTF_OpenFont((cr + "/fonts/Inter-Medium.ttf").c_str(), 15);
    m_fontCaption = TTF_OpenFont((cr + "/fonts/Inter-Regular.ttf").c_str(), 13);

    m_bgTex       = loadTex(m_renderer, cr + "/images/bg_gradient.png");
    m_iconTex     = loadTex(m_renderer, cr + "/images/app_icon.png");
    m_miiFakerTex = loadTex(m_renderer, cr + "/images/mii_fakerhog.png");
    m_miiAveryTex = loadTex(m_renderer, cr + "/images/mii_avery.png");

    return true;
}

void ThemeirUI::shutdown() {
    if (m_previewTex) SDL_DestroyTexture(m_previewTex);
    if (m_bgTex) SDL_DestroyTexture(m_bgTex);
    if (m_iconTex) SDL_DestroyTexture(m_iconTex);
    if (m_miiFakerTex) SDL_DestroyTexture(m_miiFakerTex);
    if (m_miiAveryTex) SDL_DestroyTexture(m_miiAveryTex);

    if (m_fontTitle) TTF_CloseFont(m_fontTitle);
    if (m_fontHeading) TTF_CloseFont(m_fontHeading);
    if (m_fontBody) TTF_CloseFont(m_fontBody);
    if (m_fontCaption) TTF_CloseFont(m_fontCaption);

    if (m_pad) SDL_GameControllerClose(m_pad);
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
        SDL_Delay(16);
    }
}

void ThemeirUI::showToast(const std::string& msg, bool isError) {
    m_toastMsg = msg;
    m_toastError = isError;
    m_toastUntil = SDL_GetTicks() + 3600;
}

void ThemeirUI::switchTab(AppTab t) {
    m_tab = t;
    m_previewLoadedPath.clear();
}

void ThemeirUI::moveSelection(int delta) {
    if (m_showWelcome || m_tab == AppTab::Credits) return;
    const auto& list = (m_tab == AppTab::Store) ? m_mgr->catalogThemes() : m_mgr->installedThemes();
    if (list.empty()) return;
    int& idx = (m_tab == AppTab::Store) ? m_storeIdx : m_instIdx;
    int& scroll = (m_tab == AppTab::Store) ? m_storeScroll : m_instScroll;

    idx = std::max(0, std::min((int)list.size() - 1, idx + delta));
    const int visibleRows = 7;
    if (idx < scroll) scroll = idx;
    if (idx >= scroll + visibleRows) scroll = idx - visibleRows + 1;
}

void ThemeirUI::handleActionA() {
    if (m_showWelcome) {
        m_showWelcome = false;
        return;
    }
    if (m_tab == AppTab::Credits) return;

    if (m_tab == AppTab::Store) {
        const auto& list = m_mgr->catalogThemes();
        if (m_storeIdx < 0 || m_storeIdx >= (int)list.size()) return;
        const ThemeEntry t = list[m_storeIdx];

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
    } else if (m_tab == AppTab::Installed) {
        const auto& list = m_mgr->installedThemes();
        if (m_instIdx < 0 || m_instIdx >= (int)list.size()) return;
        const ThemeEntry t = list[m_instIdx];
        std::string err;
        if (m_mgr->activateTheme(t.themFile, err)) {
            showToast("Activated \"" + t.title + "\" in GXGlobal.cfg", false);
        } else {
            showToast(err, true);
        }
    }
}

void ThemeirUI::handleActionX() {
    if (m_showWelcome) return;
    if (m_tab == AppTab::Store) {
        const auto& list = m_mgr->catalogThemes();
        if (m_storeIdx < 0 || m_storeIdx >= (int)list.size()) return;
        const ThemeEntry& t = list[m_storeIdx];
        if (!t.isInstalled) {
            showToast("Press A to install this theme first.", true);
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
        showToast("Refreshed SD card themes.", false);
    }
}

void ThemeirUI::handleTouch(int x, int y) {
    if (m_showWelcome) {
        // Any tap on Continue button or card dismisses welcome
        if (x >= 490 && x <= 790 && y >= 555 && y <= 615) {
            m_showWelcome = false;
        }
        return;
    }

    // Header segmented tabs: y in [22, 66]
    if (y >= 22 && y <= 66) {
        if (x >= 380 && x < 540) { switchTab(AppTab::Store); return; }
        if (x >= 540 && x < 700) { switchTab(AppTab::Installed); return; }
        if (x >= 700 && x < 860) { switchTab(AppTab::Credits); return; }
    }

    if (m_tab == AppTab::Credits) return;

    const auto& list = (m_tab == AppTab::Store) ? m_mgr->catalogThemes() : m_mgr->installedThemes();
    int& idx = (m_tab == AppTab::Store) ? m_storeIdx : m_instIdx;
    int& scroll = (m_tab == AppTab::Store) ? m_storeScroll : m_instScroll;

    // Left list items: x in [40, 460], y starts at 114, row height 74
    if (x >= 40 && x <= 460 && y >= 114 && y < 114 + 7 * 74) {
        int row = (y - 114) / 74;
        int target = scroll + row;
        if (target >= 0 && target < (int)list.size()) {
            idx = target;
        }
        return;
    }

    // Primary action button on right card: x in [530, 810], y in [570, 622]
    if (x >= 530 && x <= 810 && y >= 570 && y <= 622) {
        handleActionA();
        return;
    }
    // Secondary action button on right card: x in [830, 1070], y in [570, 622]
    if (x >= 830 && x <= 1070 && y >= 570 && y <= 622) {
        handleActionX();
        return;
    }
}

void ThemeirUI::handleEvents() {
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        if (ev.type == SDL_QUIT) {
            m_running = false;
        } else if (ev.type == SDL_CONTROLLERBUTTONDOWN) {
            switch (ev.cbutton.button) {
                case SDL_CONTROLLER_BUTTON_DPAD_UP:    moveSelection(-1); break;
                case SDL_CONTROLLER_BUTTON_DPAD_DOWN:  moveSelection(1); break;
                case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:
                    if (!m_showWelcome) {
                        int t = ((int)m_tab + 2) % 3;
                        switchTab((AppTab)t);
                    }
                    break;
                case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:
                    if (!m_showWelcome) {
                        int t = ((int)m_tab + 1) % 3;
                        switchTab((AppTab)t);
                    }
                    break;
                case SDL_CONTROLLER_BUTTON_A: handleActionA(); break;
                case SDL_CONTROLLER_BUTTON_B:
                    if (m_showWelcome) m_showWelcome = false;
                    else if (m_tab != AppTab::Store) switchTab(AppTab::Store);
                    break;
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
                case SDLK_UP:     moveSelection(-1); break;
                case SDLK_DOWN:   moveSelection(1); break;
                case SDLK_LEFT:   if (!m_showWelcome) switchTab((AppTab)(((int)m_tab + 2) % 3)); break;
                case SDLK_RIGHT:  if (!m_showWelcome) switchTab((AppTab)(((int)m_tab + 1) % 3)); break;
                case SDLK_RETURN:
                case SDLK_SPACE:  handleActionA(); break;
                case SDLK_ESCAPE: m_running = false; break;
            }
        } else if (ev.type == SDL_FINGERDOWN) {
            int tx = (int)(ev.tfinger.x * SCREEN_W);
            int ty = (int)(ev.tfinger.y * SCREEN_H);
            handleTouch(tx, ty);
        } else if (ev.type == SDL_MOUSEBUTTONDOWN) {
            handleTouch(ev.button.x, ev.button.y);
        }
    }
}

void ThemeirUI::drawText(TTF_Font* font, const std::string& text, int x, int y, SDL_Color col, int maxW, bool centerX) {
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

void ThemeirUI::drawGlassCard(int x, int y, int w, int h, int rad, SDL_Color fill, SDL_Color border) {
    roundedBoxRGBA(m_renderer, x, y, x + w, y + h, rad, fill.r, fill.g, fill.b, fill.a);
    roundedRectangleRGBA(m_renderer, x, y, x + w, y + h, rad, border.r, border.g, border.b, border.a);
}

void ThemeirUI::drawPill(int x, int y, int w, int h, SDL_Color fill, SDL_Color border) {
    drawGlassCard(x, y, w, h, h / 2, fill, border);
}

void ThemeirUI::updatePreviewTexture(const std::string& path) {
    if (path == m_previewLoadedPath) return;
    if (m_previewTex) {
        SDL_DestroyTexture(m_previewTex);
        m_previewTex = nullptr;
    }
    m_previewLoadedPath = path;
    if (!path.empty()) {
        m_previewTex = loadTex(m_renderer, path);
    }
}

void ThemeirUI::renderHeader() {
    // Subtle top bar glass strip
    boxRGBA(m_renderer, 0, 0, SCREEN_W, 88, 12, 14, 20, 195);
    hlineRGBA(m_renderer, 0, SCREEN_W, 88, 255, 255, 255, 24);

    if (m_iconTex) {
        SDL_Rect r{ 40, 22, 44, 44 };
        SDL_RenderCopy(m_renderer, m_iconTex, nullptr, &r);
    }
    drawText(m_fontTitle, "Themeir", 98, 26, {245, 247, 252, 255});

    // Segmented Pill Switcher
    drawPill(380, 22, 480, 44, {24, 27, 36, 235}, {255, 255, 255, 30});
    const char* labels[3] = { "Theme Store", "Installed", "Credits" };
    for (int i = 0; i < 3; ++i) {
        int px = 384 + i * 158;
        bool active = ((int)m_tab == i);
        if (active) {
            drawPill(px, 26, 154, 36, {59, 130, 246, 255}, {96, 165, 250, 255});
        }
        SDL_Color tc = active ? SDL_Color{255, 255, 255, 255} : SDL_Color{170, 178, 196, 255};
        drawText(m_fontBody, labels[i], px + 77, 34, tc, 0, true);
    }

    // Active theme pill on right
    std::string act = m_mgr->activeThemFile().empty() ? "None" : m_mgr->activeThemFile();
    if (act.size() > 22) act = act.substr(0, 19) + "...";
    drawPill(930, 26, 310, 36, {22, 26, 35, 220}, {56, 189, 248, 85});
    drawText(m_fontCaption, "Active: " + act, 1085, 36, {186, 230, 253, 255}, 0, true);
}

void ThemeirUI::renderBrowser(const std::vector<ThemeEntry>& list, int& idx, int& scroll, bool isStore) {
    if (list.empty()) {
        drawGlassCard(40, 114, 1200, 520, 20, {20, 23, 31, 210}, {255, 255, 255, 26});
        drawText(m_fontHeading, isStore ? "No bundled themes found." : "No themes found on SD card.", 640, 340, {210, 215, 228, 255}, 0, true);
        drawText(m_fontBody, "Check sd:/apps/usbloader_gx/theme/ or install from Theme Store.", 640, 376, {140, 148, 166, 255}, 0, true);
        return;
    }

    if (idx >= (int)list.size()) idx = (int)list.size() - 1;
    if (idx < 0) idx = 0;

    // Left list pane
    const int visibleRows = 7;
    int end = std::min((int)list.size(), scroll + visibleRows);
    for (int i = scroll; i < end; ++i) {
        int row = i - scroll;
        int ry = 114 + row * 74;
        bool sel = (i == idx);
        SDL_Color fill = sel ? SDL_Color{36, 44, 62, 240} : SDL_Color{20, 23, 31, 195};
        SDL_Color bord = sel ? SDL_Color{59, 130, 246, 230} : SDL_Color{255, 255, 255, 22};
        drawGlassCard(40, ry, 420, 64, 14, fill, bord);

        const ThemeEntry& t = list[i];
        std::string title = t.title;
        if (title.size() > 24) title = title.substr(0, 21) + "...";
        drawText(m_fontBody, title, 58, ry + 11, {245, 247, 252, 255});
        drawText(m_fontCaption, "by " + t.author, 58, ry + 35, {148, 158, 178, 255});

        // Status pill
        if (t.isActive) {
            drawPill(358, ry + 19, 86, 26, {16, 185, 129, 45}, {16, 185, 129, 180});
            drawText(m_fontCaption, "Active", 401, ry + 24, {110, 231, 183, 255}, 0, true);
        } else if (t.isInstalled && isStore) {
            drawPill(348, ry + 19, 96, 26, {59, 130, 246, 40}, {59, 130, 246, 150});
            drawText(m_fontCaption, "Installed", 396, ry + 24, {147, 197, 253, 255}, 0, true);
        }
    }

    // Right preview & detail card
    const ThemeEntry& cur = list[idx];
    updatePreviewTexture(cur.previewPath);

    drawGlassCard(488, 114, 752, 524, 22, {20, 23, 31, 220}, {255, 255, 255, 28});

    // Preview box
    drawGlassCard(518, 140, 692, 320, 16, {10, 12, 18, 255}, {255, 255, 255, 24});
    if (m_previewTex) {
        SDL_Rect pr{ 524, 146, 680, 308 };
        SDL_RenderCopy(m_renderer, m_previewTex, nullptr, &pr);
    } else {
        drawText(m_fontBody, "No Preview Image Available", 864, 290, {130, 138, 156, 255}, 0, true);
    }

    // Metadata
    drawText(m_fontTitle, cur.title, 520, 470, {248, 250, 255, 255});
    drawText(m_fontBody, "Creator: " + cur.author + "   |   Version: " + cur.version, 520, 506, {168, 178, 198, 255});
    std::string metaLine = "Target: sd:/apps/usbloader_gx/theme/   |   Source: " + (cur.source.empty() ? "Local SD" : cur.source);
    drawText(m_fontCaption, metaLine, 520, 534, {122, 132, 152, 255});

    // Primary Action Button
    if (isStore) {
        drawPill(520, 574, 280, 46, {59, 130, 246, 255}, {147, 197, 253, 180});
        drawText(m_fontBody, cur.isInstalled ? "Reinstall & Activate  (A)" : "Install & Activate  (A)",
                 660, 588, {255, 255, 255, 255}, 0, true);

        if (cur.isInstalled) {
            drawPill(818, 574, 220, 46, {34, 40, 56, 240}, {255, 255, 255, 50});
            drawText(m_fontBody, "Activate Only  (X)", 928, 588, {225, 232, 245, 255}, 0, true);
        }
    } else {
        drawPill(520, 574, 260, 46, {16, 185, 129, 230}, {110, 231, 183, 180});
        drawText(m_fontBody, cur.isActive ? "Currently Active  (A)" : "Set Active Theme  (A)",
                 650, 588, {255, 255, 255, 255}, 0, true);

        drawPill(798, 574, 210, 46, {34, 40, 56, 240}, {255, 255, 255, 50});
        drawText(m_fontBody, "Refresh List  (X)", 903, 588, {225, 232, 245, 255}, 0, true);
    }
}

void ThemeirUI::renderCreditsView(bool isModal) {
    if (isModal) {
        boxRGBA(m_renderer, 0, 0, SCREEN_W, SCREEN_H, 4, 5, 8, 200);
    }

    int cx = 170;
    int cy = isModal ? 64 : 114;
    int cw = 940;
    int ch = isModal ? 590 : 524;
    drawGlassCard(cx, cy, cw, ch, 26, {18, 21, 29, 242}, {255, 255, 255, 36});

    // Top app branding
    if (m_iconTex) {
        SDL_Rect ir{ cx + 44, cy + 34, 72, 72 };
        SDL_RenderCopy(m_renderer, m_iconTex, nullptr, &ir);
    }
    drawText(m_fontTitle, "Welcome to Themeir", cx + 134, cy + 38, {248, 250, 255, 255});
    drawText(m_fontBody, "USB Loader GX Theme Manager for Wii U (Aroma)", cx + 134, cy + 74, {158, 168, 188, 255});

    // Google DeepMind credit pill
    drawGlassCard(cx + 44, cy + 126, cw - 88, 66, 16, {28, 34, 50, 230}, {59, 130, 246, 110});
    drawText(m_fontHeading, "App Built by Google DeepMind", cx + 70, cy + 138, {147, 197, 253, 255});
    drawText(m_fontCaption, "Designed with a dark-gradient Apple & Google inspired interface for Wii U homebrew.",
             cx + 70, cy + 165, {185, 195, 215, 255});

    // Theme Providers section
    drawText(m_fontHeading, "Theme Curators & Contributors", cx + 44, cy + 214, {238, 242, 250, 255});

    // Card 1: FAKERH0G
    int cardW = (cw - 108) / 2;
    drawGlassCard(cx + 44, cy + 250, cardW, 186, 18, {24, 28, 39, 235}, {255, 255, 255, 30});
    if (m_miiFakerTex) {
        SDL_Rect mr{ cx + 66, cy + 288, 108, 108 };
        SDL_RenderCopy(m_renderer, m_miiFakerTex, nullptr, &mr);
    }
    drawText(m_fontHeading, "FAKERH0G", cx + 192, cy + 294, {248, 250, 255, 255});
    drawText(m_fontBody, "Creator & SD Theme Curator", cx + 192, cy + 324, {147, 197, 253, 255});
    drawText(m_fontCaption, "Provided local SD themes &", cx + 192, cy + 356, {158, 168, 188, 255});
    drawText(m_fontCaption, "directed Themeir's vision.", cx + 192, cy + 375, {158, 168, 188, 255});

    // Card 2: Avery / The Smash Hawk
    int c2x = cx + 64 + cardW;
    drawGlassCard(c2x, cy + 250, cardW, 186, 18, {24, 28, 39, 235}, {255, 255, 255, 30});
    if (m_miiAveryTex) {
        SDL_Rect mr{ c2x + 22, cy + 288, 108, 108 };
        SDL_RenderCopy(m_renderer, m_miiAveryTex, nullptr, &mr);
    }
    drawText(m_fontHeading, "Avery / The Smash Hawk", c2x + 148, cy + 294, {248, 250, 255, 255});
    drawText(m_fontBody, "PNID: AVERY1234321", c2x + 148, cy + 324, {110, 231, 183, 255});
    drawText(m_fontCaption, "Provided the Custom USB", c2x + 148, cy + 356, {158, 168, 188, 255});
    drawText(m_fontCaption, "Loader GX Theme Collection.", c2x + 148, cy + 375, {158, 168, 188, 255});

    if (isModal) {
        drawPill(490, cy + 486, 300, 52, {59, 130, 246, 255}, {147, 197, 253, 200});
        drawText(m_fontHeading, "Continue  (A)", 640, cy + 501, {255, 255, 255, 255}, 0, true);
    } else {
        drawText(m_fontCaption, "Web Sources: drive.google.com (Avery)  •  archive.org/details/nintendo-s-wiich  •  archive.org/details/darkcity_202506",
                 640, cy + 456, {147, 197, 253, 255}, 0, true);
        drawText(m_fontCaption, "Installs to sd:/apps/usbloader_gx/theme/ (/run/media/fakerhog/WiiSD/apps/usbloader_gx/theme/) & updates GXGlobal.cfg",
                 640, cy + 478, {136, 146, 166, 255}, 0, true);
    }
}

void ThemeirUI::renderProgressOverlay() {
    if (!m_installing) return;
    boxRGBA(m_renderer, 0, 0, SCREEN_W, SCREEN_H, 0, 0, 0, 175);
    drawGlassCard(340, 270, 600, 160, 20, {22, 25, 34, 245}, {255, 255, 255, 40});
    drawText(m_fontHeading, "Installing Theme...", 640, 298, {245, 247, 252, 255}, 0, true);
    drawText(m_fontCaption, m_progMsg, 640, 332, {168, 178, 198, 255}, 0, true);

    // Progress bar track
    drawPill(390, 372, 500, 18, {12, 14, 20, 255}, {255, 255, 255, 25});
    float frac = (float)m_progDone / (float)std::max(1, m_progTotal);
    int fillW = std::max(18, (int)(500 * frac));
    drawPill(390, 372, fillW, 18, {59, 130, 246, 255}, {147, 197, 253, 180});
}

void ThemeirUI::renderToast() {
    if (m_toastMsg.empty() || SDL_GetTicks() > m_toastUntil) return;
    SDL_Color fill = m_toastError ? SDL_Color{153, 27, 27, 235} : SDL_Color{16, 120, 86, 235};
    SDL_Color bord = m_toastError ? SDL_Color{248, 113, 113, 200} : SDL_Color{110, 231, 183, 200};
    drawPill(340, 650, 600, 42, fill, bord);
    drawText(m_fontBody, m_toastMsg, 640, 661, {255, 255, 255, 255}, 0, true);
}

void ThemeirUI::renderFooter() {
    drawText(m_fontCaption,
             "D-Pad: Navigate   •   L/R: Switch Tab   •   A: Install / Activate   •   Y: Credits   •   +/Start: Exit",
             640, 694, {122, 132, 150, 255}, 0, true);
}

void ThemeirUI::render() {
    SDL_SetRenderDrawColor(m_renderer, 8, 9, 13, 255);
    SDL_RenderClear(m_renderer);

    if (m_bgTex) {
        SDL_RenderCopy(m_renderer, m_bgTex, nullptr, nullptr);
    }

    renderHeader();

    if (m_tab == AppTab::Store) {
        renderBrowser(m_mgr->catalogThemes(), m_storeIdx, m_storeScroll, true);
    } else if (m_tab == AppTab::Installed) {
        renderBrowser(m_mgr->installedThemes(), m_instIdx, m_instScroll, false);
    } else {
        renderCreditsView(false);
    }

    renderFooter();

    if (m_showWelcome) {
        renderCreditsView(true);
    }

    renderProgressOverlay();
    renderToast();

    SDL_RenderPresent(m_renderer);
}
