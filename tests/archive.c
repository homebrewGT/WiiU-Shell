#include "archive.h"
#include "progress_bar.h"
#include <assert.h>
#include <stdio.h>
#include <unistd.h>

static unsigned entries;

void ProgressBar_DisplayProgress(const char *action, const char *name, uint32_t current, uint32_t total) {
    (void)action;
    (void)name;
    assert(current <= total);
    entries = current;
}

int main(void) {
    assert(!Archive_ExtractZip("good.zip", "out/"));
    assert(entries == 102);
    FILE *file = fopen("out/sub/dir/test", "rb");
    assert(file && !fseek(file, 0, SEEK_END) && ftell(file) == 150000);
    fclose(file);
    assert(Archive_ExtractZip("bad.zip", "out/"));
    assert(access("outside", F_OK));
    assert(Archive_ExtractZip("missing.zip", "out/"));
    puts("ZIP tests passed");
}
