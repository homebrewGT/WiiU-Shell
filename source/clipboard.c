#include "clipboard.h"
#include "listing.h"
#include "tree_scan.h"
#include "storage.h"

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

void Clipboard_Skip(Clipboard *clip) {
    if (!clip->conflict.path[0] || clip->next >= clip->count)
        return;
    clip->conflict = (PasteConflict){0};
    if (++clip->next == clip->count)
        Clipboard_Clear(clip);
}

// Keep the extension on files and never split a UTF-8 character. Skip
// names reserved by the rest of this batch as well as existing entries.
static int alternateName(Clipboard *clip, const char *dir, const char *name, bool folder, CopyProgress progress) {
    const char *ext = folder ? NULL : strrchr(name, '.');
    if (!ext || ext == name)
        ext = name + strlen(name);
    size_t capacity = 510 - strlen(dir);
    if (capacity > 255)
        capacity = 255;
    for (int i = 2; i <= 9999; ++i) {
        char suffix[16], candidate[256], path[512];
        snprintf(suffix, sizeof(suffix), " (%d)", i);
        size_t tail = strlen(suffix) + strlen(ext);
        if (capacity <= tail)
            break;
        size_t prefix = ext - name;
        if (prefix > capacity - tail)
            prefix = capacity - tail;
        while (prefix && ((unsigned char)name[prefix] & 0xc0) == 0x80)
            --prefix;
        if (!prefix)
            break;
        memcpy(candidate, name, prefix);
        strcpy(candidate + prefix, suffix);
        strcat(candidate, ext);
        if (!Listing_MakePath(path, dir, candidate))
            break;
        if (!(i % 16) && progress && !progress("Checking names", candidate, 0, 1))
            return ECANCELED;
        bool reserved = false;
        for (int j = clip->next + 1; j < clip->count; ++j) {
            const char *slash = strrchr(clip->paths[j], '/');
            if (slash && !strcasecmp(slash + 1, candidate)) {
                reserved = true;
                break;
            }
        }
        struct stat st;
        if (reserved || !stat(path, &st))
            continue;
        if (errno != ENOENT)
            return errno;
        strcpy(clip->conflict.alternative, path);
        return 0;
    }
    // Still allow Skip and Cancel if no sibling name fits.
    return 0;
}

static int replaceFile(const char *src, const char *dst, const char *backup, bool move,
                       void *buffer, CopyProgress progress) {
    // Move the old file to a free sibling first. Restore it on any copy,
    // verification or rename failure. No directory is ever replaced.
    if (rename(dst, backup))
        return errno;
    int result = move ? rename(src, dst) : FS_CopyVerifiedFile(src, dst, buffer, progress);
    if (result) {
        int error = errno ? errno : EIO;
        struct stat st;
        if (!stat(dst, &st) || errno != ENOENT || rename(backup, dst))
            return PASTE_RESTORE_FAILED;
        return error;
    }
    return remove(backup) ? PASTE_BACKUP_LEFT : 0;
}

// Size a batch before creating output. Stop at an unresolved collision so
// skipped items never consume the space budget. Renames need no copy space.
static int prepareCopy(Clipboard *clip, const char *dir, bool single, CopyProgress progress) {
    if (clip->next < clip->plannedEnd)
        return 0;
    clip->plannedBytes = 0;
    for (int i = clip->next; i < clip->count; ++i) {
        const char *src = clip->paths[i];
        const char *name = strrchr(src, '/');
        if (!name)
            return EINVAL;
        ++name;
        struct stat st;
        if (i > clip->next) {
            char dst[512];
            if (!Listing_MakePath(dst, dir, name) || !stat(dst, &st) || errno != ENOENT)
                break;
        }
        if (progress && !progress("Checking space", name, 0, 1))
            return ECANCELED;
        if (stat(src, &st))
            return errno;
        if (S_ISDIR(st.st_mode)) {
            TreeScan scan;
            Tree_Start(&scan, src, NULL);
            unsigned steps = 0;
            while (scan.running) {
                Tree_Step(&scan);
                if (!(++steps % 32) && progress && !progress("Measuring folder", name, 0, 1)) {
                    Tree_Free(&scan);
                    return ECANCELED;
                }
            }
            bool incomplete = scan.skipped != 0;
            clip->plannedBytes += scan.bytes;
            Tree_Free(&scan);
            if (incomplete)
                return EIO;
        } else if (S_ISREG(st.st_mode)) {
            if (sizeof(st.st_size) > 4 && (uint64_t)st.st_size > UINT32_MAX)
                return EFBIG;
            clip->plannedBytes += (uint32_t)st.st_size;
        } else
            return ENOTSUP;
        clip->plannedEnd = i + 1;
        if (single)
            break;
    }
    clip->spaceKnown = Storage_Query(&clip->availableBytes, NULL);
    if (clip->spaceKnown && clip->plannedBytes > clip->availableBytes)
        return ENOSPC;
    if (progress && !progress("Copying", strrchr(clip->paths[clip->next], '/') + 1, 0, 1))
        return ECANCELED;
    return 0;
}

static int pasteOne(Clipboard *clip, const char *dir, void *buffer, CopyProgress progress) {
    const char *src = clip->paths[clip->next];
    PasteConflict pending = clip->conflict;
    clip->conflict = (PasteConflict){0};
    const char *slash = strrchr(src, '/');
    char dst[512];
    if (!slash || !Listing_MakePath(dst, dir, slash + 1))
        return ENAMETOOLONG;
    size_t len = strlen(src);
    // On the SD card, case-only differences refer to the same item. Keeping
    // both in place always creates a sibling copy, even for a queued move.
    bool sameItem = !strcasecmp(src, dst);
    bool move = clip->move && !sameItem;
    if (!strncasecmp(src, dst, len) && dst[len] == '/')
        return EINVAL;
    const char *stage = move ? "Moving" : clip->next < clip->plannedEnd ? "Copying" : "Preparing copy";
    if (progress && !progress(stage, slash + 1, 0, 1))
        return ECANCELED;
    struct stat target;
    if (!stat(dst, &target)) {
        struct stat source, other;
        if (!sameItem && stat(src, &source))
            return errno;
        bool files = !sameItem && S_ISREG(source.st_mode) && S_ISREG(target.st_mode);
        bool confirmed = pending.choice == PASTE_REPLACE && pending.replaceable && files &&
                         pending.size == (uint64_t)target.st_size && pending.modified == target.st_mtime;
        if ((pending.choice == PASTE_KEEP_BOTH || confirmed) && !strcmp(pending.path, dst) &&
            pending.alternative[0] && stat(pending.alternative, &other) && errno == ENOENT) {
            if (confirmed) {
                if (!move) {
                    int check = prepareCopy(clip, dir, true, progress);
                    if (check)
                        return check;
                }
                int rc = replaceFile(src, dst, pending.alternative, move, buffer, progress);
                if (rc == PASTE_BACKUP_LEFT || rc == PASTE_RESTORE_FAILED)
                    strcpy(clip->conflict.alternative, pending.alternative);
                return rc;
            }
            strcpy(dst, pending.alternative);
        } else {
            int err = alternateName(clip, dir, slash + 1, S_ISDIR(sameItem ? target.st_mode : source.st_mode), progress);
            if (err)
                return err;
            strcpy(clip->conflict.path, dst);
            clip->conflict.sameItem = sameItem;
            clip->conflict.replaceable = files && clip->conflict.alternative[0];
            clip->conflict.size = target.st_size;
            clip->conflict.modified = target.st_mtime;
            return EEXIST;
        }
    } else if (sameItem || errno != ENOENT)
        return errno;
    if (move) {
        if (!rename(src, dst))
            return 0;
        int error = errno;
        // Some volumes reject a directory rename even with a new target.
        // Do not start a fallback on media failure or a read-only card.
        if (error == EROFS || error == EIO || error == ENOSPC || error == EEXIST ||
            !FS_DirExists(src))
            return error;
        int check = prepareCopy(clip, dir, true, progress);
        if (check)
            return check;
        if (FS_MoveFolder(src, dst, buffer, progress))
            return errno ? errno : EIO;
    } else {
        int check = prepareCopy(clip, dir, clip->move, progress);
        if (check)
            return check;
        if (FS_CopyTree(src, dst, buffer, progress))
            return errno ? errno : EIO;
    }
    return 0;
}

int Clipboard_Paste(Clipboard *clip, const char *destination, CopyProgress progress) {
    return Clipboard_PasteBatch(clip, destination, progress, NULL);
}

int Clipboard_PasteBatch(Clipboard *clip, const char *destination, CopyProgress progress, PasteBatch *batch) {
    if (clip->next >= clip->count)
        return EINVAL;
    clip->plannedEnd = 0;
    clip->plannedBytes = 0;
    clip->spaceKnown = false;
    // Cafe FS transfers whole cache lines when the buffer is aligned.
    void *buffer = memalign(64, FS_COPY_CHUNK);
    if (!buffer) {
        clip->conflict = (PasteConflict){0};
        return ENOMEM;
    }
    int error = 0;
    while (clip->next < clip->count) {
        // Reuse a decision only on a newly inspected, compatible collision.
        // A changed target during the retry must go back to the prompt.
        bool retry = clip->conflict.choice != PASTE_ASK;
        char candidate[512] = {0};
        if (batch && !batch->first[0]) {
            const char *name = strrchr(clip->paths[clip->next], '/');
            if (clip->conflict.choice == PASTE_KEEP_BOTH)
                strcpy(candidate, clip->conflict.alternative);
            else if (name)
                Listing_MakePath(candidate, destination, name + 1);
        }
        bool duplicate = clip->conflict.sameItem && clip->conflict.choice == PASTE_KEEP_BOTH;
        error = pasteOne(clip, destination, buffer, progress);
        if (batch && !retry && error == EEXIST && clip->conflict.path[0]) {
            if (batch->apply == PASTE_SKIP) {
                ++batch->skipped;
                ++clip->next;
                clip->conflict = (PasteConflict){0};
                error = 0;
                continue;
            }
            if ((batch->apply == PASTE_REPLACE && clip->conflict.replaceable) ||
                (batch->apply == PASTE_KEEP_BOTH && clip->conflict.alternative[0])) {
                clip->conflict.choice = batch->apply;
                continue;
            }
        }
        if (!error || error == PASTE_BACKUP_LEFT) {
            if (batch) {
                if (!batch->first[0])
                    strcpy(batch->first, candidate);
                batch->duplicated |= duplicate;
            }
            ++clip->next;
        }
        if (error)
            break;
    }
    free(buffer);
    if (!error)
        Clipboard_Clear(clip);
    return error;
}
