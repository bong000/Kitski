# Read and translate text

[Oryn manual](../README.md) · [Install languages](setup.md#add-or-remove-components) · [Smart Paste](clipboard.md)

## Copy text from an image

Choose the command for your source. Optical character recognition (OCR)
turns visible characters into text you can edit.

| Source | Action |
| --- | --- |
| Text on the screen | Search for **Copy text from screen** and drag across the text. In Capture, select a region and press **O**. |
| Image file | Select the file, open the ring, and search for **Extract image text**. |
| Copied screenshot | Open **Smart Paste > Paste recognized text** in the destination app. |
| PDF page | In **Quick Look**, select **Copy text**. Oryn uses embedded text when available and otherwise tries OCR. |
| PDF with selectable text | Use **Extract PDF text** for a text file. This export doesn't run OCR. |

Oryn runs PP-OCRv5 locally and selects an installed script for each detected
line. If the worker fails or finds no text, Oryn tries Windows OCR with the
languages installed for your profile. Check names and numbers, especially in
rotated text, decorative fonts, or lines with more than one script.

## Translate a selection

1. [Install a translation direction](setup.md#add-or-remove-components).
   For screenshots, also install recognition for the source script.
2. Highlight text in another app and open **Translate**. Oryn requests the
   selection through Windows accessibility without copying it. If the app
   doesn't expose the selection, drag across the text instead.
3. Select either language to change the pair. Select the arrows to reverse
   the direction. Install the reverse direction if it's missing.
4. Compare the translation with the original. Press **Ctrl+C** to copy it.
   Select the pin to overlay the translation on the screen. Right-click the
   overlay to dismiss it.

You can also press **T** in Capture or use **Smart Paste > Translate** with
copied text or a screenshot. Smart Paste can paste the result back into the
previous window.

### Choose a language

Offline translation supports English paired with Arabic, French, German, or
Spanish in either direction. Arabic script selects Arabic to English
automatically. Otherwise, check the last selected pair. Oryn doesn't identify
every source language automatically.

For a prompt when you select Arabic text, turn on **Settings > Translate on Arabic selection** in the tray. After a mouse selection in a supported app,
select the temporary globe to translate. This option is off by default.

The local translation worker uses MarianMT and ONNX Runtime. Keep each line
within 256 model tokens. A token can be a word, part of a word, or punctuation.
The worker exits after each request.

### Use Google Translate instead

In the translation window, select the globe and choose a target language.
Oryn opens Google Translate in your browser and sends the **text**, not the
screenshot. The text can appear in browser history. Oryn never switches to
online translation automatically.

## Scan or create a QR code

- **From the screen:** Search for **Scan QR code**, then select the code.
  In Capture, select the code and press **Q**.
- **From a file:** Select the image and search for **Read QR from image**.
- **From the clipboard:** Copy the image and select **Smart Paste > Copy QR contents**.
- **From text:** Copy text or a URL and search for **Create QR code**.
  You can also select **Make QR** in Smart Paste.

Scanning copies the decoded text. It doesn't open a link automatically.
