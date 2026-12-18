# Use the clipboard and Smart Paste

[Oryn manual](../README.md) · [Data storage](privacy.md) · [File shelf](files.md)

Use **Clipboard** to find an item you copied earlier. Use **Smart Paste** to
change the item currently on the Windows clipboard before you paste it.

## Find a previous copy

1. Open **Clipboard** on the ring. Start typing or press **Ctrl+F** to filter.
2. Select a row to copy it, or press **Enter** to copy the first visible match.
3. Return to the destination app and paste.

Oryn records text, screenshots, and copied images while it runs, even when the
panel is closed. It doesn't import the clipboard from before startup. To add
that item, select **+** or press **Ctrl+V** in the panel. You can also drop
an image file onto the panel.

| To do this | Use this control |
| --- | --- |
| Keep an item after restarting | Select the star on its row. Select the footer star to switch between favorites and recent items. Unstar an item to remove it from favorites. |
| Pause or resume history | Toggle **History** in the panel or **Clipboard > Background clipboard history** in the tray. |
| Clear recent items | Select **Clipboard > Clear clipboard history** in the tray. This doesn't clear favorites or the current Windows clipboard. |

History and favorites each hold up to 40 entries or 8 MiB. Oryn skips items
that don't fit and evicts the oldest history items as the list fills. Quit
Oryn to discard ordinary history. Pause history before copying secrets.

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
window. If Oryn can't restore focus, or the destination is a terminal, paste
manually. **Plain text** and **Word count** are also available from search.

## Clean a link

For example, if you copy `https://open.spotify.com/track/123?si=abc`, use
**Paste clean link** to paste `https://open.spotify.com/track/123`.

- **Clean link** in search updates the clipboard without pasting. It removes
  known tracking fields and preserves recognized signed URLs.
- **Paste base URL** removes the entire query and fragment. This can break
  links that use a parameter to identify content, such as `watch?v=123`.
- **Paste domain** pastes only the host, such as `open.spotify.com`.

To clean new standalone HTTP or HTTPS links automatically, turn on
**Clipboard > Auto-clean links** in the tray. It's off by default. It works
even if you pause history. Changed links replace the clipboard as plain text.
Turn it off when you need an exact URL or the original formatting.

## Save a copy as a file

For a screenshot, open the destination folder in File Explorer, then select
**Smart Paste > Save PNG**. For text, select a text format instead. You can also
select a folder, open its ring, and choose **Paste as file**. This creates a
PNG or TXT file without overwriting an existing file.

To paste a smaller screenshot without creating a file, select **Compress and
paste**. To choose the width yourself, select **Resize and paste** and enter a
width in pixels. Oryn preserves the aspect ratio.
