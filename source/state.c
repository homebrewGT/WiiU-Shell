#include <coreinit/core.h>
#include <coreinit/dynload.h>
#include <coreinit/foreground.h>
#include <proc_ui/procui.h>
#include <whb/proc.h>
#include <sysapp/launch.h>

#include "common.h"
#include "state.h"

static bool aroma, exiting;

bool isAroma(void) {
    return aroma;
}

void App_RequestExit(void) {
    // Keep pumping ProcUI until the OS releases the application. WHB handles
    // relaunching Homebrew Launcher during its normal shutdown.
    if (aroma)
        SYSLaunchMenu();
    else
        WHBProcStopRunning();
}

bool AppRunning(void) {
    if (!aroma && !exiting)
        exiting = !WHBProcIsRunning();
    if (!aroma)
        return !exiting;
    while (!exiting) {
        switch (ProcUIProcessMessages(true)) {
            case PROCUI_STATUS_EXITING:
                exiting = true;
                break;
            case PROCUI_STATUS_RELEASE_FOREGROUND:
                ProcUIDrawDoneRelease();
                break;
            case PROCUI_STATUS_IN_FOREGROUND:
                return true;
            case PROCUI_STATUS_IN_BACKGROUND:
                OSSleepTicks(OSMillisecondsToTicks(20));
                break;
        }
    }
    return false;
}

void initState(void) {
    OSDynLoad_Module mod;
    aroma = OSDynLoad_Acquire("homebrew_kernel", &mod) == OS_DYNLOAD_OK;
    if (aroma) {
        OSDynLoad_Release(mod);
        ProcUIInit(&OSSavesDone_ReadyToRelease);
        OSEnableHomeButtonMenu(true);
    } else
        WHBProcInit();
}
