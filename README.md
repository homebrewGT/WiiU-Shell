# Wii U Shell Enhanced

**[Version 1.6.0](https://github.com/homebrewGT/WiiU-Shell/releases/tag/v1.6.0)** · [Download for Aroma](https://github.com/homebrewGT/WiiU-Shell/releases/download/v1.6.0/WiiU-Shell-Enhanced-1.6.0-Aroma.zip) · [Download for Homebrew Launcher](https://github.com/homebrewGT/WiiU-Shell/releases/download/v1.6.0/WiiU-Shell-Enhanced-1.6.0-RPX.zip) · [GNU GPL v3](LICENSE)

Manage your SD card directly from the Wii U GamePad. Browse two folders side by side, copy a directory tree, edit a configuration file or find out which files are taking up space.

This unofficial edition builds on **Joel16**’s [NX-Shell](https://github.com/joel16/NX-Shell),
the Wii U port by **rw-r-r-0644**, and **Xpl0itU**’s
[WiiU-Shell](https://github.com/Xpl0itU/WiiU-Shell/tree/ead53a866c2064575a769b688affc0bb34f2209a).
See [developers and credits](#developers-and-credits) for the other contributors.

## Highlights in 1.6.0

This release brings together the changes since [v1.1.0](https://github.com/homebrewGT/WiiU-Shell/releases/tag/v1.1.0). See the [version history](CHANGELOG.md) for individual builds.

| [Dual-panel navigation](#dual-panel-navigation) | [Text editor](#editing-text) |
| --- | --- |
| [![Two folders open side by side](docs/1.6/Panels.png)](docs/1.6/Panels.png) | [![Source file with numbered lines and a cursor](docs/1.6/Editor.png)](docs/1.6/Editor.png) |
| Press **L** to split the browser. Copy or Move switches to the other panel. Check the highlighted path and press **R** to paste. | Open a file in the reader and press **A** to edit. Save with **+**. The editor verifies the new file and keeps a backup of the original. |
| **[Storage analyzer](#storage-analyzer)** | **[Actions and touch controls](#search-properties-and-actions)** |
| [![Folder sizes and percentage bars](docs/1.6/Analyzer.png)](docs/1.6/Analyzer.png) | [![Actions menu with labeled shortcuts](docs/1.6/Actions.png)](docs/1.6/Actions.png) |
| Rank folders, see the 50 largest files and reuse the last analysis. Press **X** to rescan and compare totals. | Tap once to highlight, double-tap to open, or hold for Actions. Your place in the list stays visible. |

*Interface previews rendered with sample files. Fonts may differ on the console.*

- **[Safer transfers](#copy-and-move).** Mark up to 256 items. Check free space, follow progress and resolve conflicts with Skip, Keep both or Replace file. Use Apply to all for repeated conflicts.
- **[Faster navigation](#folder-bookmarks).** Save up to 32 folders, return to the same scroll position and jump to bookmarks while a transfer is queued.
- **[Expanded reader](#reading-text).** Search within source files, XML, JSON, logs and other text formats. Choose from seven sizes between 16 and 48 pt.
- **[GamePad guide](docs/1.6/Guide.png).** The guide appears on first launch. Open it again under **Minus → Settings → GamePad controls**. Matching button icons appear throughout the app.

## Install or update

Choose the **Aroma ZIP** for Aroma or the **RPX ZIP** for an RPX-compatible Homebrew Launcher from the [release assets](https://github.com/homebrewGT/WiiU-Shell/releases/tag/v1.6.0).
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

## GamePad controls

Tap the same row twice within 400 ms to open it. Hold a name or icon for
600 ms to bring up Actions, then lift your finger and choose an action.
Dragging before the hold completes scrolls the list. Checkboxes and toolbar
buttons respond to a single tap.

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
Use Properties for an individual folder total or Storage analyzer to compare folders. A normal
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
