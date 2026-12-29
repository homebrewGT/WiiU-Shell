#include "transfer.h"

#include <SDL2/SDL.h>
#include <string.h>

typedef struct {
    Clipboard *clip;
    PasteBatch *batch;
    const char *destination;
    SDL_atomic_t done, stop;
    SDL_SpinLock lock;
    TransferProgress progress;
    TransferService fallback;
    int end;
    bool verifying;
    uint32_t lastOffset;
} Transfer;

static Transfer job;

bool Transfer_Estimate(const TransferProgress *p, uint32_t now, uint64_t *rate, uint64_t *seconds) {
    uint32_t elapsed = now - p->started;
    if (!p->bytes || !p->total || elapsed < 500)
        return false;
    *rate = (uint64_t)((double)p->bytes * 1000 / elapsed);
    if (!*rate)
        return false;
    uint64_t left = p->bytes < p->total ? p->total - p->bytes : 0;
    *seconds = left / *rate + (left % *rate != 0);
    return true;
}

// Only the worker owns the counters. Accumulate every chunk here because
// the UI can miss entire small files between two frames.
static bool report(const char *action, const char *name, uint32_t offset, uint32_t size) {
    bool verify = !strcmp(action, "Verifying");
    bool copy = !strcmp(action, "Copying") || !strcmp(action, "Copying folder");
    TransferProgress *p = &job.progress;
    SDL_AtomicLock(&job.lock);
    p->action = action;
    SDL_strlcpy(p->name, name, sizeof(p->name));
    p->item = job.clip->next + 1;
    p->count = job.clip->count;
    p->spaceUnknown = false;
    if (copy || verify) {
        if (job.end != job.clip->plannedEnd || job.verifying != verify) {
            job.end = job.clip->plannedEnd;
            job.verifying = verify;
            job.lastOffset = 0;
            p->started = SDL_GetTicks();
            p->bytes = 0;
        }
        p->total = job.clip->plannedBytes;
        p->spaceUnknown = copy && !job.clip->spaceKnown;
        if (offset) {
            p->bytes += offset - job.lastOffset;
            job.lastOffset = offset == size ? 0 : offset;
        }
    } else
        p->total = 0;
    SDL_AtomicUnlock(&job.lock);
    return job.fallback ? job.fallback(p) : !SDL_AtomicGet(&job.stop);
}

static int SDLCALL runWorker(void *unused) {
    (void)unused;
    int error = Clipboard_PasteBatch(job.clip, job.destination, report, job.batch);
    SDL_AtomicSet(&job.done, 1);
    return error;
}

int Transfer_Run(Clipboard *clip, const char *destination, TransferService service, PasteBatch *batch) {
    // The browser stays in the transfer view until join. Only the worker
    // reads or mutates the clipboard while the main thread services ProcUI.
    job = (Transfer){.clip = clip, .destination = destination, .batch = batch};
    report("Preparing transfer", destination, 0, 1);
    SDL_Thread *thread = SDL_CreateThreadWithStackSize(runWorker, "File transfer", 256 * 1024, NULL);
    if (!thread) {
        job.fallback = service;
        return Clipboard_PasteBatch(clip, destination, report, batch);
    }

    while (!SDL_AtomicGet(&job.done)) {
        SDL_AtomicLock(&job.lock);
        TransferProgress snapshot = job.progress;
        SDL_AtomicUnlock(&job.lock);
        if (!service(&snapshot))
            SDL_AtomicSet(&job.stop, 1);
        SDL_Delay(8);
    }
    int error;
    SDL_WaitThread(thread, &error);
    return error;
}
