# Run a workflow

Open the ring with **Ctrl+Alt+Space** and type `workflows`. You can also add **Workflows**, **Quick actions**, **Text tools**, and **Quick GIF** to your home ring in Settings.

## Create an image workflow

1. Select **New image workflow**.
2. Enter the width and height in pixels. **Fit within** keeps each image's proportions and leaves smaller images at their original size. Enter 0 for an automatic dimension. To resize every image to the exact dimensions, select the lock to unlock it.
3. Choose whether to mirror the image or convert it to grayscale.
4. Select **WebP**, **JPG**, or **PNG** at the top. For JPG, open the **Quality** menu to switch to **Size limit** in MB. WebP requires FFmpeg.
5. Select the disk icon (**Ctrl+S**) and name the workflow. To run it without saving, select the play icon (**Enter**).

Select images in Explorer, open the ring, and type the saved name. Review the results before saving copies. Kitski rebuilds the pixels without the original metadata. JPG flattens transparency onto white.

For a preset, search for `prepare for web`. It exports WebP at 85% quality with a maximum edge of 1920 pixels.

## Save a snippet or quicklink

In **Workflows**, select **New text snippet**. Enter text, press **Ctrl+Enter**, and name it. Run the snippet from Search to copy it, then paste it with **Ctrl+V**.

Select **New quicklink** to save an HTTPS address. For example, use `https://github.com/search?q={query}`. When you run it, Kitski asks for search terms and opens the resulting address in your browser.

Use **Workflows > Saved actions** to run, edit, or remove a saved item. You can save up to 12 actions across all three types.

## Type a file action

| Example | Result |
| --- | --- |
| `resize this to 50%` | Export a PNG at half the width and height. |
| `resize these to 800px` | Set the width to 800 pixels and preserve the aspect ratio. |
| `make these smaller than 5mb each` | Set a compression target for each selected image, video, or audio file. Select one media type at a time. |
| `compress my last recording to 10mb` | Use the most recent available Kitski recording in file history, or prompt for a file. |
| `zip these` | Preview an archive of the selected files. |

## Work with a collection

In Shelf, **Ctrl+click** to select several items. Use the folder icon to save the selection as a named collection. Without a selection, Kitski saves the whole visible list. Collections store references to files and links. Use the same menu to restore, rename, or delete a collection.

Select files and press **Ctrl+K** or click the lightning bolt for actions such as creating a ZIP, combining images into a PDF, or running a workflow. Drag selected files together to copy them into another app.

## Find more tools

- **Text tools** copies the result of changing case, sorting, trimming, extracting links, or removing duplicate lines. You can also open it from Smart Paste.
- **Quick GIF** opens region recording. Stop recording to choose the GIF width and frame rate. Save the GIF in **Videos > Oryn**.
- **Find duplicates** groups nonempty files by size and compares SHA-256 hashes within each group. Choose files or a folder with up to 100,000 files. Click a result to locate it in Explorer.
- **Compare text files** shows changed lines side by side, with line numbers. It handles simple line insertions and deletions. Choose two text files up to 2 MB and 50,000 lines each.
- **Colour palette** extracts up to six colours from one image. Click a swatch to copy the hex value.
