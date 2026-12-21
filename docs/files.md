# Manage files

Select files on the desktop or in File Explorer. The ring shows actions for
the type and number of files you selected. Type an action name to search or
choose **Browse files** to pick files.

## Preview a file

Select **Quick Look** or press **Space** on a file ring. In the file shelf,
hover over a file and click the eye icon, or select the file and press **Space**. Move the pointer over the preview to show the controls.

| Content | What you can do |
| --- | --- |
| Image or PDF | Hold **Ctrl** and scroll to zoom. Drag to pan. Select **Fit** to reset. Pin a reference, copy text, or scan a QR code when available. |
| Multipage PDF | Use the page arrows or press **Left** or **Right**. |
| Supported audio or video | Select **Play** or **Pause**, or click the video. |
| Any preview | Add the file to the shelf or show it in File Explorer. Press **Space** to close. |

## Save a page or selection

Open the ring over a web page. If you see your home ring, type **Browser ring** and press **Enter**.

| Action | Result |
| --- | --- |
| **Save link** | Add the page title and full URL to the saved shelf. Saving the same URL again moves it to the top. |
| **Copy clean** | Copy the page URL without known tracking parameters. |
| **Download** | Choose a [video or audio format](convert.md#download-a-video) and a destination folder. |
| **Clip note** | Save up to 5,000 characters in Notes with the page title and URL. If no text is selected, type or paste a note and press **Ctrl+Enter**. |

If your browser doesn't share the address or selected text, paste it when prompted. You can also drag or paste a link directly into the shelf.

## Collect or move files between windows

Open **Shelf** on the ring. The shelf holds file references and up to 256 web links.
Double-click a document or select it and press **Enter** to open it in its default app.
Right-click a file to preview it, show it in File Explorer, copy it, or remove it from the shelf.
Kitski shows executable files and shortcuts in File Explorer.
Hover over a link to preview its domain, title, and path. Double-click to open it,
drag it into another app, or use its copy button for a clean link.

Type to filter by file name, page title, or URL. Press **Esc** to clear the filter.
Press **Ctrl+V** to add copied files, local file paths or a link to the current shelf. **Ctrl+C** copies the selected
rows or all visible rows. A mix of links and files copies as one URL or path per line.

Select **Temporary shelf** to switch to a separate list
that lasts until you close the window. Select the same button to switch back.

- Select **Add files** or drag files into the window.
- Select **Add from clipboard** to import a screenshot or text into the
  temporary shelf. Save or drag the import elsewhere before closing the shelf.
- Hold **Ctrl** to select multiple rows. Drag files into another app, copy
  them, rename them, or compare two images.
- Clear the shelf to forget the paths without deleting your original files.
  **Rename** changes the originals.

## Scan documents and extract text

Select an image or PDF in File Explorer and open **Extract** on the ring.

| Selection | Extract actions |
| --- | --- |
| One image | Copy text, Table, Scan page, Read QR |
| Multiple images | Batch OCR, Scan page |
| One PDF | Save text, Table, Searchable, Page grid |
| Multiple PDFs | Batch OCR, Searchable, Page grid |

For a mix of images and PDFs, select the files and search for **Batch OCR**.

You can also find these actions in Search:

| Action | What you get |
| --- | --- |
| Scan document | A grayscale PDF for each photo. Kitski finds the edges of the page, corrects perspective, and evens out shadows. Photograph the whole sheet against a darker surface. |
| Searchable PDF | A PDF copy with an invisible text layer on scanned pages. Open the copy and press **Ctrl+F** to find a word. Kitski skips pages that already contain text. |
| Batch OCR | One text file from the selected images and PDFs, in selection order. Kitski reads existing PDF text directly and recognizes scanned pages locally. |
| Extract table | Tab-separated cells you can [paste into a spreadsheet](screen.md#paste-a-table-into-a-spreadsheet). |

For a searchable copy of a photo, run **Scan document**, save the PDF,
then select it and run **Searchable PDF**.

## Rename files

1. Select one or more files, then search for **Rename files**.
2. Edit each proposed name directly. Press **Tab** to move to the next row.
   Kitski keeps extensions separate.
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
**Cancel** to stop. Kitski stages the batch before putting copies in their final
locations. Choose a destination outside the source tree. Use File Explorer for
folders that contain links or junctions.

## Work with text and JSON files

- **File word count** reports words, characters, and lines. **Copy text file**
  copies the contents. Both accept text files up to 4,000,000 bytes.
- **Format JSON** creates an indented copy. **Minify JSON** removes formatting
  whitespace. Both parse the JSON first and accept files up to 32 MiB.
- For clipboard text, use [Smart Paste](clipboard.md).

[Back to the Kitski manual](../README.md)
