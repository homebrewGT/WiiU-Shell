#include "clipboard.h"
#include "listing.h"

#include <errno.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

void Clipboard_Clear(Clipboard *clip) {
    free(clip->paths);
    *clip = (Clipboard){0};
}

int Clipboard_Set(Clipboard *clip, const char paths[][512], int count, bool move) {
    if (!paths || count <= 0 || count > 256)
        return EINVAL;
    char (*copy)[512] = malloc(count * sizeof(*copy));
    if (!copy)
        return ENOMEM;
    for (int i = 0; i < count; ++i)
        strcpy(copy[i], paths[i]);
    Clipboard_Clear(clip);
    clip->paths = copy;
    clip->count = count;
    clip->move = move;
    return 0;
}

static int pasteOne(const char *src, const char *dir, bool move, void *buffer, CopyProgress progress) {
    const char *slash = strrchr(src, '/');
    char dst[512];
    if (!slash || !Listing_MakePath(dst, dir, slash + 1))
        return ENAMETOOLONG;
    size_t len = strlen(src);
    if (!strcasecmp(src, dst))
        return EALREADY;
    if (!strncasecmp(src, dst, len) && dst[len] == '/')
        return EINVAL;
    // Never implicitly replace a file or merge an existing directory.
    struct stat st;
    if (!stat(dst, &st))
        return EEXIST;
    if (errno != ENOENT)
        return errno;
    if (progress && !progress(move ? "Moving" : "Copying", slash + 1, 0, 1))
        return ECANCELED;
    if (move) {
        if (!rename(src, dst))
            return 0;
        int error = errno;
        // Some volumes reject a directory rename even with a new target.
        // Do not start a fallback on media failure or a read-only card.
        if (error == EROFS || error == EIO || error == ENOSPC || error == EEXIST ||
            !FS_DirExists(src))
            return error;
        if (FS_MoveFolder(src, dst, buffer, progress))
            return errno ? errno : EIO;
    } else if (FS_CopyTree(src, dst, buffer, progress))
        return errno ? errno : EIO;
    return 0;
}

int Clipboard_Paste(Clipboard *clip, const char *destination, CopyProgress progress) {
    if (clip->next >= clip->count)
        return EINVAL;
    // Cafe FS transfers whole cache lines when the buffer is aligned.
    void *buffer = memalign(64, FS_COPY_CHUNK);
    if (!buffer)
        return ENOMEM;
    int error = 0;
    while (clip->next < clip->count) {
        error = pasteOne(clip->paths[clip->next], destination, clip->move, buffer, progress);
        if (error)
            break;
        ++clip->next;
    }
    free(buffer);
    if (!error)
        Clipboard_Clear(clip);
    return error;
}
