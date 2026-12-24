#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "archive.h"
#include "fs.h"
#include "progress_bar.h"
#include "unzip.h"

#define EXTRACT_CHUNK (64 * 1024)

// Keep the process working directory unchanged, including on errors.
static int extractEntry(unzFile zip, const char *src, const char *dst, void *buffer) {
    char path[512];
    size_t base = strlen(dst);
    if (!base || dst[base - 1] != '/' || base >= sizeof(path))
        return -1;
    memcpy(path, dst, base);
    char *name = path + base;
    unz_file_info info;
    if (unzGetCurrentFileInfo(zip, &info, name, sizeof(path) - base, NULL, 0, NULL, 0) != UNZ_OK ||
        !info.size_filename || info.size_filename >= sizeof(path) - base)
        return -1;
    name[info.size_filename] = 0;
    if (strlen(name) != info.size_filename || name[0] == '/' || strpbrk(name, "\\:"))
        return -1;
    for (char *part = name; *part;) {
        size_t length = strcspn(part, "/");
        if (!length || (length == 1 && *part == '.') || (length == 2 && !strncmp(part, "..", 2)))
            return -1;
        part += length;
        if (*part)
            ++part;
    }

    char *slash = strrchr(name, '/');
    if (slash && !slash[1]) {
        *slash = 0;
        if (!FS_MakeDir(path) || FS_DirExists(path))
            return 0;
        return FS_RecursiveMakeDir(path);
    }
    if (!strcasecmp(path, src) || unzOpenCurrentFile(zip) != UNZ_OK)
        return -1;

    FILE *out = fopen(path, "wb");
    if (!out && slash) {
        *slash = 0;
        FS_RecursiveMakeDir(path);
        *slash = '/';
        out = fopen(path, "wb");
    }
    int result = -1;
    if (out) {
        while ((result = unzReadCurrentFile(zip, buffer, EXTRACT_CHUNK)) > 0) {
            if (fwrite(buffer, 1, result, out) != (size_t)result) {
                result = -1;
                break;
            }
        }
        if (fclose(out))
            result = -1;
    }
    int closed = unzCloseCurrentFile(zip);
    return result ? result : closed;
}

int Archive_ExtractZip(const char *src, const char *dst) {
    unzFile zip = unzOpen(src);
    if (!zip)
        return -1;
    void *buffer = malloc(EXTRACT_CHUNK);
    unz_global_info info;
    int result = buffer ? unzGetGlobalInfo(zip, &info) : -1;
    const char *name = strrchr(src, '/');
    for (unsigned i = 0; !result && i < info.number_entry; ++i) {
        if (i && (result = unzGoToNextFile(zip)) != UNZ_OK)
            break;
        result = extractEntry(zip, src, dst, buffer);
        if (!result)
            ProgressBar_DisplayProgress("Extracting", name ? name + 1 : src, i + 1, info.number_entry);
    }
    free(buffer);
    int closed = unzClose(zip);
    return result ? result : closed;
}
