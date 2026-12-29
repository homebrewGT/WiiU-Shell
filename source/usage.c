#include "usage.h"

#include <sys/stat.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static void rankFile(void *context, const char *path, uint64_t bytes) {
    UsageScan *usage = context;
    UsageFile *top = usage->largest;
    int pos = usage->top;
    if (pos == USAGE_TOP && bytes <= top[pos - 1].bytes)
        return;
    while (pos && top[pos - 1].bytes < bytes)
        --pos;
    if (usage->top < USAGE_TOP)
        ++usage->top;
    memmove(top + pos + 1, top + pos, (usage->top - pos - 1) * sizeof(*top));
    top[pos].bytes = bytes;
    strcpy(top[pos].path, path);
}

static int bySize(const void *a, const void *b) {
    const UsageItem *x = a, *y = b;
    if (x->bytes != y->bytes)
        return x->bytes > y->bytes ? -1 : 1;
    return strcasecmp(x->entry->name, y->entry->name);
}

bool Usage_Start(UsageScan *usage, const Listing *listing, const char *root) {
    *usage = (UsageScan){.root = root};
    if (!listing->count)
        return true;
    usage->items = calloc(listing->count, sizeof(UsageItem));
    usage->largest = malloc(USAGE_TOP * sizeof(UsageFile));
    if (!usage->items || !usage->largest) {
        Usage_Free(usage);
        return false;
    }
    for (int i = 0; i < listing->count; ++i) {
        const File *entry = &listing->items[i];
        if (strcmp(entry->name, ".."))
            usage->items[usage->count++].entry = entry;
    }
    return true;
}

void Usage_Step(UsageScan *usage) {
    if (usage->index >= usage->count)
        return;
    UsageItem *item = &usage->items[usage->index];
    TreeScan *tree = &usage->tree;
    if (!tree->running) {
        char path[512];
        if (!Listing_MakePath(path, usage->root, item->entry->name)) {
            item->partial = true;
            ++usage->skipped;
        } else if (!item->entry->isDir) {
            item->bytes = item->entry->size;
            ++usage->files;
            rankFile(usage, path, item->bytes);
        } else {
            Tree_Start(tree, path, NULL);
            tree->onFile = rankFile;
            tree->context = usage;
            tree->ignore = usage->ignore;
            tree->onDir = usage->onDir;
            tree->dirContext = usage->dirContext;
            if (tree->onDir) {
                struct stat st;
                tree->onDir(tree->dirContext, path, stat(path, &st) ? -1 : st.st_mtime);
            }
        }
    } else
        Tree_Step(tree);

    if (tree->running)
        return;
    if (tree->skipped || tree->files) {
        item->bytes = tree->bytes;
        item->partial = tree->skipped != 0;
        usage->skipped += tree->skipped;
        usage->files += tree->files;
    }
    Tree_Free(tree);
    usage->bytes += item->bytes;
    if (++usage->index == usage->count)
        Usage_Sort(usage);
}

void Usage_Sort(UsageScan *usage) {
    if (usage->count)
        qsort(usage->items, usage->count, sizeof(UsageItem), bySize);
}

void Usage_Free(UsageScan *usage) {
    Tree_Free(&usage->tree);
    free(usage->items);
    free(usage->largest);
    *usage = (UsageScan){0};
}
