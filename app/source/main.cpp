#include "ui/App.hpp"

#include <3ds.h>
#include <cstdio>
#include <memory>
#include <new>

int main(int argc, char **argv)
{
    osSetSpeedupEnable(true);
    gfxInitDefault();
    cfguInit();
    hidSetRepeatParameters(20, 5);

    {
        const std::unique_ptr<ui::App> app(new (std::nothrow) ui::App);

        if (app && app->init(argc > 0 && argv != nullptr && argv[0] != nullptr ? argv[0] : ""))
        {
            app->run();
            app->exit();
        }
        else
        {
            consoleInit(GFX_TOP, nullptr);
            printf("Failed to start. Press START.\n");
            while (aptMainLoop())
            {
                hidScanInput();
                if (hidKeysDown() & KEY_START)
                    break;
                gspWaitForVBlank();
            }
        }
    }

    cfguExit();
    gfxExit();
    return 0;
}
