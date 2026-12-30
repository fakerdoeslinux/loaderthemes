#include "theme_manager.hpp"
#include "ui.hpp"
#include "bootlog.hpp"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#ifdef __WIIU__
#include <coreinit/cache.h>
#include <coreinit/screen.h>
#include <coreinit/thread.h>
#include <coreinit/time.h>
#include <proc_ui/procui.h>
#include <sysapp/launch.h>
#include <malloc.h>
#endif

static void writeMainLog(const char* msg) {
    bootLogTruncate("MAIN", msg);
}

#ifdef __WIIU__
static void showFatalErrorScreen(const std::string& err) {
    OSScreenInit();

    size_t tvSize  = OSScreenGetBufferSizeEx(SCREEN_TV);
    size_t drcSize = OSScreenGetBufferSizeEx(SCREEN_DRC);
    uint8_t* buf = (uint8_t*)memalign(0x100, tvSize + drcSize);
    if (!buf) {
        OSScreenShutdown();
        return;
    }

    void* tvBuf  = buf;
    void* drcBuf = buf + tvSize;

    OSScreenSetBufferEx(SCREEN_TV, tvBuf);
    OSScreenSetBufferEx(SCREEN_DRC, drcBuf);
    OSScreenEnableEx(SCREEN_TV, 1);
    OSScreenEnableEx(SCREEN_DRC, 1);

    for (int i = 0; i < 2; ++i) {
        OSScreenClearBufferEx(SCREEN_TV, 0x0A0C1200);
        OSScreenClearBufferEx(SCREEN_DRC, 0x0A0C1200);
        OSScreenPutFontEx(SCREEN_TV, 2, 2, "LoaderThemes failed to start:");
        OSScreenPutFontEx(SCREEN_DRC, 2, 2, "LoaderThemes failed to start:");
        OSScreenPutFontEx(SCREEN_TV, 2, 4, err.empty() ? "(unknown error)" : err.c_str());
        OSScreenPutFontEx(SCREEN_DRC, 2, 4, err.empty() ? "(unknown error)" : err.c_str());
        OSScreenPutFontEx(SCREEN_TV, 2, 6, "Check sd:/wiiu/apps/loaderthemes_boot.log");
        OSScreenPutFontEx(SCREEN_DRC, 2, 6, "Check sd:/wiiu/apps/loaderthemes_boot.log");
        DCFlushRange(tvBuf, tvSize);
        DCFlushRange(drcBuf, drcSize);
        OSScreenFlipBuffersEx(SCREEN_TV);
        OSScreenFlipBuffersEx(SCREEN_DRC);
    }

    OSSleepTicks(OSSecondsToTicks(6));

    OSScreenShutdown();
    free(buf);
}
#endif

int main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    // Truncate the boot log BEFORE any init work. Previously this ran after
    // mgr.init(), which erased the [THEME] lines of the current run and made
    // a hang inside ThemeManager::init indistinguishable from an old run.
    writeMainLog("LoaderThemes starting");

    ThemeManager mgr;
    bootLogLine("MAIN", "ThemeManager::init() begin");
    mgr.init();
    bootLogLine("MAIN", "ThemeManager::init() done");

    LoaderThemesUI ui;
    bootLogLine("MAIN", "LoaderThemesUI::init() begin");
    if (ui.init(&mgr)) {
        bootLogLine("MAIN", "LoaderThemesUI::init() done, entering run loop");
        ui.run();
        bootLogLine("MAIN", "run loop exited");
    } else {
#ifdef __WIIU__
        showFatalErrorScreen(ui.lastError());
#endif
    }
    bootLogLine("MAIN", "ui.shutdown() begin");
    ui.shutdown();
    bootLogLine("MAIN", "ui.shutdown() done");
    bootLogLine("MAIN", "mgr.shutdown() begin");
    mgr.shutdown();
    bootLogLine("MAIN", "mgr.shutdown() done");
#ifdef __WIIU__
    // Minimal ProcUI exit handshake without SDL's GX2 teardown.
    // If HOME already drove ProcUI to EXITING, we just finish any pending
    // foreground release; otherwise request the Menu and pump until EXITING.
    bootLogLine("MAIN", "ProcUI exit handshake begin");
    if (ProcUIIsRunning()) {
        bool exiting = false;
        for (int i = 0; i < 16 && !exiting; ++i) {
            switch (ProcUIProcessMessages(FALSE)) {
                case PROCUI_STATUS_RELEASE_FOREGROUND:
                    bootLogLine("MAIN", "ProcUI RELEASE_FOREGROUND (draining)");
                    ProcUIDrawDoneRelease();
                    break;
                case PROCUI_STATUS_EXITING:
                    exiting = true;
                    break;
                default:
                    break;
            }
        }
        if (!exiting) {
            bootLogLine("MAIN", "SYSLaunchMenu() begin");
            SYSLaunchMenu();
            bootLogLine("MAIN", "SYSLaunchMenu() done, pumping ProcUI");
            for (int i = 0; i < 32 && !exiting; ++i) {
                switch (ProcUIProcessMessages(TRUE)) {
                    case PROCUI_STATUS_RELEASE_FOREGROUND:
                        bootLogLine("MAIN", "ProcUI RELEASE_FOREGROUND (draw done)");
                        ProcUIDrawDoneRelease();
                        break;
                    case PROCUI_STATUS_EXITING:
                        exiting = true;
                        break;
                    default:
                        break;
                }
            }
        }
        bootLogLine("MAIN", exiting ? "ProcUI EXITING reached" : "ProcUI handshake finished (timeout guard)");
    }
#endif
    bootLogLine("MAIN", "returning from main (back to Wii U Menu)");
    return 0;
}
