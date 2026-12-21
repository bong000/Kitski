# Use the clipboard and Smart Paste

Use **Clipboard** to find an item you copied earlier. Use **Smart Paste** to
change the item currently on the Windows clipboard before you paste it.

## Find a previous copy

1. Open **Clipboard** on the ring. Start typing or press **Ctrl+F** to filter.
   Press **Ctrl+A** to select the search text.
2. Select a row to copy it, or press **Enter** to copy the first visible match.
3. Return to the destination app and paste.

History starts when you open Kitski and records text and images in the
background. To add the current clipboard item manually, select **+** or press
**Ctrl+V**. You can also drag an image file onto the panel.

| To do this | Use this control |
| --- | --- |
| Keep an item after restarting | Select the star on its row. Select the footer star to switch between favorites and recent items. Unstar an item to remove it from favorites. |
| Pause or resume history | Toggle **History** in the panel or **Settings > Features > Clipboard > Background clipboard history** in the tray. |
| Clear recent items | Select **Settings > Features > Clipboard > Clear clipboard history** in the tray. Kitski keeps your favorites and the current clipboard item. |

History and favorites each hold up to 40 entries or 8 MiB. Kitski skips
oversized items and removes the oldest history entries as the list fills.
Quitting Kitski clears recent history.

## Transform a copy

Copy an item, put the cursor in the destination app, then open **Tools > Smart Paste** on the ring. Select an action or use the arrow keys and **Enter**.
The choices depend on what you copied.

| Clipboard content | Available actions |
| --- | --- |
| Text | Remove formatting, change case, keep unique lines, count words and characters, translate, make a QR code, or save TXT or Markdown. |
| Web address | Paste a cleaned link, the base URL, the domain, or plain text. |
| JSON | Validate the data, indent it, remove unnecessary whitespace, or save it as JSON. |
| Color | Convert a recognized hex, RGB, or HSL color to another representation. |
| Screenshot or image | Compress, resize, save a PNG or JPEG, recognize text, translate, pin a reference, or decode a QR code. |
| Files | Add files to the shelf, create a ZIP archive, or rename them. Combine images into one PDF or merge multiple PDFs. |

Paste actions replace the Windows clipboard and try to paste into the previous
window. If Kitski can't restore focus, or the destination is a terminal, paste
manually. **Plain text** and **Word count** are also available from search.

For a copied link, choose [Download media](convert.md#download-a-video) to save a video or audio track.

## Clean a link

Use **Paste clean link** to remove tracking parameters when you paste.
For example, `https://example.com/search?q=books&utm_source=email`
becomes `https://example.com/search?q=books`.

- **Clean link** in search updates the clipboard without pasting. It removes
  known tracking fields and preserves recognized signed URLs.
- **Paste base URL** removes the entire query and fragment. This can break
  links that use a parameter to identify content, such as `watch?v=123`.
- **Paste domain** pastes only the host, such as `example.com`.

Turn on **Settings > Features > Clipboard > Auto-clean links** in the tray to remove trackers from
copied HTTP and HTTPS links. Kitski replaces each cleaned link on the clipboard
with plain text. This setting works independently of clipboard history.

## Save a copy as a file

Open the destination folder in File Explorer and choose **Smart Paste > Save
PNG** for a screenshot or select a text format for copied text. You can also
select a folder and choose **Paste as file** on its ring. Kitski creates a new
PNG or TXT file.

To paste a smaller screenshot without creating a file, select **Compress and
paste**. To choose the width yourself, select **Resize and paste** and enter a
width in pixels. Kitski preserves the aspect ratio.

[Back to the Kitski manual](../README.md)
