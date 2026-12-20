# Set up Oryn

## Install Oryn

1. If Oryn is running, quit it from the tray menu.
2. Run `Oryn-Setup.exe`.
3. Select **Continue**. To choose recognition models, translation languages,
   or shortcuts first, select **Customize installation**.
4. On **Tools and startup**, choose any extras and select **Install Oryn**.
   Setup checks for yt-dlp and the FFmpeg tools in the app folder and on
   your PATH. You can skip all downloads and add tools when prompted.
5. Select **Open Oryn**. Press **Ctrl+Alt+Space** or click the tray icon to open the ring.
   New installs enable only the ring shortcut. Upgrades keep your saved shortcuts.

Setup installs Oryn for your account in `%LOCALAPPDATA%\Programs\Oryn` and
adds a Start menu shortcut. To start the app when you sign in to Windows,
select **Tools and startup > Launch at sign-in** during setup.

For a portable installation, keep the executables, libraries, `ocr`, and
`licenses` together. Quit any running copy of Oryn, then open `Oryn.exe` in
that folder.

| Optional tool | What it does |
| --- | --- |
| Video downloads (yt-dlp) | Save videos from supported links. |
| FFmpeg and ffprobe | Record your screen, convert media and extract audio. Choose both media tools for MP4 and audio downloads. |
| Offline transcription | Turn voice notes into text locally. |

## Install without prompts

Quit Oryn before upgrading. Run `Oryn-Setup.exe --silent` to install for the current Windows user. Setup keeps existing preferences and optional packs. It skips extra downloads and leaves Oryn closed. Open Oryn from Start.

To remove the app from PowerShell, quit Oryn and run `& "$env:LOCALAPPDATA\Programs\Oryn\Oryn.Packs.exe" --uninstall --silent`. Oryn keeps your personal data.

## Open Settings

Right-click the tray icon and select **Settings**, or type **settings** in the ring.
Press **Ctrl+Tab** to move between sections. Select the sidebar icon or press **Ctrl+B** to show or hide section names. Oryn remembers the sidebar layout and the window position when you move Settings.

Oryn checks GitHub for a new release once a day. If an update is available, select **Update available** in the tray, then **View update**. Download and run the installer to update Oryn in place. To check manually or turn off daily checks, go to **Settings > About**.

| Section | What you can change |
| --- | --- |
| General | Launch at sign-in, base currency, document converter, browser ring, Arabic translation prompts and file dragging. |
| Appearance | Ring material, accent color, transparency and contrast. |
| Home ring | Choose and reorder your eight tools. |
| Shortcuts | Select a key combination to change it, or use the switch to enable it. |
| Features | Manage clipboard history, Music, Notes, alert sounds and Peek. |
| Languages | Add recognition models, language pairs, media tools and offline transcription. |
| About | Find updates, benchmarks, the manual, source code and the issue tracker. |

## Add or remove components

Right-click the tray icon and select **Settings > Languages**. Select **Text recognition**, **Offline translation**, or **Media and speech**.
Turn each component on to download it or off to remove it, then select **Apply**.
Setup lists the download size of each component.

| Tab | What to select |
| --- | --- |
| **Recognition** | English optical character recognition (OCR) is included. Add Arabic, Latin scripts, Cyrillic, Greek, Devanagari, or Korean to read images in those scripts. |
| **Translation** | Add each direction you use. For example, English to Spanish and Spanish to English are separate downloads. |
| **General** | Choose video downloads, FFmpeg and ffprobe, offline transcription, or launch at sign-in. |

Recognition reads characters in an image. Translation changes the language.
For example, to translate an Arabic screenshot into English, install **Arabic**
under **Recognition** and the Arabic-to-English direction under **Translation**.

## Open the ring and search

Click the tray icon or use the ring shortcut. The default home ring starts with
**Notes** at the top. Clockwise, the other slots are **Capture**, **Annotate**,
**Shelf**, **Clipboard**, **Music**, **Translate**, and **Tools**.

- Press **Ctrl+1** through **Ctrl+8** to run a slot, starting at the top. You can also
  use the arrow keys and press **Enter**.
- Start typing to search. To browse all commands, select the center
  magnifying glass, scroll over it, or press **Ctrl+K**.
- Try `grab words`, `png to jpg`, or `extract audio`. Oryn ranks actions
  for the current selection.
- Use **Up**, **Down**, **Tab**, **Shift+Tab**, or the scroll wheel to
  move through results. Press **Enter** to run a command.
- Press **Ctrl+A** to select the search text or **Ctrl+Backspace** to clear it.
  Press **Esc** to return to the ring. Select the center of a submenu to go back.
- With files selected, press **Space** on the ring to preview the selection.

**Tools** includes Smart Paste, Quick Look, Convert, Timer, Pick colour,
Compress, Crop, and Sign. The submenu skips tools already on the main ring.
You can find every tool in Search.

In a browser, use the [browser ring](files.md#save-a-page-or-selection) to save a link, copy a clean URL, save video or audio, or clip text to Notes. To keep your home layout in browsers, turn off **Settings > General > Browser ring** in the tray menu.

## Calculate in Search

Open the ring and type or paste an expression, such as `12*8`.
The number row and numeric keypad both start Search.

Click the answer or press **Enter** to copy the number and close Search.
Press **Ctrl+C** to copy and keep Search open. Type `ans` to use the last
copied result in another calculation. Oryn remembers it until you quit.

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

You can use a currency name, country, symbol, or code. Try
`100 USD in Pakistani`, `100 dollars to Pakistan`, or `$100 to PKR`.
If you type `rupees`, select the country from the list.

Oryn uses [European Central Bank reference rates](https://www.ecb.europa.eu/stats/policy_and_exchange_rates/euro_reference_exchange_rates/html/index.en.html)
for supported pairs and [Frankfurter](https://frankfurter.dev/) for other
currencies, including the Pakistani rupee. The date below the answer shows
the older of the two rates when the dates differ.

Oryn downloads each rate table on first use and refreshes it on demand
after 24 hours. Your expression stays on your PC. Offline conversions
use the last saved table.

To change your base currency, search for **Base currency** or open
**Settings > General > Base currency** from the tray. Enter a currency name or
code such as `PKR`. Oryn starts with the currency from your Windows
region. Type a price such as `GBP 25` in Search or select it with
[Smart Capture](screen.md#use-smart-capture) to convert it.

## Customize the home ring

1. In the tray menu, select **Settings > Home ring**.
2. Select a slot, then select a tool under **Everyday** or **More tools**.
3. To swap two tools, drag one onto the other. Selecting an already assigned
   tool also swaps the slots. Select **Reset** to restore the eight defaults.

Oryn saves changes to your home ring immediately. File actions
depend on your selection. Search stays in the center.

In the editor, press **1** through **8** to select a slot, **Tab** to switch
groups, the arrow keys to highlight a tool, and **Enter** to assign it.
Press **Esc** to return to appearance settings.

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
| **Ctrl+Alt+T** | Translate selected text or a screen region. |
| **Ctrl+Alt+V** | Open Smart Paste. |
| **Ctrl+Alt+J** | Compress a clipboard image or file. |
| **Ctrl+Alt+R** | Stop recording. Oryn reads this setting when recording starts. |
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
| Material | Choose Bubble (default), Smoked glass, Frosted glass, Acrylic, or Solid. Bubble gently magnifies the background across the ring and catches light as you hover over tools. |
| Transparency | Drag the slider. Oryn saves the value when you release it. The default is 33%. |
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

Drag a tool's top strip to move it. Drag the edges of Quick Look or Compare
to resize the window. Both also support maximizing.

## Update or remove Oryn

Quit Oryn from the tray before you install a new version or remove the app.
To uninstall it, open Windows **Settings > Apps > Installed apps**, find
**Oryn**, and select **Uninstall**. Windows keeps your
[saved settings and personal data](privacy.md).

[Back to the Oryn manual](../README.md)
