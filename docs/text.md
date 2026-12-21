# Read and translate text

## Copy text from an image

Choose the command for your source. Optical character recognition (OCR)
turns visible characters into text you can edit.

| Source | Action |
| --- | --- |
| Text on the screen | Search for **Copy text from screen** and drag across the text. In Capture, select a region and press **O**. |
| Image file | Select the file and choose **Extract > Copy text** on the ring. |
| Copied screenshot | Open **Smart Paste > Paste recognized text** in the destination app. |
| PDF page | In **Quick Look**, select **Copy text**. Kitski uses embedded text when available and otherwise tries OCR. |
| PDF with selectable text | Use **Extract PDF text** for a text file. |

Kitski runs PP-OCRv5 locally and selects an installed script for each detected
line. If the worker fails or finds no text, Kitski tries Windows OCR with the
languages installed for your profile. Check names and numbers, especially in
rotated text, decorative fonts, or lines with more than one script.

## Translate a selection

1. [Install a translation direction](setup.md#add-or-remove-components).
   For screenshots, also install recognition for the source script.
2. Open **Translate** with text selected, or type or paste into the upper pane.
   To read text from an image, paste a screenshot or select **Capture text**
   and drag across the screen.
3. Kitski suggests a direction for Arabic and familiar English, Spanish,
   French, and German phrases. Select either language to override the
   suggestion for this window. Select the arrows to reverse
   the direction. Install the reverse direction if it's missing.
4. Pause typing to translate. Press **Ctrl+C** to copy the result when no
   source text is selected.
   Select the pin to overlay the translation on the screen. Right-click the
   overlay to dismiss it.

Drag the divider to resize the panes. Double-click the divider to reset it.
Drag a window edge or corner to resize the whole translator.

You can also press **T** in Capture or use **Smart Paste > Translate** with
copied text or a screenshot. Smart Paste can paste the result back into the
previous window.

### Choose a language

Offline translation supports English paired with Arabic, French, German, or
Spanish in either direction. Arabic script selects Arabic to English
automatically. For other scripts, Kitski uses your last language pair.

For a prompt when you select Arabic text, turn on **Settings > General > Translate on Arabic selection** in the tray. After a mouse selection in a supported app,
select the temporary globe to translate. This option is off by default.

The local translation worker uses MarianMT and ONNX Runtime. Keep each line
within 256 model tokens. A token can be a word, part of a word, or punctuation.
The worker exits after each request.

### Use Google Translate instead

Select **Google Translate** at the bottom of the window or in the target language menu.
Search by language name or code and select a result. Enter or paste text, then
select **Open in Google Translate** to send it to Google in your browser.
Select **Use offline** to return to local translation.

## Scan or create a QR code

- **From the screen:** Search for **Scan QR code**, then select the code.
  In Capture, select the code and press **Q**.
- **From a file:** Select the image and choose **Extract > Read QR**.
- **From the clipboard:** Copy the image and select **Smart Paste > Copy QR contents**.
- **From text:** Copy text or a URL and search for **Create QR code**.
  You can also select **Make QR** in Smart Paste.

Kitski copies the decoded text to the clipboard.

[Back to the Kitski manual](../README.md)
