#include "transfer.h"

#include <SDL2/SDL.h>
#include <string.h>

typedef struct {
    const char *action;
    char name[512];
    uint32_t offset, size;
} Progress;

typedef struct {
    Clipboard *clip;
    const char *destination;
    SDL_atomic_t done, stop;
    SDL_SpinLock lock;
    Progress progress;
} Transfer;

static Transfer job;

static bool report(const char *action, const char *name, uint32_t offset, uint32_t size) {
    SDL_AtomicLock(&job.lock);
    job.progress.action = action; // All stage names are string literals.
    SDL_strlcpy(job.progress.name, name, sizeof(job.progress.name));
    job.progress.offset = offset;
    job.progress.size = size;
    SDL_AtomicUnlock(&job.lock);
    return !SDL_AtomicGet(&job.stop);
}

static int SDLCALL runWorker(void *unused) {
    (void)unused;
    int error = Clipboard_Paste(job.clip, job.destination, report);
    SDL_AtomicSet(&job.done, 1);
    return error;
}

int Transfer_Run(Clipboard *clip, const char *destination, CopyProgress service) {
    // The browser stays in the transfer view until join. Only the worker
    // reads or mutates the clipboard while the main thread services ProcUI.
    job = (Transfer){.clip = clip, .destination = destination};
    report("Preparing transfer", destination, 0, 1);
    SDL_Thread *thread = SDL_CreateThreadWithStackSize(runWorker, "File transfer", 256 * 1024, NULL);
    if (!thread)
        return Clipboard_Paste(clip, destination, service);

    while (!SDL_AtomicGet(&job.done)) {
        SDL_AtomicLock(&job.lock);
        Progress snapshot = job.progress;
        SDL_AtomicUnlock(&job.lock);
        if (!service(snapshot.action, snapshot.name, snapshot.offset, snapshot.size))
            SDL_AtomicSet(&job.stop, 1);
        SDL_Delay(8);
    }
    int error;
    SDL_WaitThread(thread, &error);
    return error;
}
