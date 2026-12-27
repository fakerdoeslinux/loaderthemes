#include "theme_manager.hpp"
#include "ui.hpp"
#include <cstdio>
#ifdef __WIIU__
#include <coreinit/screen.h>
#include <coreinit/thread.h>
#include <coreinit/time.h>
#endif

static void writeMainLog(const char* msg) {
    FILE* f = fopen("sd:/wiiu/apps/themeir_boot.log", "w");
    if (!f) f = fopen("fs:/vol/external01/wiiu/apps/themeir_boot.log", "w");
    if (f) {
        fprintf(f, "%s\n", msg);
        fflush(f);
        fclose(f);
    }
}

#ifdef __WIIU__
static void showFatalErrorScreen(const std::string& err) {
    OSScreenInit();
    size_t tvSize  = OSScreenGetBufferSizeEx(SCREEN_TV);
    size_t drcSize = OSScreenGetBufferSizeEx(SCREEN_DRC);
    void* tvBuf  = (void*)0xF4000000;
    void* drcBuf = (void*)(0xF4000000 + tvSize);
    (void)drcSize;
    OSScreenSetBufferEx(SCREEN_TV, tvBuf);
    OSScreenSetBufferEx(SCREEN_DRC, drcBuf);
    OSScreenEnableEx(SCREEN_TV, 1);
    OSScreenEnableEx(SCREEN_DRC, 1);

    OSScreenClearBufferEx(SCREEN_TV, 0x0A0C1200);
    OSScreenClearBufferEx(SCREEN_DRC, 0x0A0C1200);
    OSScreenPutFontEx(SCREEN_TV, 2, 2, "Themeir failed to start:");
    OSScreenPutFontEx(SCREEN_DRC, 2, 2, "Themeir failed to start:");
    OSScreenPutFontEx(SCREEN_TV, 2, 4, err.c_str());
    OSScreenPutFontEx(SCREEN_DRC, 2, 4, err.c_str());
    OSScreenPutFontEx(SCREEN_TV, 2, 6, "Check sd:/wiiu/apps/themeir_boot.log");
    OSScreenPutFontEx(SCREEN_DRC, 2, 6, "Check sd:/wiiu/apps/themeir_boot.log");
    OSScreenFlipBuffersEx(SCREEN_TV);
    OSScreenFlipBuffersEx(SCREEN_DRC);

    OSSleepTicks(OSSecondsToTicks(6));
    OSScreenShutdown();
}
#endif

int main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    ThemeManager mgr;
    mgr.init();
    writeMainLog("[MAIN] Themeir starting (v1.0.1 Wii U fix)");

    ThemeirUI ui;
    if (ui.init(&mgr)) {
        ui.run();
    } else {
#ifdef __WIIU__
        showFatalErrorScreen(ui.lastError());
#endif
    }
    ui.shutdown();
    mgr.shutdown();
    return 0;
}
