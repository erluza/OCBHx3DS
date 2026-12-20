// main_ctr.cpp -- native Nintendo 3DS entry point for the Danielpro9 DS/DSi
// port codebase. libctru bring-up lives in ctr_system3ds.cpp; the shared game
// boot path is the port's own DsiBootstrap + Minecraft::start().

#include "ctr/ctr_bridge.h"

#include <exception>
#include <cstdio>

#include "platform/Log.h"
#include "client/Minecraft.h"
#include "java/String.h"
#include "dsi/system/DsiBootstrap.h"
#include "dsi/DsiEarlyInit.h"

namespace
{
[[noreturn]] void ctrTerminated()
{
    MC_LOG_ERROR("dsi", "terminate(): uncaught exception\n");
    for (;;)
        ctrSystemWaitVBlank();
}
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    std::set_terminate(ctrTerminated);
    if (!ctrSysInit())
        return 1;

    if (!DsiBootstrap::initialize())
    {
        MC_LOG_ERROR("dsi", "bootstrap failed\n");
        ctrSystemDebugPrint("OptiCraft: bootstrap failed, see sdmc:/OptiCraftDSi/debug.log\n");
        ctrSysShutdown();
        return 1;
    }

    MC_LOG_INFO("dsi", "handing off to Minecraft::start()\n");
    jstring username = "Player";
    jstring auth = "-";
    Minecraft::start(&username, &auth);
    MC_LOG_INFO("dsi", "Minecraft::start returned; exiting\n");

    DsiBootstrap::shutdown();
    ctrSysShutdown();
    return 0;
}
