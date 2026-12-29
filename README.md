# Wii U Shell Enhanced

**Version 1.6.0-test2** · [Previous release 1.1.0](https://github.com/homebrewGT/WiiU-Shell/releases/tag/v1.1.0) · [GNU GPL v3](LICENSE)

Wii U Shell Enhanced is a community edition of the WiiU-Shell file manager.
Use the GamePad to browse your SD card, search folders, copy or move files
and edit text or source files.

This unofficial edition builds on **Joel16**’s [NX-Shell](https://github.com/joel16/NX-Shell),
the Wii U port by **rw-r-r-0644**, and **Xpl0itU**’s
[WiiU-Shell](https://github.com/Xpl0itU/WiiU-Shell/tree/ead53a866c2064575a769b688affc0bb34f2209a).
See [developers and credits](#developers-and-credits) for the other contributors.

## Install or update

Choose the Aroma or RPX test package for your loader.
Back up your existing build and important files. Extract **one** package at
the root of your SD card. For a manual installation, use the following paths.

| Loader | Files in `sd:/wiiu/apps/WiiU-Shell/` |
| --- | --- |
| Aroma | `WiiU-Shell.wuhb` |
| RPX-compatible Homebrew Launcher | `WiiU-Shell.rpx`, `icon.png` and `meta.xml` |

Both formats embed their resources. The app appears as **Wii U Shell Enhanced**.
The executable names and data directory stay unchanged, so you can keep
`sd:/wiiu/WiiU-Shell/config.cfg` and `lastdir.txt`. Open **Minus → Settings →
About** to check the version, developers and license.

## New in 1.6.0-test2

- Split and Single now share the same toolbar background as Search in both themes. The touch targets and **L** shortcut are unchanged.

## New in 1.6.0-test

- The [storage analyzer](#storage-analyzer) saves the last complete analysis. It checks the index before reusing results. Press **X** for a full rescan and a comparison with the previous file count and size.
- **Actions** now shows the item name or marked count, a two-column grid with icons and descriptions, a distinct Delete action and a fixed footer. Copy, Move and the separate delete confirmation keep their previous behavior.
- The first launch shows a two-page GamePad guide. Use **A** for Next or Done, **L** for Previous and **B** to close early. Reopen it under **Minus → Settings → GamePad controls**. The app stores the dismissal in the existing configuration file.
- Original GamePad-style button graphics identify shortcuts throughout the browser, Actions, dialogs, transfer progress, search, bookmarks, analyzer, settings, image viewer, audio player, text reader and editor. The [vector artwork](assets/controls.svg) and [runtime sprite sheet](romfs/res/drawable/controls.png) are included in the source.

## New in 1.5.0-test

- Press **L** to [browse two folders side by side](#dual-panel-navigation). Copy and Move switch focus to the other panel. Check the destination and press **R** to paste.
- Open text in the reader and press **A** to [edit it](#editing-text). Create a file with **X → +** in the browser. The editor has numbered lines, a fixed-width font, undo and redo, and verified saves with backups.
- C and C++ source and header files now open directly in the reader, alongside XML, JSON, logs and other text formats.

## New in 1.4.0-test2

- The Minus menu and toolbar Search button share a set of rounded outline icons. Both themes use the same spacing and alignment. Bookmarks now has a ribbon icon.
- Menu order, shortcuts and touch targets are unchanged.

## New in 1.4.0-test

- See the amount copied, percentage, average speed and estimated time remaining during longer transfers.
- Check SD free space before copying. A low-space warning shows how much space the copy needs and how much is available.
- Use **Y** or tap **Apply to all** to resolve repeated name conflicts in a single paste.
- Open **Storage analyzer** from the sidebar to rank files and folders by size and find the 50 largest files in the current tree. Version 1.6 adds a persistent index.

## New in 1.3.0-test2

- The status bar shows the number of files and folders in the current directory, excluding **Parent folder**. After you mark items, it shows both counts, such as **100 of 120 selected**. The limit remains 256 per batch.
- SD space now includes the total card capacity when the Wii U reports it. The background check still shows free space if the capacity is unavailable.
- Paste into the same folder to duplicate a file or a whole folder with **Keep both (copy)**. You can also skip the item or cancel and choose a different destination.

## New in 1.3.0-test

- Press **ZL** to mark the contents of the current folder and **ZR** to clear the marks. Both commands are also available by touch at the bottom of **Actions**. The status bar shows how many items are marked.
- The browser skips **Parent folder**. In folders with over 256 items, **First 256** selects the first 256 in the current sort order. Clearing marks leaves the clipboard intact.
- Check SD free space in the status bar between notifications. The app checks in the background at startup, after file operations and when opening the sidebar. If the system cannot report free space, the label says **SD space unavailable**.
- Resolve [copy and move conflicts](#copy-and-move) one item at a time. The prompt shows the source and destination paths.
- The delete prompt shows how many items will be deleted, defaults to **No** and has separate touch targets for **Yes** and **No**.

## New in 1.2.0-test5

- Highlight a folder and use **Actions → Bookmark folder** to save it without entering it. The sidebar still lists your bookmarks.
- Choose from seven reader sizes, from 16 to 48 pt. Your previous text size carries over. The reader loads the extra sizes on demand.

## New in 1.2.0-test4

- Save up to 32 [folder bookmarks](#folder-bookmarks) and jump between them with a copy or move queued.
- Choose small, medium or large text while [reading a file](#reading-text). The app remembers your choice.

## Touch navigation in 1.2.0-test3

Tap a file or folder once to highlight it without scrolling. Tap the same
row twice within 400 ms to open it, even when it is already highlighted.
This also applies to **Parent folder**. A drag, checkbox tap, long press or
button press cancels the first tap. Checkboxes and toolbar buttons still
work with one tap.

Hold the name or icon of a file or folder for 600 ms to see **Actions**
while your finger is still down. Lift your finger, then tap an action.
Moving your finger to scroll before the hold completes cancels the gesture.

## New in 1.2.0-test

- Return with **B** or **Parent folder** to restore the folder highlight and scroll position at each level. After a sort change the browser finds the child folder by name.
- Open XML, JSON, LOG, INI, CONF, Markdown, YAML and CSV files in the text reader. For unfamiliar extensions, use **X → Open as text**.
- Search inside a file using the GamePad keyboard. Step through matches, including matches across wrapped rows, and cancel lengthy searches.

## Touch selection in 1.1.1-test

Tapping a checkbox or holding a visible row to open Actions keeps that row
in place. Dragging starts from the current scroll position. Moving the
highlight with Up or Down only scrolls when it reaches the edge of the list.

## What changed in 1.1.0

| Area | Changes |
| --- | --- |
| Browsing | Read each Wii U directory entry’s metadata during enumeration. Reuse the listing for sorting, selection and media navigation. Slow reads show progress and support cancellation. |
| Startup and input | Draw the first screen immediately, repeat held scrolling, poll input while idle and avoid redrawing unchanged screens every frame. Load player graphics on demand. |
| Keyboard | Search, Rename and New folder use the native Wii U software keyboard with UTF-8 input and cancellation. |
| Search and Properties | Search recursively, reveal results in context, count files and folders, and show 64-bit totals, dates, permissions and full paths. |
| File operations | Keep the clipboard across folder changes. Run transfers on a worker thread, report progress and errors, retry unfinished items and verify fallback moves before removing originals. |
| Layout | Fit labels to measured text widths, wrap names and paths, and reserve room for file sizes and header buttons. |
| Text and media | Read large text files on demand, follow the current sort order in the gallery and player, and reuse the browser’s file list. |
| ZIP archives | Extract in chunks, validate entry paths and keep the browser’s working directory unchanged. |
| Preferences and exit | Validate saved settings, restore the last available folder and add an Exit action for Aroma and Homebrew Launcher. |
| Build and testing | Produce WUHB and RPX from the same build, include launcher metadata and provide Linux regression tests for browsing, transfers, layout, reading and ZIP extraction. |

## GamePad controls

| Action | Controls |
| --- | --- |
| Split or return to one panel | **L** or tap **Split / Single** |
| Switch panels | **Left / Right** or tap the other panel |
| Create a text file | **X → +** or tap **New text** in Actions |
| Highlight an item | Tap its row once |
| Open an item | **A** or double-tap its row |
| Go up a folder or cancel a scan | **B** |
| Scroll or jump to the first or last entry | Hold **Up / Down** or drag to scroll. In single view, press **Left / Right** to jump. |
| Mark items | **Y** or tap a checkbox, up to 256 items in one directory |
| Mark all or clear marks | **ZL / ZR** in the browser or the buttons at the bottom of **Actions** |
| File actions | **X**, tap the actions icon, or long-press an item |
| Find files and folders | **+** or tap **Search** |
| Paste a pending copy or move | **R** or tap **Paste here** |
| Storage analyzer | **Minus → Up → Up → A** or tap **Storage analyzer** in the sidebar |
| Folder bookmarks | **Minus → Up → A** or tap **Bookmarks** in the sidebar |
| Open the sidebar | **Minus** or tap the top-left menu |
| Exit | **Minus → Down → A** or tap **Exit** in the sidebar |

**Settings** offers dark mode, name sorting in either direction, and size
sorting with the largest or smallest files first. Folders stay ahead of files.
The app calculates folder totals only when requested in Properties. A normal
exit saves the last folder and returns to the Wii U Menu on Aroma or to
Homebrew Launcher when launched there.

## Dual-panel navigation

Press **L** in the browser. Both panels start in the current folder. Tap a
panel header or use **Left / Right** to switch. The colored path and vertical
bar identify the active panel. Each panel remembers its own folder, scroll
position, highlight, marks and parent history. **B** goes up on the active
side. Single tap highlights, double-tap opens and long-press brings up Actions.

1. Open your destination in one panel and your source in the other.
2. Highlight an item or mark several, then choose **X → Copy** or **Move**.
3. Focus switches to the opposite panel. Check the colored **folder path**.
   You can still navigate or switch panels before pressing **R** to paste.
   To paste inside a highlighted subfolder, **open it first**.
4. After a write, both panels refresh. The inactive panel clears its marks
   to avoid stale paths. If its folder disappeared it tries the nearest parent.

Press **L** again to keep the active folder in single view. Closing a panel
does not clear a queued copy or move. On the next launch the app opens one
panel at the last active folder.

## Folder bookmarks

To save a folder from the list, highlight it and press **X**, or hold its
name until Actions appears. Press **Y** or tap **Bookmark folder**. This
saves the highlighted folder and leaves you in the same directory. For
files, the same shortcut still opens **Open as text**.

Open **Minus → Bookmarks** to browse your saved folders. To save the folder
you are currently inside, press **Y** or tap **Add here** on this screen.
Adding it again selects the saved entry without creating a duplicate.

Select a bookmark with **Up / Down** or one tap. Press **A** or double-tap to
open it. Use **Left / Right** or **Prev / Next** for pages. Press **B** to
return. **X** or **Remove** removes the shortcut and leaves its folder intact.

Bookmarks are stored in `sd:/wiiu/WiiU-Shell/bookmarks.txt`. If you rename
or move a folder, remove its old shortcut and add the new location. A missing
folder leaves the browser and clipboard unchanged.

## Search, properties and actions

- **A** opens an item. **B** goes up or cancels a folder change while it scans.
  A count appears for scans taking over 100 ms. Cancellation is checked between
  reads, so a stalled SD read must return first.
- Tap **Search** or press **+** to look for part of a file or folder name in
  the current folder and all subfolders. Start at the SD root to search the
  whole card. ASCII case is ignored. Select a match with **A** or a tap to
  highlight it in its folder. Use left/right or the arrows for pages, **+**
  to edit the query and **B** to leave. Refine broad searches after 4,096 hits.
- **X → Properties** shows the name, parent, type, size in bytes, creation
  and modification dates and permissions when available. Folder totals include
  all nested files and subfolders. An incomplete scan is marked partial. Press
  **X** again for the full path or **B** to exit and stop counting. Long names
  and parent paths wrap within their rows. Use the full path view for text
  shortened with an ellipsis.
- **X** opens Actions. Rename and New Folder use the Wii U software keyboard.
  Use a single filename of up to 255 UTF-8 bytes. The complete path must fit
  the app's 512-byte path buffer, including room for a slash and terminator.
  **Delete** asks for confirmation and permanently removes the selected items
  and their contents. There is no recycle bin.

## Reading text

Double-tap a file or select it and press **A**. The reader recognizes `.txt`, `.cfg`,
`.lua`, `.xml`, `.json`, `.log`, `.ini`, `.conf`, `.md`, `.yaml`, `.yml`, `.csv`,
`.c`, `.h`, `.cpp`, `.hpp`, `.cc`, `.cxx`, `.hxx`, `.asm`, `.s`, `.py`, `.js`,
`.css`, `.html`, `.sh` and `.toml` regardless of letter case. For any other file, including a name without an
extension, highlight it, press **X**, then press **Y** or tap **Open as text**.
The reader opens files read-only and loads text as you scroll. It supports ASCII and UTF-8
with or without a byte order mark, tabs and Windows, Unix or classic Mac
line endings. Invalid UTF-8 bytes appear as question marks. Available glyphs
depend on the Wii U system font.

- Tap the **point size** between the shoulder buttons to cycle through 16, 20, 25, 30, 36, 42 and 48 pt. Press **ZL**
  to shrink or **ZR** to enlarge. The default is 25 pt. The reader keeps the visible match or current
  passage on screen. For a long file, press **B** during formatting to cancel
  and keep the previous size. Closing the reader saves the size in `config.cfg`.
- Drag or hold **Up / Down** to scroll one line at a time.
- Tap **Prev / Next**, press **Left / Right**, or use **L / R** to page.
- Tap **Find** or press **+** to search from the beginning of this file. The
  search ignores ASCII letter case and matches other UTF-8 bytes exactly.
  A bar marks each matching row and an underline shows the current match.
- Use **X** for the next match and **Y** for the previous one, or tap the
  corresponding controls. Search stops at the first or last match. Press
  **+** to edit or restart the search.
- Press **B** while searching or opening a distant match to cancel and keep
  your place. The first jump into a long file may take time while the reader
  indexes wrapped rows. Later jumps reuse the offsets until you close the file.
- Press **B** or tap the back arrow to return to the same file in the browser.

## Editing text

Open an existing file in the reader and press **A** or tap **Edit**. To jump
to a particular string, use **Find** first and keep the match visible.
To start a blank document, choose **Actions → New text** and enter the full
name with its extension. The file is created only when you save.

| In the editor | Control |
| --- | --- |
| Move the cursor | Tap the text or use the D-pad. Drag vertically to scroll or horizontally along a long line. |
| Change pages or jump | **L / R** or tap **Go to line** |
| Edit the underlined section | **A** opens the Wii U keyboard with that text filled in |
| Insert without replacing | **X** opens an empty keyboard at the cursor |
| Add a line, split, join, duplicate, delete, insert a tab, indent, outdent or backspace | **Y → Line tools** |
| Undo or redo | **ZL / ZR**, up to 32 changes within the history memory budget |
| Save to a different name | **Y → Save a copy** leaves the current buffer open |
| Save | **+**. An asterisk indicates unsaved changes. |
| Close | **B**. With unsaved edits, choose Keep editing, Save and close, or Discard changes. |

The editor accepts plain ASCII and valid UTF-8 up to 2 MiB. Larger files,
binary data with control bytes and unsupported encodings stay in the reader.
Use UTF-8 for XML. The editor does not interpret XML or validate syntax.
Glyph coverage depends on the font. Tabs display at four-column stops. The
editor preserves the UTF-8 BOM, existing CRLF, LF or CR line endings, trailing
spaces and final newline outside your edits. New lines inherit local line
endings and indentation. New documents default to LF.

The keyboard edits a section of up to 120 UTF-8 bytes around the cursor.
Move the cursor to edit a different section of a long line. Indentation,
literal tabs and trailing spaces stay outside the field. Use **Insert**,
**Backspace** or **Line tools** to change them. Keyboard results over 255
bytes are rejected. Clearing an entire section requires confirmation.
Reader wrapping never inserts line breaks in the file.

Saving writes a temporary sibling, flushes it, checks its bytes and compares
the on-card original with the previously loaded or saved bytes. If the file
has changed, use **Save a copy** with a fresh name. The first replacement per
editing session keeps a sibling backup such as `main.c.bak` or `main.c.bak.2`.
Further saves in that session normally reuse the original backup and remove
the intermediate rollback file. Backups take SD space. Remove them after
verifying your work. Leave room for the temporary file and avoid removing
the card or powering off during a save. If replacement and rollback both
fail, the editor identifies the backup to restore. Forced exits can lose
unsaved edits.

## Storage analyzer

Open the folder you want to measure, then choose **Minus → Storage analyzer**.
Start at the SD root for a card-wide scan. Press **B** or tap the back
arrow to cancel a scan or leave the results.

After a complete scan, Shell saves one index for the last folder analyzed in
`sd:/wiiu/WiiU-Shell/usage.idx`. It contains paths, sizes, folder timestamps
and summary data. It does not contain file contents or thumbnails. The index
is excluded from the analysis and capped at 1 MiB. Installation can temporarily
require room for a second copy. If the index is too large or the card is
read-only, the report remains available in memory. Canceled or incomplete
scans leave the previous index in place. Remove the file with Shell closed
to forget the saved analysis.

When you reopen that folder, Shell checks the immediate entries, remembered
directory timestamps, sizes of the top files and available SD space and
capacity when reported. A successful check displays **Saved results** and
skips walking all files. A different folder, detected change, invalid index
or file operation in Shell triggers a new analysis. An unrelated change to
SD free space may also trigger one. For the same folder a complete rescan
shows the net change in bytes and number of files.

Pressing **X** or tapping **Rescan** forces a fresh scan. Use it after editing the SD card on
another device if you need exact results. FAT32 can leave directory times
unchanged when a nested file changes. A change outside the largest 50 files
that does not change allocated space may pass the quick check.

The overview ranks immediate children by size. Folder totals include nested
files. Each bar shows the item's percentage of the file bytes measured under
the current folder. The filesystem uses extra space for allocation and metadata,
so totals can differ from the card's used space. **Partial results** means some
entries could not be read. A **~** marks an incomplete total.

Press **Y** or tap **Top files** for up to 50 of the largest files anywhere
under the current folder. Press **Y** again for the overview. Use **Up / Down**
to select, **Left / Right** or **L / R** to change pages, and **A** or a tap
to reveal a result in the browser. The clipboard stays available.

## Copy and move

1. Highlight the actual file or folder in its parent directory. The **Parent folder**
   shortcut is for navigation. For multiple items in one directory, mark them with **Y**.
2. Press **X** and choose **Copy** or **Move**. The header shows the pending item
   or count. Navigate with **A** and **B** to open the destination. Closing Actions,
   selecting another item, searching or creating a folder keeps the clipboard.
3. Press **R** or tap **Paste here**. Actions also offers **Paste here** and
   **Clear clipboard**. A new Copy or Move replaces the clipboard.
   A successful paste clears it. If a batch stops, only unfinished items stay queued.

To duplicate something in place, press **R** in its original folder and choose
**Keep both (copy)**. This keeps the original and creates a numbered copy,
even if you queued Move. To move the original elsewhere instead, cancel the
prompt and navigate to another folder. You cannot paste a folder inside itself
or one of its descendants.

When a name already exists, tap a choice or use **Up / Down** and **A**.

| Choice | Effect |
| --- | --- |
| **Cancel** or **B** | Stop here. Press **R** to retry the unfinished items here or in another folder. Completed transfers stay in place. |
| **Skip** | Leave both originals alone, remove this item from the queue and continue. |
| **Keep both** | Use the suggested name, such as `notes (2).txt`. For a folder this keeps the entire tree separate. |
| **Replace file** | Review the two paths and confirm a second time. Only available for two distinct regular files. An item cannot replace itself. |

When more items are queued, press **Y** or tap **Apply to all** before choosing
Skip, Keep both or Replace. It starts off for every paste. Replace all requires
a second confirmation and only applies to distinct regular files. A conflict
that needs a different choice opens a new prompt with Apply to all off. Cancel
or retry to clear the prior choice.

The app never merges folders during paste. Keep both and Replace require a free
numbered name that fits the path limit. Replace temporarily renames the destination
to that numbered name. For a copy, it verifies the new contents before removing
the old file. A failed replacement attempts to restore the original. If the app
reports a saved backup or loses power, check the destination for the numbered
file before retrying. An interrupted folder transfer can leave a partial tree.
These choices apply to paste operations. ZIP extraction has its own behavior.

Before writing, the app measures the next group of copies up to a name
conflict and checks SD free space. This can take time for large folder trees.
An insufficient-space warning leaves that group queued. A successful rename
needs no scan. If the SD space query fails the copy can still proceed. The
check uses file sizes, so allocation overhead or other writes can still
cause a full-card error.

The progress view shows the current item number and the percentage and bytes
for the current group. Speed and estimated time remaining appear once data
has started moving and at least half a second has elapsed. The estimate
restarts for each new group and for verification. Quick renames and very short
copies may finish before the display updates.

A transfer normally uses one worker thread for SD access while the main thread
handles progress and GamePad input. If the thread cannot start, the transfer runs
on the main thread. Press **B** to request cancellation during measurement, copy or verification.
A pending SD operation may have to finish first. The browser resumes when the
transfer ends. Search and Properties scan in small batches on the main thread.

Move first tries a filesystem rename. If the filesystem rejects a folder rename
and allows a fallback, the app copies the entire folder and compares file contents
byte for byte before removing originals. This needs enough space for a second copy.
The final removal step cannot be canceled. If removal fails, some originals may
remain alongside the verified destination. Keep backups and avoid modifying
the same files from other apps during a transfer.

## Images, audio and archives

The gallery shows controls briefly. Tap the center of the picture to bring
them back or hide them. The player shows shortcuts for playback, track
navigation, shuffle, repeat and returning to the browser.

- **Images** include PNG, JPG, GIF and BMP. Use **Left / Right**, **L / R** or
  tap the screen edges to change images. Hold **Up / Down** to zoom. **B** returns.
- **Audio** includes OGG, WAV and MOD. Press **A** to pause or resume, **X**
  for shuffle, **Y** for repeat, **L / R** to change tracks and **B** to leave.
  Playback depends on the codecs available in SDL_mixer.
- **ZIP** files extract immediately into the current folder when opened.
  Absolute paths, parent traversal and invalid entry names are rejected.
  **Extraction can replace existing files with matching names.** Put the ZIP
  in a new, empty folder before opening it. Interrupted extraction may leave
  partial output.

## Build from source

The Dockerfile pins devkitPro with Wii U SDL 2.32.10 and libromfs-wiiu. Older
SDL packages may lack the GamePad keyboard API. From the source directory run

```sh
docker build -t wiiu-shell-builder .
docker run --rm -v "$PWD:/project" wiiu-shell-builder make -j4
```

With the same toolchain and libromfs-wiiu already installed, run `make -j4`.
It produces both RPX and WUHB files. Run `tests/run.sh` on Linux with a C compiler,
AddressSanitizer, UndefinedBehaviorSanitizer, zlib development headers and Python 3.
With SDL2 development headers and pkg-config, the suite also tests the transfer
worker, cancellation and background free-space checks. You can specify host SDL2 flags in `TEST_SDL_FLAGS`.
The offscreen layout test runs when pkg-config finds SDL2, SDL2_ttf, SDL2_image,
SDL2_mixer and SDL2_gfx, or when you provide `TEST_LAYOUT_FLAGS` for the host.

### Console checks

Use a scratch folder and backed-up files for the first run. Check that the first
screen appears without pressing a button, that touch and held scrolling work,
and that a large directory can be entered and canceled. Try each sort order.
Create a folder with spaces, cancel a rename, then confirm a rename with a percent
sign. Verify the result after a restart. Check a copy against the original before
trying Move or Delete. Host tests cannot verify GamePad input or SD timing.

For 1.6, check that the guide appears once and opens again from Settings.
Try the Actions grid with and without an item on the clipboard. Analyze a
sample folder twice, then edit a file in it and open the analyzer again.
Check the size difference and use **X** to force a fresh count.

## Developers and credits

**Enhanced developers** are **huma_dawii** and **OpenAI Codex** (AI assistant).
Thank you to the original authors and contributors.

| Contributor | Contribution |
| --- | --- |
| Xpl0itU | Aroma compatibility, build fixes and upstream repository |
| rw-r-r-0644 | Wii U port |
| Joel16 | NX-Shell and 3DShell |
| Preetisketch and CyanogenMod / LineageOS contributors | Graphics and banner assets |
| StevenMattera | Touch controls |
| rock88 | Earlier MuPDF and e-book reader work |
| FlameKat53 | Application icon |
| GaryOderNichts | Bug fixes and RPX build support |

The editor embeds DejaVu Sans Mono. See the [font license](romfs/res/DejaVu-LICENSE.txt).

## License

Wii U Shell Enhanced is distributed under the [GNU General Public License, version 3](LICENSE)
(GPL-3.0). Third-party components retain their own license notices.
