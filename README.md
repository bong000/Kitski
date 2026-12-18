<p align="center">
  <img src="assets/Oryn.svg" width="82" height="82" alt="Oryn Point Glacier logo">
</p>
<h1 align="center">Oryn for Windows</h1>

<p align="center">A native Windows launcher that puts tools around your cursor.<br>
Select a file for relevant actions, or start typing to find a tool.</p>

<!-- github-gallery -->
<p align="center">
  <a href="https://github.com/bong000/Oryn/releases/latest/download/Oryn-Setup.exe"><strong>Download Oryn for Windows x64</strong></a>
  &nbsp; · &nbsp; <a href="CHANGELOG.md">What's new</a>
  &nbsp; · &nbsp; <a href="docs/setup.md">Setup guide</a>
</p>

<p align="center">
  <img src="assets/screenshots/oryn.webp" width="960" alt="Open the ring, select Search, type timer, start a five-minute timer, then minimize it and hover over the clock to see the time left.">
</p>

<p align="center"><a href="#get-started">Get started</a> &nbsp; · &nbsp; <a href="#find-a-tool">Tool guides</a> &nbsp; · &nbsp; <a href="#performance">Performance</a> &nbsp; · &nbsp; <a href="#privacy">Privacy</a></p>
<!-- /github-gallery -->

## Get started

1. **Install Oryn.** Open `Oryn-Setup.exe` and select **Install Oryn**. Windows may show an unknown publisher warning because this preview is unsigned.
2. **Open the ring.** Click the Oryn icon in the Windows notification area. If you don't see it, expand the tray.
3. **Start a timer.** Type `timer`, press **Enter**, set a duration, and press **Space**. Select the minimize icon to dock the clock. Hover over it to check the time left.

To open the ring from the keyboard, right-click the tray icon and select
**Settings > Shortcuts**. Enable **Oryn ring** to use **Ctrl+Alt+Space** or
choose your own shortcut. New profiles start with global shortcuts off unless
you enable them during setup.

<!-- github-gallery -->
<details>
<summary><strong>Choose optional components during setup</strong></summary>

<p align="center"><img src="assets/screenshots/installer.png" alt="Oryn installer with Install Oryn and Customize installation options" width="390"></p>

Select **Customize installation** to add languages, offline transcription,
or FFmpeg for video recording and media conversion. You can also
[add components later](docs/setup.md#add-or-remove-components).

</details>
<!-- /github-gallery -->

## Use the ring with a selection

Select files on the desktop or in File Explorer, then use your ring shortcut.

| Select | Try |
| --- | --- |
| A PDF | Type `split` to save each page as a separate PDF. |
| Multiple PDFs | Merge them into a single document. |
| Two images | Compare them with a movable divider. |
| A folder | Save clipboard content into it. |

No file selected? Search for **Browse files**, open **Convert files**, or
use **Smart Paste** to work with a screenshot on the clipboard.

<!-- github-gallery -->
## See Oryn in action

![Oryn home ring and docked Music player](assets/screenshots/ring-and-music.png)

Drag Music, Notes, or Timer to either edge of a display. Oryn remembers
the monitor and position of each tab. [Learn about edge tabs](docs/desktop.md#use-edge-tabs).

<details>
<summary><strong>Search, Timer, Capture, and the home ring editor</strong></summary>

<p align="center">
  <img src="assets/screenshots/search.png" width="49%" alt="Search results for screen, including Capture and Quick Record">
  <img src="assets/screenshots/timer.png" width="49%" alt="Timer with 18 minutes and 12 seconds remaining">
</p>

Select an area in **Capture**, then use the toolbar to mark up the screenshot.

![Capture selection with a circle and an arrow pointing to the sun](assets/screenshots/capture.png)

In **Customize home ring**, select a slot to change its tool.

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
| Crop images, trim videos, convert or compress media, remove a background, sign a document, or rearrange PDF pages | [Edit and convert files](docs/convert.md) |
| Take notes, transcribe a voice memo, time a task, keep the display on, or see through a window | [Use desktop tools](docs/desktop.md) |
| Control playback, follow Spotify, adjust app volume, or switch audio outputs | [Control music and audio](docs/audio.md) |
| Check what Oryn saves, deletes, downloads, or sends to another service | [Understand data storage](docs/privacy.md) |

## Performance

Oryn uses native C++ and Windows graphics APIs. On one Windows x64 PC,
the tray used **42 MiB of RAM with Music open**. The default Smoked glass
ring finished its opening animation in **135 ms** on a typical repeat open.
These are separate measurements. Running tools, processing files, and
loading offline models can use more memory.

[See the measurements](docs/Oryn-Performance.md) · [Compare materials](docs/Ring-materials.md)

## Privacy

**Clipboard history is on by default.** Recent items stay in memory until
you clear them or quit Oryn. To pause collection, right-click the tray icon
and turn off **Clipboard > Background clipboard history**.

Oryn uses Windows data protection for starred clipboard items, saved
signatures, notes, and voice clips. Installed translation models run locally.
[Review data storage and online features](docs/privacy.md).

## Work with the source

[Build and test Oryn](docs/development.md) · [Reliability checks](docs/Reliability.md) · [Dependency review](docs/Dependencies.md) · [Native code review](docs/Native-audit.md)

<!-- github-gallery -->
[Report a security issue](SECURITY.md) · [Release history](CHANGELOG.md)
<!-- /github-gallery -->
