#include "theme_manager.hpp"
#include "ui.hpp"

int main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    ThemeManager mgr;
    mgr.init();

    ThemeirUI ui;
    if (ui.init(&mgr)) {
        ui.run();
    }
    ui.shutdown();
    mgr.shutdown();
    return 0;
}
