# Wii U Shell Enhanced version history

## 1.6.0

The [stable release](https://github.com/homebrewGT/WiiU-Shell/releases/tag/v1.6.0) brings dual-panel browsing, a text editor, a storage analyzer, folder bookmarks and safer batch transfers to the GamePad. The application code matches 1.6.0-test2.

## New in 1.6.0-test2

- Split and Single now share the same toolbar background as Search in both themes. The touch targets and **L** shortcut are unchanged.

## New in 1.6.0-test

- The [storage analyzer](README.md#storage-analyzer) saves the last complete analysis. It checks the index before reusing results. Press **X** for a full rescan and a comparison with the previous file count and size.
- **Actions** now shows the item name or marked count, a two-column grid with icons and descriptions, a distinct Delete action and a fixed footer. Copy, Move and the separate delete confirmation keep their previous behavior.
- The first launch shows a two-page GamePad guide. Use **A** for Next or Done, **L** for Previous and **B** to close early. Reopen it under **Minus → Settings → GamePad controls**. The app stores the dismissal in the existing configuration file.
- Original GamePad-style button graphics identify shortcuts throughout the browser, Actions, dialogs, transfer progress, search, bookmarks, analyzer, settings, image viewer, audio player, text reader and editor. The [vector artwork](assets/controls.svg) and [runtime sprite sheet](romfs/res/drawable/controls.png) are included in the source.

## New in 1.5.0-test

- Press **L** to [browse two folders side by side](README.md#dual-panel-navigation). Copy and Move switch focus to the other panel. Check the destination and press **R** to paste.
- Open text in the reader and press **A** to [edit it](README.md#editing-text). Create a file with **X → +** in the browser. The editor has numbered lines, a fixed-width font, undo and redo, and verified saves with backups.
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
- Resolve [copy and move conflicts](README.md#copy-and-move) one item at a time. The prompt shows the source and destination paths.
- The delete prompt shows how many items will be deleted, defaults to **No** and has separate touch targets for **Yes** and **No**.

## New in 1.2.0-test5

- Highlight a folder and use **Actions → Bookmark folder** to save it without entering it. The sidebar still lists your bookmarks.
- Choose from seven reader sizes, from 16 to 48 pt. Your previous text size carries over. The reader loads the extra sizes on demand.

## New in 1.2.0-test4

- Save up to 32 [folder bookmarks](README.md#folder-bookmarks) and jump between them with a copy or move queued.
- Choose small, medium or large text while [reading a file](README.md#reading-text). The app remembers your choice.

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
