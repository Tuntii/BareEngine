#include "EditorApp.hpp"

int main() {
    bare::editor::EditorApp app;
    if (!app.init()) {
        return 1;
    }

    while (app.is_running()) {
        app.frame();
    }

    return 0;
}