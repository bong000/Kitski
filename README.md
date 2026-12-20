<p align="center">
  <img src="assets/oryn-midnight.png" width="100%" alt="Oryn, a radial launcher for Windows. The Bubble ring shows eight tools around Search, with Capture highlighted.">
</p>

<p align="center">A native Windows launcher that puts tools around your cursor.<br>
Select a file for relevant actions, or start typing to find a tool.</p>

<!-- github-gallery -->
<p align="center">
  <a href="https://github.com/bong000/Oryn/releases/latest/download/Oryn-Setup.exe"><strong>Download Oryn for Windows x64</strong></a>
</p>

<p align="center">
  <a href="https://github.com/bong000/Oryn/releases/download/v0.4.0/Oryn-in-action.mp4">▶ Watch Oryn in action</a> (1:34, MP4, 40 MB)
</p>

<!-- /github-gallery -->

## Get started

1. **Install Oryn.** Open `Oryn-Setup.exe`, select **Continue**, choose optional tools and a file search option, then select **Install Oryn**. See the [setup guide](docs/setup.md) for other options.
2. **Open the ring.** Press **Ctrl+Alt+Space** or click the Oryn icon in the system tray.
3. **Start a timer.** Type `timer`, press **Enter**, set a duration, and press **Space**. Select the minimize icon to dock the clock. Hover over it to check the time left.

To change or disable the shortcut, right-click the tray icon and select
**Settings > Shortcuts > Oryn ring**.

[Find apps and files](docs/setup.md#find-apps-and-files) by typing a name into the ring.
Oryn Index searches local NTFS drives in the background without an extra service.
Try `app:spotify`, `pdf:invoice`, or `video I just recorded`. Press **Tab**
on a file to see available actions.

[Storage](docs/setup.md#explore-storage) shows where your space goes. Open
**Tools > Storage** or type `largest folders in downloads`. Select a segment
to explore a folder or see the largest files of a given type.

To [calculate in Search](docs/setup.md#calculate-in-search), open the ring and type
`15% of 840`, `180 cm in ft`, or `100 USD to GBP`. Press **Enter** to copy the answer.

<!-- github-gallery -->
<details>
<summary><strong>Choose optional components during setup</strong></summary>

Choose **Customize installation** for recognition, translation and shortcuts.
Both setup paths offer video downloads, FFmpeg, offline transcription and launch at sign-in. You can also
[add components later](docs/setup.md#add-or-remove-components).

</details>
<!-- /github-gallery -->

## Use the ring with a selection

Select files on the desktop or in File Explorer, then use your ring shortcut.

| Select | Try |
| --- | --- |
| A PDF | Choose **Edit PDF** to arrange, sign, split or export pages. |
| Multiple PDFs | Drag thumbnails into the order you want and select **Save copy**. |
| An image | Choose [Edit image](docs/convert.md#edit-an-image) to crop, adjust colours, blur a region or remove the background. |
| Two images | Compare them with a movable divider. |
| A video | Choose [Edit video](docs/convert.md#crop-an-image-or-trim-a-video) to trim, crop, rotate, mute, reverse or change speed in one export. |
| A folder | Save clipboard content into it. |

You can also search for **Browse files**, open **Convert files**, or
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

| What you want to do | Guide |
| --- | --- |
| Install components, search commands, change shortcuts, or customize the ring | [Set up Oryn](docs/setup.md) |
| Capture a screen, record a video, draw over an app, measure pixels, or sample a color | [Capture and annotate](docs/screen.md) |
| Copy text from an image, scan or create QR codes, or translate a selection | [Read and translate text](docs/text.md) |
| Find a copied item, remove link trackers, reformat text, or paste an image as a file | [Use the clipboard and Smart Paste](docs/clipboard.md) |
| Save pages, copy clean links, save video or audio, or clip selections to Notes | [Use the browser ring](docs/files.md#save-a-page-or-selection) |
| Preview, organize, copy, rename, archive, or inspect files | [Manage files](docs/files.md) |
| Crop images, download or trim videos, export GIFs, convert or compress media, remove a background, sign a document, or rearrange PDF pages | [Edit and convert files](docs/convert.md) |
| Take notes, transcribe a voice memo, time a task, keep the display on, or see through a window | [Use desktop tools](docs/desktop.md) |
| Control playback, follow Spotify, adjust app volume, or switch audio outputs | [Control music and audio](docs/audio.md) |
| Check what Oryn saves, deletes, downloads, or sends to another service | [Understand data storage](docs/privacy.md) |

## Performance

In our Windows x64 tests, the Bubble ring opened in **146 ms** and Oryn used
**42 MiB of RAM** with Music open.

[Compare ring materials](docs/Ring-materials.md) or see the
[full performance results](docs/Oryn-Performance.md).

[Run the benchmark on your PC](docs/Benchmarking.md) or
[browse community results](https://github.com/bong000/Oryn/issues?q=is%3Aissue%20in%3Atitle%20%22Oryn%20Benchmark%22%20-%22Bug%22).

To report a problem, right-click the Oryn tray icon and select **Settings > About > Report a problem**.
You can also [open an issue on GitHub](https://github.com/bong000/Oryn/issues/new/choose).

## Privacy

**Clipboard history is on by default.** Recent items stay in memory until
you clear them or quit Oryn. To pause collection, right-click the tray icon
and turn off **Settings > Features > Clipboard > Background clipboard history**.

Oryn uses Windows data protection for starred clipboard items, saved
signatures, notes, and voice clips. Installed translation models run locally.
[Review data storage and online features](docs/privacy.md).

## Project resources

- [Build and test Oryn](docs/development.md)
- [Reliability checks](docs/Reliability.md)
- [Dependency review](docs/Dependencies.md)
- [Native code review](docs/Native-audit.md)

<!-- github-gallery -->
## Releases and security

[See what changed in each release](CHANGELOG.md). To report a vulnerability,
follow the [security reporting instructions](SECURITY.md).
<!-- /github-gallery -->

## License

Oryn's application code is available under the [MIT License](LICENSE).
[Cutout 12 Light](docs/Dependencies.md#cutout-12-light) is distributed as
open weights, separately from the application license. Third-party
libraries, tools, and models retain their own licenses.
