# Edit and convert files

## Convert a file

1. Select one or more files in File Explorer or on the desktop.
2. Open the ring and select **Convert**. Without a selection, search for
   **Convert files** and choose the files. You can also type a conversion,
   such as `png to jpg` or `extract audio`.
3. Choose a format. Oryn shows formats shared by the selection and skips
   this step when only one applies. Scroll over a row or use its arrows to
   see more formats. Use the arrow keys and **Enter** to choose a format.
4. Review the preview. Use the arrows to move between results.
5. Press **Ctrl+S** to save all copies beside the original files. Oryn adds a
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
is installed. Otherwise, Oryn uses LibreOffice. Select a specific app to
override this choice. **Download LibreOffice** opens the official download page.

For spreadsheet exports to CSV, TSV, or JSON, enter a worksheet number
starting at 1 or enter **all** to create a file per sheet. Oryn includes the
worksheet name in each filename. Use the same
numbering for slides when you choose PNG or JPG.

For JSON output, use a unique header for each column and the same number
of fields in each row. To import JSON, use an array of flat objects.
Oryn reads tables up to 16 MB and 500,000 cells. XLSX exports from text
store cells as text to preserve values such as leading zeros.

## Conversion requirements

Media conversions, WebP, and AVIF use FFmpeg. Select **Install** when prompted or make
`ffmpeg` and `ffprobe` available on `PATH`. HEIC support depends on installed
decoders. Oryn renders SVG files with resvg and reads PDFs on demand with PDFium.
Each input PDF must be smaller than 4 GiB.

If an export times out, check Office for a password request or another prompt. Embed linked images and other external resources in DOCX, XLSX, and PPTX files before exporting. You can keep ordinary hyperlinks.

## Compress a file or screenshot

1. Search for **Compress**. Choose files or press **Ctrl+V** for the clipboard.
2. Select a maximum size per file: 2, 10, or 20 MB, or a custom value.
3. Compare the sizes. Drag across supported previews to compare the images.
4. Save the copies. For a clipboard screenshot, choose **Copy image**,
   **Paste image**, or **Save PNG**.

Oryn skips files already under the target. Compression produces JPEG for image
files, MP4 for videos, and MP3 for audio. Oryn scales clipboard screenshots down when the PNG exceeds the target.

If compression fails, try a larger target. To preserve the compressed file
size, save the file and send it as an attachment.

## Edit an image

Select the image and use **Edit** or search for a command.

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
3. Select **Save** to reuse the signature later.
4. Select the check mark. Choose a document if prompted, navigate to the page,
   and click or drag to place the signature. Scroll or press **+** or **-** to
   resize it.
5. Confirm the position, review the result, and save a copy. Images produce
   PNG files. PDFs and Office documents produce PDFs.

**Clear** resets the drawing without deleting the saved signature. **Undo**
restores the saved version after edits. The trash icon deletes the saved
version. **Copy** puts a transparent image on the Windows clipboard.

Oryn embeds your handwritten signature as an image.

## Crop an image or trim a video

1. Select an image or video in File Explorer. Open the ring and select
   **Crop** or **Crop + trim**. For a copied screenshot, search for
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
5. Press **Enter** to review the result. Save a copy or copy the image to
   the clipboard. The original stays unchanged.

Oryn exports PNG images and MP4 videos. Video editing requires the optional
FFmpeg tools. Edit one video at a time. For a batch of images, the first
image sets the crop as a proportion of each image's width and height.

## Edit audio and video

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
   The default is 720 px at 12 fps. Oryn keeps the aspect ratio and limits the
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
6. Select the folder icon or press **Enter** and confirm the destination. Oryn opens the saved file's location in File Explorer.

Oryn can also use an existing `yt-dlp.exe` on your PATH.

[Back to the Oryn manual](../README.md)
