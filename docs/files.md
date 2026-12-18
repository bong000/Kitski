# Manage files

[Oryn manual](../README.md) · [Convert files](convert.md) · [Smart Paste](clipboard.md)

Select files on the desktop or in File Explorer before you open the ring.
Oryn adjusts the actions to the file type and number of items. If you don't
see an action on the ring, type its name. Use **Browse files** to open a
picker instead.

## Preview a file

Select **Quick Look** or press **Space** on a file ring. In the file shelf,
double-click an item. Move the pointer over the preview to show the controls.

| Content | What you can do |
| --- | --- |
| Image or PDF | Hold **Ctrl** and scroll to zoom. Drag to pan. Select **Fit** to reset. Pin a reference, copy text, or scan a QR code when available. |
| Multipage PDF | Use the page arrows or press **Left** or **Right**. |
| Supported audio or video | Select **Play** or **Pause**. |
| Any preview | Add the file to the shelf or show it in File Explorer. Press **Space** to close. |

## Collect or move files between windows

| Tool | When to use it | What Oryn keeps |
| --- | --- | --- |
| **File shelf** | Gather files from different folders for later. | Paths to the original files, not backups. The list survives a restart. |
| **Workspace** | Collect files, screenshots, and text for one task. | A temporary list. Copy clipboard imports out before you close the workspace. |
| **File Portal** | Drag files between opposite screen edges. | A temporary group of files you can drag out or copy. |

### Use the shelf or workspace

1. Select **Shelf** on the ring or **Tools > Workspace** in the tray.
2. Select **Add files** or drop files into the window. In Workspace, select
   **Add from clipboard** to import copied text or a screenshot.
3. Hold **Ctrl** and select rows to work with a subset. Drag a row into another app, copy the files,
   rename them, compare two images, or use Share Shield on supported files.
4. Remove a row or clear the shelf to forget the paths. This doesn't delete
   the originals. **Rename** changes the originals.

### Use File Portal

Select **Files > File Portal** in the tray. Drop files onto either edge panel.
Scroll or select **Previous file** or **Next file** to choose an item. Drag it
from the other panel into the destination, or select **Copy all**. Closing
either panel closes the group.

## Rename files

1. Select one or more files, then search for **Rename files**.
2. Edit each proposed name directly. Press **Tab** to move to the next row.
   Oryn keeps extensions separate.
3. For a batch, enter a pattern. For example, `Coast-{n}` produces
   `Coast-01.png`, `Coast-02.png`, and so on for PNG files. Use `{name}` for the
   original name and `{date}` for a date. You can also find and replace text
   or change case.
4. Override individual rows if needed. Use the row's reset arrow to reapply
   the pattern. Review the preview and press **Enter** to rename the originals.

Use **Undo** before closing the panel if you need to revert a batch.
For a single folder, enter its new name in the rename prompt.

## Copy, archive, or inspect a selection

| Command | Result |
| --- | --- |
| **Copy to folder** | Choose a destination and create copies there. |
| **Duplicate file** | Create a copy beside the original with an available name. |
| **Copy files** | Put file references on the Windows clipboard so you can paste them elsewhere. |
| **Copy path** or **Copy name** | Copy full paths or names as text, one per line. |
| **Create ZIP** | Bundle the selection into an archive. Each item needs a distinct name. |
| **File information** | Show the path, file type, and file size when applicable. |
| **SHA256 checksum** | Calculate a file's SHA-256 digest and copy it for comparison. |
| **Show in Explorer** | Reveal the file in File Explorer. |
| **Open terminal** | Open Command Prompt in the selected folder or the file's parent folder. |
| **Paste as file** | Save clipboard text or an image in the selected folder. |

For long copies, the progress window shows the amount copied. Select
**Cancel** to stop. Oryn stages the batch before putting copies in their final
locations. Choose a destination outside the source tree. Use File Explorer for
folders that contain links or junctions.

## Work with text and JSON files

- **File word count** reports words, characters, and lines. **Copy text file**
  copies the contents. Both accept text files up to 4,000,000 bytes.
- **Format JSON** creates an indented copy. **Minify JSON** removes formatting
  whitespace. Both parse the JSON first and accept files up to 32 MiB.
- For copied text instead of a file, use [Smart Paste](clipboard.md).
