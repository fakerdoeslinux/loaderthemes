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
    bootLogLine("MAIN", "returning from main (back to Wii U Menu)");
    return 0;
}
