# Oryn for Windows x64

Run Oryn-Setup.exe to install for the current account in %LOCALAPPDATA%\Programs\Oryn. The Start menu shortcut and Installed apps entry are created per user. Exit an already-running portable copy before opening the installed copy. Launch at sign-in is optional. Uninstall from Windows Settings after quitting the installed tray. Uninstall leaves your settings, favourites and shelf intact.

English OCR is included. Under Recognition select Arabic, Latin scripts, Cyrillic, Greek, Devanagari or Korean. Each offline translation direction is separate. General offers FFmpeg, optional offline transcription and sign-in startup. The optional packs download over HTTPS with Windows curl and are verified with SHA-256 before applying. Windows tar extracts the embedded core and optional FFmpeg package. The total shown is download size, not extracted disk size. Right-click the tray > Settings > Languages and components to change selections later. Switching a pack off removes it on Apply.

For portable use, run Oryn.exe from the extracted folder. Keep Oryn.Translate.exe, Oryn.Packs.exe, Oryn.OCR.exe, the ocr folder, Oryn.UI.exe, pdfium.dll, resvg.exe and licenses together with it. The tray and radial menu are native C++/Direct2D with a circular Composition backdrop on supported systems and a tinted fallback. The separate native tools process starts on demand. No Electron, Python or .NET runtime required.

### Home ring

Right-click the Oryn tray icon and choose **Settings > Customize home ring**, type "customize" in Oryn, or open **Appearance > Home ring**. Select a slot on the preview, then click a tool in Everyday or More tools. Drag between ring slots to swap them. Choosing an already pinned tool swaps its position instead of creating duplicates. Reset restores all eight defaults. Changes save immediately and apply to the home and browser rings, not file selections. Center search stays available even if you remove Tools.

Keyboard: 1 to 8 select clockwise from the top. Tab switches tool groups, arrow keys highlight a tool, Enter assigns it. Escape goes back to Appearance.

### Notes

Notes is at the top of the default Home wheel and available from search and the tray. Type to autosave locally under your Windows account. Use +, Ctrl+N or Ctrl+T for a new tab. Click a title, scroll over the tab strip, or use Ctrl+Tab and Ctrl+Shift+Tab to switch. The first line names each tab. Notes uses a solid surface independently of the ring material. The minus button or Esc docks the note. Hover to preview its first line, click to edit, or drag the pill to either screen edge. The pill returns when Oryn starts. Close or right-click and choose Hide pill to put it away without deleting notes.

### Voice notes

Click the mic in Notes to record, then stop to attach the audio. One clip per note, up to two hours. Click the waveform to seek, use Play to listen or Transcribe to append speech to the text. The small X beside the waveform removes just the audio after confirmation. Switching notes or docking stops recording. Note text and audio references use Windows user encryption; recordings in %LOCALAPPDATA%\Oryn\Voice are encrypted in chunks using Windows user protection (DPAPI). Legacy Oryn PCM recordings are upgraded on access. Transcription uses a temporary decrypted file, deleted on close. Removing a note removes its recording.

### Quick Record

Use Ctrl+Alt+X and click the video camera on the top toolbar or press V. Select a region, window (W) or monitor (F). You can also switch to recording after selecting. Alternatively search for Quick Record. Window selection sets a fixed screen rectangle, not a private window stream: moving or covering the window changes what gets recorded. Screenshot marks are not burned into live recordings. Choose microphone, system audio (both off initially) and 30 or 60 fps. Click the red circle to start. Drag the time to move the controls; use the pen for live annotation, pause to suspend recording and stop or Ctrl+Alt+R to finish. Windows display affinity keeps the controls out of supported captures.

MP4s save to Videos\Oryn. The review toolbar plays, trims, compresses, transcribes to a new note, exports GIFs, copies the file, saves a copy or shows the folder. FFmpeg is required from PATH or the General installer tab. Encoding probes NVENC, Quick Sync and AMF before falling back to software. During recording keep free space available on the temporary drive for video and any uncompressed audio. Offline transcription uses the optional whisper.cpp pack with the quantized multilingual base model. The speech process runs only during transcription.

### Timer

Open Tools > Timer, search for Timer, or use the tray menu. Select hours, minutes or seconds and type two digits. The wheel and arrow keys adjust a field. Space or Enter starts, pauses or resumes. R resets to the starting duration. Switching away from a running timer docks it automatically. Click the minus icon or press Esc to minimize to the pill. The close icon stops and closes the timer. The docked clock shows remaining progress around its rim. Hover to see the exact time. Drag the pill to either edge, click to reopen, or right-click to pause, resume or hide it. Oryn remembers the last duration and dock position, not an active countdown, when it quits.

### Music at the edge

Music is off on a fresh install. Shift+right-click the player or its edge tab and enable **Start Music with Oryn** to open the collapsed tab on each Oryn launch. This does not start playback, launch Spotify, or change Windows sign-in preferences. Closing the player only closes it for this session. Search Music or Spotify, choose Tools > Music player in the tray, or add Music under Everyday. The edge tab widens slightly on hover. Click it for controls. Drag the disc to either side to dock it. Click the disc or the song preview artwork to open the audio mixer. The pin keeps the card open; closing stops Oryn monitoring but does not stop playback. The chevron collapses the card immediately. Shift+right-click the tab or player for Prefer Spotify or Close player. Prefer Spotify uses a Spotify desktop session where available, falling back to the current Windows session. Controls depend on the source application. No Spotify login, Web API token or web player is needed. Shift+right-click Music and enable **Expand on song change** for a short now-playing preview. This is off by default and remembered between sessions. The disc rotates during playback and coasts to a stop on pause. Cover colors fade between tracks across the background, progress and waveform. Motion respects the Windows animation setting.

**Hide during full screen** is on by default. Music slides away when a full-screen app, game or video covers the display where the player is docked. The tab returns when that display leaves full screen; a pinned card returns expanded. Playback continues, but the visualizer and track checks pause while hidden. Shift+right-click the player or edge tab to turn this off.

Shift+right-click Music and toggle **Audio-reactive bars**. When enabled and playing, the five bars use WASAPI loopback on the default multimedia output, not the microphone. Other applications sharing the output can contribute. The stereo analyzer uses a 2,048-point Hann-window FFT, with boundaries at 140, 400, 1,400 and 4,500 Hz. It smooths the display with 24 ms attack and 145 ms release. Silence settles the bars. Disabling the option, or losing access to the output, uses the decorative animation. Windows may not expose protected audio. No samples are saved or transmitted. The analyzer stops when Oryn detects a pause or when the player closes.


### Background removal and signatures

Use Cutout on selected images or search Remove background for the file picker. Remove clipboard background reads a copied screenshot or image. Review transparency over the checkerboard and copy or save a new PNG. The bundled U2-Net-P model runs offline in the isolated OCR worker. Review hair, glass and fine edges. Source files are not replaced.

Sign and Saved signature open the pad first. Draw directly or use the folder to import a signature image with dark ink on white or transparent paper. Use the save icon to remember the signature for next time, and the checkmark to insert it into a selected file or choose a target. Saving is explicit and uses per-user Windows data protection in %LOCALAPPDATA%\Oryn\signature.dat. Use Clear to start a new drawing without removing the saved version. The undo arrow restores the saved version after edits. The trash icon removes the saved version. Copy sends a transparent image to the system clipboard and marks it excluded from clipboard history; pasted copies and the current clipboard remain independent.

Choose Sign on a PDF or Office document, or search Sign document for an image, PDF or Office file. Draw or reuse a signature and confirm. Choose the page, click or drag to place, resize with the wheel or +/- and confirm. Review before saving. PDFs and Office files produce PDF copies (Office export requires the desktop Office app); images produce PNG copies. This is an image of handwriting, not a certificate-based signature.

### Tool windows

Open a tool from the ring to expand it at the chosen icon. Drag the top strip to reposition a window. Quick Look and Compare also support edge resizing and maximizing. Windows animation settings apply. Screen sampling dismisses the ring immediately to keep it out of the captured pixels.

Clipboard accepts search text immediately. Hover an entry for actions, click it to copy, or press Enter to copy the first visible match. Shelf thumbnails load on demand for up to six visible rows. In Quick Look, move the pointer to reveal the image/PDF controls. Drag across a compression preview to compare supported sources with their results, or use the split circle in Cutout to toggle the original.

Tool windows use the ring's appearance preferences with native compositor blur and a solid fallback. Media, document pages, signature paper and capture pixels keep their own colors. Background and export operations continue to use the original files.

### Ring appearance

Right-click Oryn in the tray and choose **Settings > Appearance**, or type "appearance" in the ring. Smoked glass starts at 33% transparency. Choose Liquid glass, Frosted glass, Acrylic or Solid in the live preview. Choose an accent below the slider. Sky (blue) is the default; Iris, Rose, Coral, Honey, Leaf, Mint and Silver have separate light and dark variants. The rainbow swatch opens a live spectrum and brightness slider. Type or paste six hex digits (with or without #). Enter or the checkmark saves; Esc cancels. Custom colours keep the same RGB across light and dark themes. The accent follows the ring, customizer and tool controls. The slider saves on release. Left and right arrows select a style, Tab moves between controls and Space toggles switches. Settings are local to your Windows account.

Adaptive contrast limits how transparent the area under the labels can get and uses a contrasting accent. Follow system appearance uses the Windows app light/dark preference. Reduce transparency keeps the selected style but removes blur and transparency. Windows high contrast and system transparency settings take priority.

The glass finishes share a circular Windows Composition backdrop. Liquid glass alone samples the area under the ring once at opening for rim refraction. Only the edge effect is retained while visible, never written to disk. No background sampling loop runs.

## Global shortcuts
Right-click the tray icon and choose **Settings > Shortcuts**. Select a binding and press the new combination, or Esc to cancel. Switch each binding on or off separately. A new profile starts with global shortcuts off. Upgrades retain existing bindings. The examples below and elsewhere in this guide assume the suggested bindings are enabled. Recording reads its stop shortcut when recording starts.

| Shortcut | Action |
| --- | --- |
| Ctrl + Alt + Space | Ring, contextual for desktop and Explorer selections |
| Ctrl + Alt + X | Capture |
| Ctrl + Alt + A | Live Ink / switch between drawing and cursor |
| Ctrl + Alt + S | File shelf |
| Ctrl + Alt + Q | Quick Look |
| Ctrl + Alt + T | Translate selection or draw a region |
| Ctrl + Alt + V | Smart Paste |
| Ctrl + Alt + J | Compress clipboard or files |
| Ctrl + Alt + R | Stop recording |
| Ctrl + Alt + M | Audio mixer |
| Alt + Q | Peek (hold) |
| Ctrl + Alt + O | Pin or restore Peek |

## Peek
Enable Peek in Shortcuts. Hold Alt+Q to see through the foreground window. Once triggered, only Q needs to stay down. Release the main key to restore it. Scroll while holding to adjust opacity. Shift+scroll down reveals another window at the center, up brings it back (use Ctrl instead if Shift is part of the binding). Some protected or specially composited windows cannot be faded. Pin Peek is a separate toggle. The tray menu offers Restore Peek while a window is faded.

## Audio mixer
Click the cover art, right-click the Music tab, choose Tools > Audio mixer from the tray, or search for it in the ring. Scroll the Music tab for master volume. The master slider stays on top; the display button selects the playback device. Drag a slider or scroll to adjust it. When the list scrolls, use Ctrl+scroll for volume. Hover over an icon for its name and volume. Click an app icon or name to toggle mute. Right-click the mixer to switch between icons and names or access Music settings. The mixer does not scan sessions in the background when closed.

## Command palette
Open the ring and start typing. Click the center magnifying glass or press Ctrl+K to see all commands. Submenus retain the Back button and still accept typing. Scroll over the magnifier to open the palette and browse. Wheel and trackpad scrolling stop at the ends. Up and Down, Tab and Shift+Tab move the selection. Click or press Enter to run. Backspace edits the search; Ctrl+Backspace clears it. Esc returns to the same ring. Keys 1 to 8 still pick a wedge before you start searching. Search is local, with no history or indexing.

Try "grab words", "make this smaller", "transalte", "clpbrd", "combine pdf", "png to jpg" or "extract audio". Search ranks compatible commands for the current desktop or Explorer selection; "Choose files" opens a picker. Screen OCR and QR scanning start a capture and run after region selection. Clean link rewrites the current clipboard URL, and Create QR uses clipboard text.

## Auto-clean links
Right-click the Oryn tray icon and check Clipboard > Auto-clean links. Off by default, saved per user. Newly copied standalone HTTP(S) links are cleaned locally even if background history is paused. Changed links replace the Windows clipboard as plain text, so other formatting is lost. This uses Clean link, not Paste base URL. Turn it off before copying URLs that require exact query strings.

## Smart Paste and favourites
Copy text, a link, JSON, a colour (#RRGGBB, RGB or HSL), an image or files. Smart Paste offers actions for that content. Choose with the mouse or arrows and Enter. Paste actions replace the clipboard and attempt to paste into the previous window. If focus cannot be restored or the target is Windows Terminal or a console window, paste manually. Clean link filters common tracking fields and leaves recognized signed URLs alone. Paste base URL strips the entire query and fragment, which can break links such as YouTube watch URLs. QR scans only copy decoded text. For text/images use Save in an Explorer window, or select a folder and use Paste file on its ring. Oryn creates a new file, not an overwrite.

In Clipboard use Ctrl+F to filter. Star a row to keep it across restarts; use the footer star to switch lists. Favourites are saved separately (40 entries, 8 MiB) with Windows user protection in %LOCALAPPDATA%\Oryn\favourites.dat. Clearing history does not remove stars. Unstar to remove. Avoid starring secrets.

## Standalone compression
Ctrl+Alt+J or Tools > Compress accepts copied screenshots, copied media files or files from a picker. Use Ctrl+V inside the chooser for the clipboard. For screenshots, choose a target and copy, paste or save. Smart Paste > Compress and paste sends the result directly to the previous app. Screenshots stay in memory and are reduced in pixel dimensions only when above the PNG target. The receiving app may re-encode pasted images. Save PNG for an exact file size limit.

## File tools
- Select two images in Explorer for Compare. Drag the divider or use left/right.
- Files > Rename opens editable names with extensions kept separate. Tab moves between rows. Edit just one name, or mix individual edits with {name}, {n}, {date}, find/replace and case. The reset arrow returns a row to the current pattern. Enter applies the preview. Undo is available while the panel stays open. Renaming changes the originals.
- Compress targets a maximum per file: 2, 10 or 20 MB or a custom value. These are presets, not service guarantees.
- Images > Edit > Shield creates a fresh PNG from pixels. PDF > Files > More > Shield rebuilds an image-only PDF. This loses searchable text, links, forms and digital signatures and can increase size. Visible information stays intact. Review the copy before sharing.
- Ctrl+click shelf rows to select a subset. Workspace is a temporary shelf. Its clipboard imports are temporary files: copy them out before closing. Files added from disk are references, not backups.
- Drop files onto either Portal edge. Drag the current file out at another edge, scroll to change file, or copy all. Open or recall Portal from the tray menu. Closing one end closes the group.


## Pick Colour
Select Pick Colour on the ring. Click a pixel, press Enter or use Ctrl + C to copy #RRGGBB. The magnifier only runs in this separate tool. Esc cancels.

## Capture
Region, window, display and all displays: R, W, F, A. After selection, 1 through 7 choose arrow, rectangle, ellipse, pen, highlighter, number and text. Nudge with arrows or resize with Shift + arrows. Tab hides the strip. Ctrl + Z/Y undo/redo. Enter or Ctrl + C copies, Ctrl + S saves PNG, P pins. Pinned images support drag, wheel zoom and right-click dismissal. Esc exits. Protected video and secure desktops may not be capturable.

After selecting a region, O copies local OCR text, Q reads QR, M measures pixels. OCR uses local PP-OCRv5 mobile English and installed script packs with automatic selection per detected line. Mixed scripts, rotated text and decorative fonts can be unreliable. If the worker fails or returns no text, Oryn tries Windows OCR using your installed profile languages. Quick Look uses embedded page text when available, otherwise OCR.

Pin a crop, Quick Look page or clipboard image. Wheel zooms, Ctrl+wheel changes opacity, C copies, S saves and H requests exclusion from compatible capture apps. This is not a privacy guarantee.

## Translate
Optional: Turn on Translate on Arabic selection in the tray to check highlighted text locally after a mouse drag in supported apps. Click the temporary globe to translate. This is off by default.

Highlight text and use Translate on the main ring or Ctrl+Alt+T. Oryn reads the active selection through Windows accessibility on demand, without copying. If the app exposes no selection, drag a region to translate instead. In Capture use the globe icon on the main toolbar or press T. Choose the pin icon to overlay a translated copy in place. Right-click the overlay to dismiss it. Smart Paste > Translate accepts clipboard text and screenshots, and offers paste back into the previous window. Ctrl+C copies the translated text. Scroll longer passages. The original is shown for review; ambiguous words, layout and very small text can produce mistakes.

Offline translation uses quantized MarianMT via ONNX Runtime. In the installer, choose Translation and toggle each direction you need between English and Arabic, Spanish, French or German. Each direction is an independent download. Click either language in the translation window to choose a pair, or use the arrows to reverse it. Arabic script selects Arabic to English automatically; otherwise Oryn uses your last available non-Arabic-source pair. For screenshots also select Arabic or Latin scripts under Recognition as appropriate. Inputs are passed over local pipes; the isolated worker exits after each request. Use short passages (up to 256 model tokens per line). Other source languages are not automatically identified by the offline worker.

The globe opens the optional Google Translate target picker. Only choosing a target sends text to Google in the browser, never the screenshot. Text may appear in browser history. No automatic online fallback.

## Live Ink
K shows the pointer halo and keys while Live Ink has focus, not typing in other apps. M toggles a frozen magnifier; wheel adjusts it, D releases the frozen frame. P pen, H highlighter, L laser, R arrow, C ellipse, E eraser, S spotlight (wheel adjusts size), F fading ink, B whiteboard, D freeze. Shift snaps arrows and constrains shapes. Z/Y undo/redo. Space returns to the cursor; Ctrl + Alt + A resumes. Drag the toolbar by its margins. Esc exits when focused.

## Quick Look and shelf
Quick Look sizes the preview to the document. Use the chevrons or arrow keys to switch pages. Use Ctrl + wheel to zoom, drag to pan, and the fit icon to reset. Double-click a shelf item for Quick Look. Removing a shelf entry leaves the original file in place.

## Files
Open Tools > Convert without a selection. Convert sits at the top of image, audio, video, Office and PDF rings. It uses the current selection. PDF exports include PNG or JPG per page and TXT for embedded text (not OCR). Page grid creates contact sheets with up to 12 pages each. Use Ctrl + S to save all copies, Ctrl + C to copy a displayed image or extracted text, and Esc to discard. Audio Level targets -16 LUFS. Smart Paste includes word count and plain-text clipboard conversion. Sign is under Tools. Browse remains available in search and Home customization. Plain text replaces the clipboard's formatting with Unicode text.

Convert detects the input type. Batch files should be of one type. Review staged copies before saving. Target sizes depend on the source and codec. FFmpeg and ffprobe on PATH are needed for media and some image codecs; HEIC support depends on available decoders. Hardware encoding depends on the driver and codec. SVG uses resvg, PDF uses PDFium. PDF input is read on demand (under 4 GiB per file). Office PDF export requires the corresponding desktop Office application and runs in a worker with a 90-second timeout. If an Office prompt remains, dismiss it in Office. Copy and Duplicate stage the entire batch before publishing it. Cancel from the progress window for slow transfers. PDF signing places a drawn signature, not a cryptographic signature. The file shelf stores paths, not backups. Clipboard supports text, screenshots and copied images. Opening the panel never imports pre-launch clipboard contents. Use + or Ctrl + V to add the current clipboard, or drop an image file into the window. While Oryn is running, background history is enabled by default. Toggle History in Clipboard or Background clipboard history in the tray. Ordinary history is kept in memory; the toggle setting and explicitly starred items persist. Clearing history removes Oryn entries, not the current Windows clipboard. Quitting Oryn discards history. The tray listens for clipboard changes, ignoring apps that explicitly exclude clipboard monitoring or history. Unmarked sensitive content can be captured. Pause before copying secrets. History stores up to 40 entries or 8 MiB of text and encoded images, evicting oldest entries first. Oversized entries are skipped. Decoding, encoding and copying can temporarily require additional memory.

## Settings and upgrades
Global shortcuts are opt-in on new installs. Choose them on the Shortcuts tab during setup; you can remap them later from the tray. Use the tray to open Oryn or Settings > Shortcuts. Shortcut examples in this guide assume those combinations are enabled. The first upgraded launch copies missing preferences and notes to HKCU\Software\Oryn and missing favourites, signature and shelf files to %LOCALAPPDATA%\Oryn. It leaves the original Orbit data in place.

## Build and test
Use 64-bit MinGW-w64 (g++, gcc and windres) with Windows headers and PowerShell from the repository root.

- .\build.ps1 builds the portable app in release. Use -Warnings for additional compiler diagnostics.
- .\installer.ps1 builds the component manager and Oryn-Setup.exe from that release. Add -TestInstall for an isolated installation, upgrade and removal check. To sign a release, supply -SigningThumbprint with the full thumbprint of a trusted code-signing certificate with a private key in the Windows personal store. This signs all five Oryn executables before packaging, signs the installer last and fails on missing or invalid signatures or timestamps. Builds without this flag are unsigned.
- .\test.ps1 -IncludeDesktop -Benchmark builds separate checks in checks/ and runs the regression suite. The desktop check reads the shell folder without changing selection. Benchmarks measure offscreen rendering, not end-to-end input latency. Use -BuildOnly to compile without running, or -SkipCompile to reuse matching test binaries.
- Native code lives in src/, resources in assets/, tests in tests/, and older measurement reports in docs/. Diagnostic builds use ORYN_ENABLE_TESTS. Third-party notices are in vendor/licenses.
