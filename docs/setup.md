# Set up Kitski

## Install Kitski

**Upgrading from Oryn?** Quit Oryn and run the Kitski installer. Your settings, notes, and downloaded packs carry over. Open **Kitski** from Start after setup.

1. If Kitski is running, quit it from the tray menu.
2. Run `Kitski-Setup.exe`.
3. Select **Continue**. To choose recognition models, translation languages,
   or shortcuts first, select **Customize installation**.
4. On **Tools and startup**, choose any extras and select **Continue**.
   Setup checks for yt-dlp and the FFmpeg tools in the app folder and on
   your PATH. You can skip all downloads and add tools when prompted.
5. Choose a [file search option](#find-apps-and-files) and select **Install Kitski**.
   Setup selects **Kitski Index** for local NTFS drives. If Everything is running,
   setup selects **Everything** instead and reuses its index for file names.
   You can also search only your personal folders or turn file search off.
6. Select **Open Kitski**. Press **Ctrl+Alt+Space** or click the tray icon to open the ring.
   New installs enable only the ring shortcut. Upgrades keep your saved shortcuts.

Setup installs Kitski for your account in `%LOCALAPPDATA%\Programs\Oryn` and
adds a Start menu shortcut. To start the app when you sign in to Windows,
select **Tools and startup > Launch at sign-in** during setup.

For a portable installation, keep the executables, libraries, `ocr`, and
`licenses` together. Quit any running copy of Kitski, then open `Oryn.exe` in
that folder.

| Optional tool | What it does |
| --- | --- |
| Video downloads (yt-dlp) | Save videos from supported links. |
| FFmpeg and ffprobe | Record your screen, convert media and extract audio. Choose both media tools for MP4 and audio downloads. |
| Offline transcription | Turn voice notes into text locally. |
| GPU acceleration for speech | Speed up offline transcription on a Vulkan GPU. Requires the offline transcription pack. |

## Install without prompts

Close Kitski and its tools before upgrading. Run `Kitski-Setup.exe --silent` to install for the current Windows user. New installs use Everything if running, otherwise Kitski Index. Upgrades keep existing preferences and optional packs. Silent setup skips extra downloads and leaves Kitski closed. Open Kitski from Start.

To remove the app from PowerShell, quit Kitski and run `& "$env:LOCALAPPDATA\Programs\Oryn\Oryn.Packs.exe" --uninstall --silent`. Kitski keeps your personal data.

## Open Settings

Right-click the tray icon and select **Settings**, or type **settings** in the ring.
Press **Ctrl+Tab** to move between sections. Select the sidebar icon or press **Ctrl+B** to show or hide section names. Kitski remembers the sidebar layout and the window position when you move Settings.

Kitski checks GitHub once a day and sends a silent Windows notification for each new version. Click the notification or select **Update available** in the tray menu. Choose **View update**, then download and run the installer to update Kitski in place. To check manually or turn off daily checks and notifications, go to **Settings > About**.

| Section | What you can change |
| --- | --- |
| General | Launch at sign-in, base currency, document converter, browser ring, Arabic translation prompts and file dragging. |
| Appearance | Ring material, accent color, transparency and contrast. |
| Rings | Choose and reorder tools on the Main and Tools rings. |
| Shortcuts | Select a key combination to change it, or use the switch to enable it. |
| Features | Manage clipboard history, Music, Notes, alert sounds, Peek, search and the desktop fox. |
| Languages | Add recognition models, language pairs, media tools and offline transcription. |
| About | Find updates, benchmarks, the manual, source code and the issue tracker. |

## Show the desktop fox

Search for `fox` in the ring or open **Settings > Features > Companion**.
Turn on **Desktop fox**. Hover over a color to preview a theme and click to apply it.
Click the fox to open your home ring.
Drag the fox to reposition it. Kitski remembers the spot on that display.

Drop files onto the fox and drag the paper from its mouth into a folder or another app
to copy them. Click the paper to see file actions. Right-click the fox and select
**Release files** to clear the selection. The fox holds up to 256 file paths in
memory until you copy them, release them, hide the companion or quit Kitski.
Hold **Ctrl** while dropping files to go straight to file actions, or turn off
**Hold dropped files** to make that the default.

Right-click the fox to start a walk, stretch or tail chase. To try **Perch on
window**, leave space above the active window and move it while the fox sits on top.
Turn on **Movement > Wander**
for occasional walks across displays.

Rest the pointer near the fox's nose for a paw tap. Move it back and forth
nearby to invite a pounce. Pet the fox a few times in a row to see a heart.

Right-click the fox and select **Companion settings** to change its personality
or how often it animates while idle. **Adaptive** adjusts the fox's energy and
curiosity as it rests, plays and gets attention. Kitski saves four scores locally
so the fox remembers them after a restart. Use **Pointer**, **Movement** and
**Reactions** to turn individual behaviors on or off. The fox hides
when you use a full-screen app on its display.

Drag a web link onto the fox to save it to Shelf. Right-click to open
Shelf, launch Workflows, or turn on a stretch reminder every 45 minutes.
After a media download, click the envelope to show the file in Explorer.
You can also right-click and choose **Show last download**.

## Add or remove components

Right-click the tray icon and select **Settings > Languages**. Select **Text recognition**, **Offline translation**, or **Media and speech**.
Turn each component on to download it or off to remove it, then select **Apply**.
Setup lists the download size of each component.

| Tab | What to select |
| --- | --- |
| **Recognition** | English optical character recognition (OCR) is included. Add Arabic, Latin scripts, Cyrillic, Greek, Devanagari, or Korean to read images in those scripts. |
| **Translation** | Add each direction you use. For example, English to Spanish and Spanish to English are separate downloads. |
| **General** | Choose video downloads, FFmpeg and ffprobe, offline transcription, GPU speech support or launch at sign-in. |

Recognition reads characters in an image. Translation changes the language.
For example, to translate an Arabic screenshot into English, install **Arabic**
under **Recognition** and the Arabic-to-English direction under **Translation**.

## Open the ring and search

Click the tray icon or use the ring shortcut. The default home ring starts with
**Notes** at the top. Clockwise, the other slots are **Capture**, **Annotate**,
**Shelf**, **Clipboard**, **Music**, **Translate**, and **Tools**.

- Hover over a tool to see its keyboard shortcut. The ring shows your active shortcut or the slot shortcut.
- Press **Ctrl+1** through **Ctrl+8** to run a slot, starting at the top. You can also
  use the arrow keys and press **Enter**.
- Start typing to search. To browse all commands, select the center
  magnifying glass, scroll over it, or press **Ctrl+K**.
- Type `Bluetooth`, `refresh rate`, or `Control Panel` to open a Windows setting.
- Try `grab words`, `png to jpg`, or `extract audio`. Kitski ranks actions
  for the current selection.
- Use **Up**, **Down**, **Tab**, **Shift+Tab**, or the scroll wheel to
  move through results. Press **Enter** to run a command.
- Press **Ctrl+A** to select the search text or **Ctrl+Backspace** to clear it.
  Press **Esc** to return to the ring. Select the center of a submenu to go back.
- With files selected, press **Space** on the ring to preview the selection.

**Tools** includes Smart Paste, Storage, Convert, Timer, Pick colour,
Compress, Crop, and Sign. The submenu skips tools already on the main ring.
You can find every tool in Search.

In a browser, use the [browser ring](files.md#save-a-page-or-selection) to save a link, copy a clean URL, save video or audio, or clip text to Notes. To keep your home layout in browsers, turn off **Settings > General > Browser ring** in the tray menu.

## Find apps and files

Open the ring and type a name. Matching Kitski tools appear first, followed
by installed apps and files. For example, type `music` to open Music player.
Use `app:visual studio` to search installed
apps or `file:trip budget` to search file and folder names. File search
starts after two characters.

Press **Enter** to launch an app, open a folder, or open a supported document.
Press **Ctrl+Enter** on a file or folder to show it in Explorer. Kitski shows
scripts, executables, shortcuts, and unfamiliar file types in Explorer by default.

Use a prefix to narrow a search, or describe what you remember:

| Try | What Kitski looks for |
| --- | --- |
| `pdf:assignment`, `image:sunset`, `video:lecture` | Names that match the selected file type |
| `recordings from today` | Recordings created today |
| `big videos on D` | Videos on D:, largest first |
| `PDFs downloaded yesterday` | PDFs created yesterday in folders with “download” in the path |
| `screenshots from last week` | Screenshot names and folders from the previous Monday through Sunday |
| `photos from December` | Images by file timestamp |
| `last PowerPoint I edited` | Presentations by last modification |
| `files larger than 500 MB` | Files over 500 million bytes |
| `recent downloads except images` | Recently added downloads, excluding image formats |

Kitski identifies recordings by date, file name, and folders such as OBS and
Captures. Add `just` to prioritize recordings from the last 15 minutes.

Select a file with the arrow keys. Press **Space** for Quick Look or **Tab**
for actions such as **Compress**, **Convert**, **Rename**, or **Add to Shelf**.
You can also right-click a result. **Esc** returns to the same result.
Press **Shift+Space** to preview the first result while typing.

To find files you opened or saved through Kitski, turn on **Remember files**
in **Settings > Features > Search**. Search for `recent files`,
`converted files`, or `compressed files`. Turn off **Remember files** to clear the list.

Choose a source in **Settings > Features > Search > Search source**:

- **Kitski Index** searches names on local fixed NTFS drives. The first scan
  runs in the background and can take several minutes. Kitski skips system
  entries, inaccessible folders, and reparse points such as directory links.
  It uses the NTFS change journal to refresh changed folders when you search.
  If the journal no longer covers the last scan, Kitski rebuilds the snapshot.
- **Everything** uses [Everything](https://www.voidtools.com/) for name
  searches if it is running. Descriptive filters use personal folders in this mode.
- **Personal folders** searches your local Desktop, Downloads, Documents,
  Pictures, Music, and Videos. This temporary index covers up to 65,536
  entries and skips hidden folders and some development folders.

Kitski searches personal folders on drives whose index is still being built. Switching
sources leaves the Everything app and its startup preferences unchanged.

Open **Settings > Features > Search** to choose sources or reset ranking.
Frequently used apps and actions move up in the results. Exact command
matches stay first.

## Explore storage

Open **Tools > Storage**, or select a folder in File Explorer and open
**Storage** on its ring. In Search, press **Tab** on a folder and choose
**Storage**. You can also pin Storage to your home ring.

| Type in Search | View |
| --- | --- |
| `what's taking up space on D` | Files and folders at the root of D: |
| `largest folders in downloads` | Folders ranked by the size of their contents |
| `biggest files from this week` | Files created in the last seven days |
| `files I haven't modified in a year` | Files last modified at least 365 days ago |

Use the drive selector or folder icon to change location. Hover over the
ring or list for a size and percentage. Select a folder to explore it.
Click the centre or press **Backspace** to go up. Select a parent folder
in the path to jump directly to it. Press **F5** to refresh.

Use the filter icon beside **Types** to show folders, recently added files,
or files unchanged for a year. Sort the list by name or size. **Types**
groups files by extension. Select a type to see its largest files.
The list shows up to 180 files or 256 items.
The centre total includes smaller items grouped under **Remaining**.

Hold **Ctrl** and scroll over a segment or list item to zoom in.
Percentages in the zoomed ring use the selection total. Click the centre
to reset zoom. Hover over a file and press **Space** for Quick Look, or
drag a file to an open Shelf window.

Select a file to show it in Explorer. Supported media and PDFs also have
**Open** and **Compress** actions.

### Move items to the Recycle Bin

Hover over a file or folder and press **Delete**, or right-click it and
choose **Move to Recycle Bin**. To select multiple items, use **Ctrl+click**
to toggle individual items or **Shift+click** to select a range in list order.
Press **Delete** or select the trash icon to review the selection.

Check the names, locations, file count and size, then choose **Move to Bin**.
Folders move with all their contents, including files excluded from the map.
Press **Esc** to cancel. Storage refreshes after the operation.

Kitski blocks drive roots, folders directly under a drive root, core Windows
and application directories, and user folders such as Desktop and Downloads.
You can select individual items inside Desktop and Downloads. If a selection
includes a protected location, remove it from the selection and try again.

Storage shows the space files occupy on disk and counts hard links once
within the selected location. Hover over a file to see both sizes when
its file size differs significantly from its space on disk.
Storage uses Kitski Index and recent NTFS changes.
If the index is off or unavailable, Storage scans the selected location.
Press **F5** to bypass cached folder totals or close Storage to stop a scan.
Storage works on fixed NTFS drives and skips system entries, junctions,
other reparse points and inaccessible folders. The free space meter uses
Windows' total for the whole drive.

## Calculate in Search

Open the ring and type or paste an expression, such as `12*8`.
The number row and numeric keypad both start Search.

Click the answer or press **Enter** to copy the number and close Search.
Press **Ctrl+C** to copy and keep Search open. Type `ans` to use the last
copied result in another calculation. Kitski remembers it until you quit.

| Try | Result |
| --- | --- |
| `1250 * 1.15` | 1,437.5 |
| `15% of 840` | 126 |
| `20% off 90` | 72 |
| `200 + 15%` | 230 |
| `sqrt(144) + 2^3` | 20 |
| `180 cm in ft` | Decimal feet and the nearest whole inch |
| `2 GiB in MB` | 2,147.483648 MB |
| `32 F to C` | 0 degrees Celsius |
| `255 to hex` | 0xFF |
| `100 USD to GBP` | Pounds and the exchange rate date |

You can also ask a question or spell out a calculation:

| Try | Result |
| --- | --- |
| `How many feet are in 180 cm?` | 5 ft 11 in, rounded to the nearest inch |
| `5 feet 11 inches to cm` | 180.34 cm |
| `1h 30m in minutes` | 90 min |
| `What percent of 200 is 40?` | 20% |
| `square root of 144` | 12 |
| `twenty five plus seven` | 32 |

As you type, Search suggests a completion in lighter text. Press **Tab**
or **Right arrow** to accept it. For example, `180 cm in f` suggests
feet, while `20 c in f` suggests Fahrenheit. If several units match,
use the arrow keys and press **Enter** to select one.

Use a period for decimals. You can group thousands with commas.
Search supports parentheses, powers, factorials, `mod`, `pi`, `e`, `abs`,
`round`, `floor`, `ceil`, `sqrt`, `cbrt`, `exp`, `ln`, `log` (base 10),
and `log2`. Use radians for `sin`, `cos`, and `tan`, or add a degree sign.
Convert length, weight, temperature, time, speed, area, angle, energy,
storage, and volume with `in` or `to`. Cups and gallons use US measures.

Enter a currency name, country, symbol, or code. For example,
`50 dollars to Japan` and `$50 to JPY` both convert US dollars to yen.
If several currencies match a name such as `rupees`, select a country.

Kitski uses [European Central Bank reference rates](https://www.ecb.europa.eu/stats/policy_and_exchange_rates/euro_reference_exchange_rates/html/index.en.html)
for supported pairs and [Frankfurter](https://frankfurter.dev/) for other
currencies. The date below the answer shows
the older of the two rates when the dates differ.

Kitski downloads each rate table on first use and refreshes it on demand
after 24 hours. Your expression stays on your PC. Offline conversions
use the last saved table.

To change your base currency, search for **Base currency** or open
**Settings > General > Base currency** from the tray. Enter a currency name or
code such as `PKR`. Kitski starts with the currency from your Windows
region. Type a price such as `GBP 25` in Search or select it with
[Smart Capture](screen.md#use-smart-capture) to convert it.

## Customize the home ring

1. Go to **Settings > Rings** and select **Main** or **Tools**.
2. Select a slot on the preview. Scroll through the list or type a phrase such
   as `make a video smaller` or `remove the background`.
3. Select a tool or press **Enter** to assign the highlighted result.
   Drag one slot onto another to swap them.

Kitski saves each change immediately. **Reset** restores the selected ring.
Tools already on Main are hidden from the Tools list. To open the second ring
without a shortcut on Main, search for `Tools ring`.

Press **1** through **8** to select a slot before typing. Press **Tab** to
switch rings. Use the arrow keys to highlight a result. Press **Esc** to
clear the search, then **Esc** again to return to Appearance.

## Configure global shortcuts

Select **Settings > Shortcuts** in the tray menu. Select a shortcut and press
a new combination. Press **Esc** to cancel. Use the switch beside a shortcut
to turn it on or off. If another app uses the combination, choose a different one.

| Suggested shortcut | Action |
| --- | --- |
| **Ctrl+Alt+Space** | Open the ring for your current selection. |
| **Ctrl+Alt+X** | Capture the screen or start a recording. |
| **Ctrl+Alt+A** | Start Live Ink or return to drawing. |
| **Ctrl+Alt+S** | Open the file shelf. |
| **Ctrl+Alt+Q** | Open or dismiss Quick Look. |
| **Ctrl+Alt+T** | Translate a selection, type or paste text, paste a screenshot, or capture a region. |
| **Ctrl+Alt+V** | Open Smart Paste. |
| **Ctrl+Alt+J** | Compress a clipboard image or file. |
| **Ctrl+Alt+R** | Stop recording. Kitski reads this setting when recording starts. |
| **Ctrl+Alt+M** | Open the audio mixer. |
| **Alt+Q** | Hold to use Peek. |
| **Ctrl+Alt+O** | Pin or restore Peek. |

Global shortcuts are optional. Keys listed inside a tool's guide work while
that tool has focus. To open the ring while dragging files, turn on
**Settings > General > Alt while dragging** in the tray menu, then hold **Alt** during the drag.

## Change the appearance

Select **Settings > Appearance** or search for `appearance`.

| Setting | Effect |
| --- | --- |
| Material | Choose Bubble (default), Smoked glass, Frosted glass, Acrylic, or Solid. Bubble magnifies the background under the ring. |
| Transparency | Drag the slider. Kitski saves the value when you release it. The default is 33%. |
| Accent | Select a preset or the rainbow swatch. Use the spectrum and brightness control or enter six hexadecimal digits, such as `#4CA6FF`. Press **Enter** to save or **Esc** to cancel. |
| Adaptive contrast | Limits transparency evenly across the ring and adjusts the accent for readability. |
| Follow system appearance | Uses the Windows light or dark app theme. |
| Reduce transparency | Removes transparency and blur without changing the selected material. |
| Highlight background | Show a rounded background behind the hovered ring item. By default, only the icon and label change color. Windows High Contrast uses an outline. |

The ring, Search, Timer, and Audio mixer use your chosen material. Larger
panels, menus, and the Capture toolbar use a stronger tint for readability.

Notes uses a solid background. Music uses colors from the album cover.
Document pages, signature canvases, and media previews keep their own colors.
Windows contrast and transparency settings take priority.

Drag a tool's top strip to move it. Drag an edge or corner to resize Notes,
Clipboard, Shelf, Translate, Quick Look, recording previews, Compare, Cutout,
Crop, Edit Image, Edit Video, the PDF editor, Sign, or Storage.
Kitski remembers the size and position you choose for each tool.
Clipboard and Shelf adjust their height to fit the list until you resize them vertically.

## Hardware acceleration

Choose a mode in **Settings > General > Hardware acceleration**. OCR and Cutout
include GPU support through DirectML. For speech, select **Download GPU speech pack**
in the same menu or choose **GPU acceleration for speech** during setup.
The optional download is about 14 MiB. Install **Offline transcription** as well.
To remove the GPU pack, choose **Manage GPU speech pack**, turn it off and apply the changes.

| Mode | When Kitski uses the GPU |
| --- | --- |
| Automatic | Cutout batches of at least 6 images, OCR batches of at least 8 images or pages, and recordings of at least 30 seconds. |
| CPU only | Run these models on the CPU. |
| Prefer GPU | Try the GPU for small jobs too. |

The first transcription can take longer while the graphics driver prepares shaders.
Kitski retries on the CPU if a GPU job fails. Offline translation and interactive
subject selection use the CPU. Video encoding has its own hardware selection.

## Update or remove Kitski

Quit Kitski from the tray before you install a new version or remove the app.
To uninstall it, open Windows **Settings > Apps > Installed apps**, find
**Kitski**, and select **Uninstall**. Windows keeps your
[saved settings and personal data](privacy.md).

[Back to the Kitski manual](../README.md)
