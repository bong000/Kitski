# Edit and convert files

[Oryn manual](../README.md) · [Manage files](files.md) · [Install components](setup.md#add-or-remove-components)

## Convert a file

1. Select one or more files of the same type in File Explorer or on the desktop.
2. Open the ring and select **Convert**. Without a selection, search for
   **Convert files** and choose the files. You can also type a conversion,
   such as `png to jpg` or `extract audio`.
3. Choose an output format. Review the preview and use the arrows to move
   between results.
4. Press **Ctrl+S** to save all copies beside the original files. Oryn adds a
   label and, if necessary, a number to each name. Press **Ctrl+C** to copy a
   displayed image or extracted text, or **Esc** to discard unsaved results.

| Input | Output choices |
| --- | --- |
| Images | PNG, JPG, WebP, AVIF, TIFF, BMP, or PDF. Select several images to create a single PDF. |
| PDF | PNG or JPG for each page, or one TXT file containing embedded text. |
| Video | MP4, MOV, GIF, MP3, WAV, M4A, or **Frame** for a PNG of the first frame. |
| Audio | MP3, WAV, M4A, or FLAC. |
| Word, Excel, PowerPoint, or RTF document | PDF. Install the corresponding desktop Office app first. |

Media conversions, WebP, and AVIF use FFmpeg. Install it in **General** or make
`ffmpeg` and `ffprobe` available on `PATH`. HEIC support depends on installed
decoders. Oryn renders SVG files with resvg and reads PDFs on demand with PDFium.
Each input PDF must be smaller than 4 GiB.

Office export runs in a separate process. If it times out after 90 seconds,
check Office for a password request or another prompt. Oryn rejects linked
external resources in DOCX, XLSX, and PPTX files. Embed the resources before
retrying. Ordinary hyperlinks are allowed.

## Compress a file or screenshot

1. Search for **Compress**. Choose files or press **Ctrl+V** for the clipboard.
2. Select a maximum size per file: 2, 10, or 20 MB, or a custom value.
3. Compare the sizes. Drag across supported previews to compare the images.
4. Save the copies. For a clipboard screenshot, choose **Copy image**,
   **Paste image**, or **Save PNG**.

Oryn skips files already under the target. Compression produces JPEG for image
files, MP4 for videos, and MP3 for audio. A clipboard screenshot stays in
memory. Oryn reduces its dimensions only if the PNG exceeds the target.

If the target is too small for the duration or content, choose a larger value.
A destination app might encode a pasted image again. To keep the measured file
size, save the file and attach it instead.

## Edit an image

Select the image and use **Edit** or search for a command.

| Command | Result |
| --- | --- |
| **Resize images** | Set a new width in pixels and preserve the aspect ratio. |
| **Square crop** | Keep a centered square and remove the outer edges. |
| **Rotate**, **Mirror**, or **Grayscale** | Turn clockwise by 90 degrees, flip horizontally, or remove color. |
| **Compare images** | Select exactly two images. Drag the divider or use the left and right arrow keys. |
| **Make collage** | Arrange multiple images on one canvas. |
| **Copy image** | Copy the pixels, not a reference to the file. |
| **Pin image** | Keep a floating reference over your other windows. |
| **Extract image text** or **Read QR from image** | Copy recognized text or decoded QR contents. |

### Remove a background

Select **Cutout** for image files, or copy a screenshot and search for
**Remove clipboard background**. With no selection, search for **Remove
background** to choose a file.

Oryn runs the bundled U2-Net-P model locally. Check the edges of hair, glass,
and fine details against the checkerboard. Select the split circle to compare
the original. Copy the result or save a transparent PNG.

## Work with PDF pages

| Command | Result |
| --- | --- |
| **Merge PDFs** | Combine at least two selected PDFs into one copy. |
| **Split PDF** | Create a separate PDF for each page. |
| **Reorder PDF pages** | Enter page numbers or ranges in the order you want. For example, `3,1,5-4` creates a copy with pages 3, 1, 5, and 4. |
| **Rotate** | Rotate the pages and save a new PDF. |
| **PDF page grid** | Create numbered PNG contact sheets with up to 12 pages per sheet. |
| **Extract PDF text** | Save embedded text as TXT. For scanned pages, use [OCR in Quick Look](text.md). |

## Save and insert a signature

1. Search for **Saved signature** to manage your signature, or **Sign document**
   to use it on an image, PDF, or Office document.
2. Draw on the pad or select the folder icon to import an image. Use dark ink
   on a white or transparent background.
3. Select **Save** if you want to reuse the signature. Otherwise, continue
   without saving it.
4. Select the check mark. Choose a document if prompted, navigate to the page,
   and click or drag to place the signature. Scroll or press **+** or **-** to
   resize it.
5. Confirm the position, review the result, and save a copy. Images produce
   PNG files. PDFs and Office documents produce PDFs.

**Clear** resets the drawing without deleting the saved signature. **Undo**
restores the saved version after edits. The trash icon deletes the saved
version. **Copy** puts a transparent image on the Windows clipboard.

A handwritten signature is an image. It doesn't authenticate a document or
create a certificate-based digital signature.

## Create a flattened copy with Share Shield

For images, select **Edit > Shield**. For a PDF, select **Files > More > Shield**. You can also use Share Shield from the shelf.

Oryn rebuilds an image as a new PNG or a PDF as image-only pages. This can
increase file size. PDFs lose searchable text, links, forms, and digital
signatures.

**Important:** Share Shield doesn't redact visible content. Review every page
before sharing it.

## Edit audio and video

| Command | How it works |
| --- | --- |
| **Trim media** | Enter a start time and duration in seconds. For example, `15,5` keeps five seconds starting at 15 seconds. |
| **Change speed** | Enter a factor from `0.5` to `2`. Use `1.5` for 50% faster playback. |
| **Level audio** | Normalize audio toward a perceived loudness of −16 LUFS. |
| **Mute video** | Remove the audio track from a video copy. |
| **Reverse video** | Reverse the video and its audio. |
| **Rotate**, **Mirror**, or **Square crop** | Rotate clockwise, flip horizontally, or crop the center to a square. |
| **GIF** | Export a silent animation at 12 frames per second, up to 720 pixels wide. |
| **Extract audio** | Convert a video to an audio-only file. Choose MP3, WAV, or M4A. |
