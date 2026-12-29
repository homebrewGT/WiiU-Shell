#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
${CC:-cc} -std=gnu11 -g -Wall -Wextra -Werror -fsanitize=address,undefined \
    -Iinclude tests/editor.c source/editor.c -Wl,--wrap=rename,--wrap=write -o "$work/editor"
mkdir "$work/docs"
(cd "$work/docs" && ../editor)
${CC:-cc} -std=gnu11 -g -Wall -Wextra -Werror -fsanitize=address,undefined \
    -Iinclude tests/browser_view.c source/browser_view.c -o "$work/view"
"$work/view"
${CC:-cc} -std=gnu11 -g -Wall -Wextra -Werror -fsanitize=address,undefined \
    -Iinclude tests/bookmarks.c source/bookmarks.c source/config.c -o "$work/marks"
mkdir "$work/settings"
(cd "$work/settings" && ../marks)
${CC:-cc} -std=gnu11 -g -Wall -Wextra -Werror -fsanitize=address,undefined \
    -Iinclude tests/listing.c source/listing.c source/fs.c -o "$work/check"
${CC:-cc} -std=gnu11 -g -Wall -Wextra -Werror -fsanitize=address,undefined \
    -Iinclude tests/tree_scan.c source/listing.c source/tree_scan.c -o "$work/scan"
${CC:-cc} -std=gnu11 -g -Wall -Wextra -Werror -fsanitize=address,undefined \
    -Iinclude tests/transfers.c source/clipboard.c source/tree_scan.c source/storage_query.c source/fs.c source/listing.c \
    -Wl,--wrap=rename -o "$work/transfers"
${CC:-cc} -std=gnu11 -g -Wall -Wextra -Werror -fsanitize=address,undefined \
    -Iinclude tests/text_reader.c source/text_reader.c -o "$work/reader"
mkdir "$work/text"
(cd "$work/text" && ../reader)
mkdir "$work/files"
(cd "$work/files" && ../transfers)
${CC:-cc} -std=gnu11 -g -Wall -Wextra -Werror -fsanitize=address,undefined \
    -Iinclude tests/conflicts.c source/clipboard.c source/tree_scan.c source/storage_query.c source/fs.c source/listing.c \
    -Wl,--wrap=write,--wrap=rename,--wrap=remove -o "$work/conflicts"
mkdir "$work/collisions"
(cd "$work/collisions" && ../conflicts)
${CC:-cc} -std=gnu11 -g -Wall -Wextra -Werror -fsanitize=address,undefined \
    -Iinclude tests/usage.c source/usage.c source/tree_scan.c source/listing.c -o "$work/usage"
mkdir "$work/analysis"
(cd "$work/analysis" && ../usage)
${CC:-cc} -std=gnu11 -g -Wall -Wextra -Werror -fsanitize=address,undefined \
    -Iinclude tests/usage_cache.c source/usage_cache.c source/usage.c source/tree_scan.c source/listing.c -o "$work/cache"
mkdir "$work/index"
(cd "$work/index" && ../cache)
${CC:-cc} -std=gnu11 -g -Wall -Wextra -Werror -fsanitize=address,undefined \
    -Iinclude tests/batch.c source/clipboard.c source/tree_scan.c source/fs.c source/listing.c -o "$work/batch"
mkdir "$work/group"
(cd "$work/group" && ../batch)
# Use host SDL2 where available to exercise the worker and UI cancellation.
if [ -z "${TEST_SDL_FLAGS:-}" ] && command -v pkg-config >/dev/null && pkg-config --exists sdl2; then
    TEST_SDL_FLAGS=$(pkg-config --cflags --libs sdl2)
fi
if [ -n "${TEST_SDL_FLAGS:-}" ]; then
    ${CC:-cc} -std=gnu11 -g -Wall -Wextra -Werror -fsanitize=address,undefined \
        -DWITH_SDL -Iinclude tests/transfers.c source/clipboard.c source/tree_scan.c source/storage_query.c source/transfer.c \
        source/fs.c source/listing.c -Wl,--wrap=rename,--wrap=SDL_CreateThreadWithStackSize $TEST_SDL_FLAGS -o "$work/worker"
    mkdir "$work/threaded"
    (cd "$work/threaded" && ../worker)
    ${CC:-cc} -std=gnu11 -g -Wall -Wextra -Werror -fsanitize=address,undefined \
        -Iinclude tests/storage.c source/storage.c source/storage_query.c -Wl,--wrap=statvfs $TEST_SDL_FLAGS -o "$work/storage"
    "$work/storage"
fi
# Render text offscreen and check the actual pixels against the UI bounds.
if [ -z "${TEST_LAYOUT_FLAGS:-}" ] && command -v pkg-config >/dev/null &&
   pkg-config --exists sdl2 SDL2_ttf SDL2_image SDL2_mixer SDL2_gfx; then
    TEST_LAYOUT_FLAGS=$(pkg-config --cflags --libs sdl2 SDL2_ttf SDL2_image SDL2_mixer SDL2_gfx)
fi
if [ -n "${TEST_LAYOUT_FLAGS:-}" ]; then
    ${CC:-cc} -std=gnu11 -g -fsanitize=address,undefined -ffunction-sections -Wl,--gc-sections \
        -Iinclude tests/layout.c source/config.c source/SDL_helper.c source/SDL_FontCache.c \
        $TEST_LAYOUT_FLAGS -lm -o "$work/layout"
    "$work/layout"
fi
mkdir "$work/tree"
(cd "$work/tree" && ../scan)
mkdir "$work/data"
(cd "$work/data" && ../check)
${CC:-cc} -std=gnu11 -g -fsanitize=address,undefined -Iinclude -Iinclude/minizip \
    tests/archive.c source/minizip/*.c source/fs.c source/listing.c -lz -o "$work/archive"
cd "$work/data"
mkdir out
python3 - <<'PY'
from zipfile import ZipFile, ZIP_DEFLATED
with ZipFile("good.zip", "w", compression=ZIP_DEFLATED) as archive:
    archive.writestr("empty/", "")
    archive.writestr("sub/dir/test", "123" * 50000)
    for i in range(100):
        archive.writestr(f"sub/{i}", "sample")
with ZipFile("bad.zip", "w") as archive:
    archive.writestr("../outside", "sample")
PY
../archive
