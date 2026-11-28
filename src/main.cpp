#include "app.h"
#include <windows.h>

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int nCmdShow) {
    (void)nCmdShow;
    App app(hInstance);
    return app.run();
}