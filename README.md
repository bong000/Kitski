<p align="center"><img src="assets/Oryn.svg" alt="Oryn" width="96" height="96"></p>

<h1 align="center">Oryn for Windows</h1>

<!-- github-gallery -->
<p align="center"><a href="https://github.com/bong000/Oryn/releases/latest/download/Oryn-Setup.exe"><strong>Download Oryn for Windows (x64)</strong></a> · <a href="https://github.com/bong000/Oryn/releases/latest">Release notes and checksum</a></p>
<!-- /github-gallery -->

Oryn puts desktop tools in a circular menu called the **ring**. Open the ring over
a file to see actions for that file, or start typing to search all tools. For
example, select a PDF and type `split` to create a separate PDF for each page.

<!-- github-gallery -->
![Oryn home ring with Capture highlighted and the Music player docked on the right](assets/screenshots/ring-and-music.png)
<!-- /github-gallery -->

Oryn runs on 64-bit Windows. It uses native C++ and Windows graphics APIs.
You don't need Electron, Python, or .NET to run the app.

## Get started

1. **Install Oryn.** Run `Oryn-Setup.exe` and select **Install Oryn**. This preview
   is unsigned, so Windows might show an unknown publisher warning.
   You can also [build Oryn from source](docs/development.md).
2. **Open the ring.** Right-click the Oryn icon in the Windows notification
   area and select **Open Oryn**. If the icon is hidden, expand the tray.
3. **Try a tool.** Type `timer`, press **Enter**, set the time, and press
   **Space**. Switch to another window to dock the timer at the screen edge.
4. **Set your shortcut.** In the tray menu, select **Settings > Shortcuts**.
   Turn on **Oryn ring** to use **Ctrl+Alt+Space**, or assign your own shortcut.

Global shortcuts are off on a new profile unless you enable them in setup.
**Clipboard history is on by default.** To pause it, open the tray menu and
turn off **Clipboard > Background clipboard history**.

<!-- github-gallery -->
## Screenshots

<p align="center">
  <img src="assets/screenshots/search.png" width="49%" alt="Search results for screen, including Capture and Quick Record">
  <img src="assets/screenshots/timer.png" width="49%" alt="Timer with 18 minutes and 12 seconds remaining">
</p>

<details>
<summary>View Capture and the home ring editor</summary>

Select an area in **Capture**, then use the toolbar to mark up the screenshot.

![Capture selection with a circle and an arrow pointing to the sun](assets/screenshots/capture.png)

In **Customize home ring**, select a slot to change the tool that appears there.

![Home ring editor with the Notes slot selected](assets/screenshots/home-editor.png)

</details>
<!-- /github-gallery -->

## Find a tool

Select a guide for instructions, keyboard controls, examples, and limitations.
The guides cover commands that don't appear on the default ring.

| What you want to do | Guide |
| --- | --- |
| Install components, search commands, change shortcuts, or customize the ring | [Set up Oryn](docs/setup.md) |
| Capture a screen, record a video, draw over an app, measure pixels, or sample a color | [Capture and annotate](docs/screen.md) |
| Copy text from an image, scan or create QR codes, or translate a selection | [Read and translate text](docs/text.md) |
| Find a copied item, remove link trackers, reformat text, or paste an image as a file | [Use the clipboard and Smart Paste](docs/clipboard.md) |
| Preview, organize, copy, rename, archive, or inspect files | [Manage files](docs/files.md) |
| Convert or compress media, remove a background, sign a document, or rearrange PDF pages | [Edit and convert files](docs/convert.md) |
| Take notes, transcribe a voice memo, time a task, keep the display on, or see through a window | [Use desktop tools](docs/desktop.md) |
| Control playback, follow Spotify, adjust app volume, or switch audio outputs | [Control music and audio](docs/audio.md) |
| Check what Oryn saves, deletes, downloads, or sends to another service | [Understand data storage](docs/privacy.md) |

## Use the ring with a selection

Select one or more files on the desktop or in File Explorer, then open Oryn
with your shortcut. For example:

- Select **two images** to compare them with a movable divider.
- Select **multiple PDFs** to merge them into one document.
- Select **a folder** to save clipboard content into it.

If you haven't selected a file, search for **Browse files** or open a tool
such as **Convert files** to choose an input. For screenshots, try **Smart Paste**
before saving a file to disk.

## Work with the source

See [Build, test, and package Oryn](docs/development.md) for the repository
layout, prerequisites, test commands, and release checks.

For measurements and known limits, see [Performance](docs/Oryn-Performance.md),
[Ring materials](docs/Orbit-materials-benchmark.md),
[Offline translation](docs/Benchmark.md), and [Reliability checks](docs/Reliability.md).
