# Edit and convert files

## Convert a file

1. Select one or more files in File Explorer or on the desktop.
2. Open the ring and select **Convert**. Without a selection, search for
   **Convert files** and choose the files. You can also type a conversion,
   such as `png to jpg` or `extract audio`.
3. Choose a format. Kitski shows formats shared by the selection and skips
   this step when only one applies. Scroll over a row or use its arrows to
   see more formats. Use the arrow keys and **Enter** to choose a format.
4. Review the preview. Use the arrows to move between results.
5. Press **Ctrl+S** to save all copies beside the original files. Kitski adds a
   label and, if necessary, a number to each name. Press **Ctrl+C** to copy a
   displayed image or extracted text, or **Esc** to discard unsaved results.

| Input | Output choices |
| --- | --- |
| Images | PNG, JPG, WebP, AVIF, TIFF, BMP, or PDF. Select several images to create a single PDF. |
| PDF | PNG or JPG for each page, TXT for embedded text, or DOCX with Microsoft Word. |
| Video | MP4, MOV, GIF, MP3, WAV, or M4A. |
| Audio | MP3, WAV, M4A, or FLAC. |
| DOC, DOCX, ODT, RTF | PDF, DOCX, ODT, RTF, TXT, or text-only HTML. |
| XLS, XLSX, ODS | PDF, XLSX, ODS, CSV, TSV, or JSON. |
| PPT, PPTX, ODP | PDF, PPTX, ODP, PNG, or JPG. PowerPoint also exports MP4 and GIF. |
| CSV, TSV, JSON | XLSX, CSV, TSV, or JSON. |
| Markdown | Basic HTML. Add a document converter for PDF and DOCX. |

## Choose a document converter

Right-click the tray icon and select **Settings > General > Document converter**.
**Automatic** uses Word, Excel, or PowerPoint when the corresponding app
is installed. Otherwise, Kitski uses LibreOffice. Select a specific app to
override this choice. **Download LibreOffice** opens the official download page.

For spreadsheet exports to CSV, TSV, or JSON, enter a worksheet number
starting at 1 or enter **all** to create a file per sheet. Kitski includes the
worksheet name in each filename. Use the same
numbering for slides when you choose PNG or JPG.

For JSON output, use a unique header for each column and the same number
of fields in each row. To import JSON, use an array of flat objects.
Kitski reads tables up to 16 MB and 500,000 cells. XLSX exports from text
store cells as text to preserve values such as leading zeros.

## Conversion requirements

Media conversions, WebP, and AVIF use FFmpeg. Select **Install** when prompted or make
`ffmpeg` and `ffprobe` available on `PATH`. HEIC support depends on installed
decoders. Kitski renders SVG files with resvg and reads PDFs on demand with PDFium.
Each input PDF must be smaller than 4 GiB.

If an export times out, check Office for a password request or another prompt. Embed linked images and other external resources in DOCX, XLSX, and PPTX files before exporting. You can keep ordinary hyperlinks.

## Compress a file or screenshot

1. Search for **Compress**. Choose files or press **Ctrl+V** for the clipboard.
2. Select a maximum size per file: 2, 10, or 20 MB, or a custom value.
3. Compare the sizes. Drag across supported previews to compare the images.
4. Save the copies. For a clipboard screenshot, choose **Copy image**,
   **Paste image**, or **Save PNG**.

Kitski skips files already under the target. Compression produces JPEG for image
files, MP4 for videos, and MP3 for audio. Kitski scales clipboard screenshots down when the PNG exceeds the target.

If compression fails, try a larger target. To preserve the compressed file
size, save the file and send it as an attachment.

## Edit an image

Select one image and choose **Edit image**, or search for it in Kitski.
Click the dimensions to enter a new width, then press Enter. Use **R** to
rotate, **M** to mirror, and **G** to toggle grayscale.

| Tool | How to use it |
| --- | --- |
| Crop | Press **C** and drag over the part to keep. |
| Adjust | Drag the brightness, contrast, and saturation sliders to preview changes. |
| Blur or pixelate | Select the droplet, choose blur or pixelation, and drag across the area. Repeat to cover another area. |
| Remove background | Select the subject icon to run Cutout locally. Select it again to restore the background. For brush edits, use [Cutout](#remove-a-background). |
| Compare | Select the split rectangle and drag across the preview. The left side shows the original colours and detail with your current framing. |

Press **Enter** to apply a selection or adjustment, or **Esc** to cancel.
Use **Ctrl+Z** and **Ctrl+Y** to undo and redo. Pin the result, copy it
with **Ctrl+C**, or save a PNG with **Ctrl+S**.

For batch edits, select multiple images and choose **Edit**. You can also
search for individual commands.

| Command | Result |
| --- | --- |
| **Resize images** | Set a new width in pixels and preserve the aspect ratio. |
| **Crop** | [Adjust the crop](#crop-an-image-or-trim-a-video) or choose a fixed ratio such as 1:1. |
| **Rotate**, **Mirror**, or **Grayscale** | Turn clockwise by 90 degrees, flip horizontally, or remove color. |
| **Compare images** | Select exactly two images. Drag the divider or use the left and right arrow keys. |
| **Make collage** | Arrange multiple images on one canvas. |
| **Copy image** | Copy the image to the clipboard. |
| **Pin image** | Keep a floating reference over your other windows. |
| **Extract image text** or **Read QR from image** | Copy recognized text or decoded QR contents. |

### Remove a background

Select **Cutout** for image files, or copy a screenshot and search for
**Remove clipboard background**. With no selection, search for **Remove
background** to choose a file.

**Cutout (preview)** runs locally. Select the split circle to compare the
result with the original. Check hair, fur, and transparent edges against
the checkerboard before you copy the result or save a transparent PNG.

For a plain background, select the wand and click the background in the original.
The wand removes matching colours across the image, including enclosed areas.
If Kitski suggests a background colour, click its swatch to try it. Select
**Restore automatic cutout** to undo the colour key.

Select **Brush** or press **B** to paint directly on the preview. Use **Erase**
to remove stray details or **Restore** to paint them back. Scroll to resize
the brush. Hold Shift to ignore colour boundaries. Press Ctrl+Z to undo a
stroke, Enter to apply your edits, or Esc to cancel.

Choose **Select subjects and refine edges**. Click a subject to keep it,
Shift-click another to add it, or right-click a competing subject to exclude it.
Use **Feather edges** to soften
the outline. **Trim transparent margins** crops the exported PNG.
Choose **Background** for white, black, a blurred original or another image.
Select the check mark to return to the preview, then copy or save.

## Work with PDF pages

Select one or more PDFs and choose **Edit PDF**, or search for it by name.
Drag thumbnails to reorder them. Hold **Ctrl** to select individual pages or
**Shift** to select a range. Drop another PDF onto the window or use **+**.
Double-click a page to read it. Use the signature icon to sign that page.
Press **Esc** to return to the grid.

Press **R** to rotate the selection, **Ctrl+D** to duplicate it, or **Delete**
to remove it. To extract a selection, choose **Keep selected pages only**.
Use **Ctrl+Z** and **Ctrl+Y** to undo and redo changes. **Save copy** writes
one PDF beside the first document and leaves the originals unchanged.

Use the **PDF** menu beside **Save copy** to choose the output. Click the
selection count to export only those pages. In **Split PDF**, click the plus
between pages to start a new file there. With no split points, each page
becomes a separate PDF. **Compress PDF** previews the size change and
recompresses single-image scans. **Searchable PDF** adds an OCR text layer.

| Command | Result |
| --- | --- |
| **Merge PDFs** | Combine at least two selected PDFs into one copy. |
| **Split PDF** | Create a separate PDF for each page. |
| **Edit PDF** | Arrange, combine, rotate, duplicate or extract pages in a thumbnail grid. |
| **Rotate** | Rotate the pages and save a new PDF. |
| **PDF page grid** | Create numbered PNG contact sheets with up to 12 pages per sheet. |
| **Extract PDF text** | Save embedded text as TXT. For scanned pages, use [OCR in Quick Look](text.md). |

## Save and insert a signature

1. Search for **Saved signature** to manage your signature, or **Sign document**
   to use it on an image, PDF, or Office document.
2. Draw on the pad or select the folder icon to import an image. Use dark ink
   on a white or transparent background.
3. Select **Save** to reuse the signature later.
4. Select the check mark. Choose a document if prompted, navigate to the page,
   and click or drag to place the signature. Scroll or press **+** or **-** to
   resize it.
5. Confirm the position, review the result, and save a copy. Images produce
   PNG files. PDFs and Office documents produce PDFs.

Use **Pen width** and **Smoothing** above the pad to adjust new strokes.
Resize the window to enlarge the drawing pad. Press **Ctrl+Z** to undo a stroke
or **Ctrl+Y** or **Ctrl+Shift+Z** to redo it. You can also undo **Clear**.
**Restore saved signature** reloads the saved version. The trash icon deletes it.
**Copy** puts a transparent image on the Windows clipboard.

Kitski embeds your handwritten signature as an image.

## Crop an image or trim a video

1. Select an image or video in File Explorer. Open the ring and select
   **Crop** for an image or **Edit video** for a clip. For a copied screenshot, search for
   **Crop clipboard image**. You can also open **Tools > Crop** without
   selecting a file.
2. Drag an edge or corner to resize the crop. Drag inside to reposition it.
   Select **Free** to choose a fixed aspect ratio, or select the dimensions
   to enter a width and height in pixels. Video dimensions must be even.
3. Select the curved arrow next to the dimensions to rotate or flip the
   image. Choose **Set angle** to enter a whole number from 0 to 360.
4. For a video, drag the two timeline handles to select the part to keep.
   Select a time to enter seconds, or scrub between the handles to check
   the framing. Leave the full frame selected to trim without cropping.
5. For video, select **1×** to change speed, the speaker to mute audio,
   or the double arrow to reverse the clip. The timeline uses source times.
   The duration beside Reset shows the length of the edited clip.
6. Press **Enter** to review the result. Save a copy or copy the image to
   the clipboard. The original stays unchanged.

Kitski exports PNG images and MP4 videos. Video editing requires the optional
FFmpeg tools. Edit one video at a time. For a batch of images, the first
image sets the crop as a proportion of each image's width and height.

## Edit audio and video

Select one video and choose **Edit video** to combine changes in one export.
For a single operation, search for a command by name.

| Command | How it works |
| --- | --- |
| **Trim media** | For video, use the [timeline](#crop-an-image-or-trim-a-video). For audio, enter a start time and duration in seconds. For example, `15,5` keeps five seconds starting at 15 seconds. |
| **Change speed** | Enter a factor from `0.5` to `2`. Use `1.5` for 50% faster playback. |
| **Level audio** | Normalize audio toward a perceived loudness of −16 LUFS. |
| **Mute video** | Remove the audio track from a video copy. |
| **Reverse video** | Reverse the video and its audio. |
| **Rotate** or **Mirror** | Rotate clockwise or flip horizontally. |
| **GIF** | Choose the width and frame rate, then [preview the GIF size](#export-a-gif). |
| **Extract audio** | Convert a video to an audio-only file. Choose MP3, WAV, or M4A. |

## Export a GIF

1. Select a video and choose **Convert > GIF**, or select **GIF** after recording.
2. Drag the width and frame rate sliders. Scroll over a slider for small changes.
   The default is 720 px at 12 fps. Kitski keeps the aspect ratio and limits the
   width to the original video size.
3. Select the eye icon or press **Enter** to see the encoded size and first frame.
4. Adjust the settings and preview again, or press **Ctrl+S** to save.

## Download a video

1. If you skipped **Video downloads (yt-dlp)** during setup, select **Install** when prompted and retry your download.
   Add **FFmpeg and ffprobe** to choose a specific format or combine separate video and audio tracks.
2. On a public media page, open the browser ring and select **Download**.
   For a copied link, select **Download media** in **Smart Paste** or search for **Download video**.
3. Check the site name. Select the pencil to edit the link.
4. Choose **Auto** for the available video format or **MP4** for MP4 video.
   For music, choose **MP3**, **M4A**, **Opus**, or **WAV** to save audio only.
5. For video, select **Best**, **1080p**, or **720p**. Available qualities depend on the source.
6. Select the folder icon or press **Enter** and confirm the destination. Kitski opens the saved file's location in File Explorer.

Kitski can also use an existing `yt-dlp.exe` on your PATH.

[Back to the Kitski manual](../README.md)
