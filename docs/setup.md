# Set up Oryn

## Install Oryn

1. If Oryn is running, quit it from the tray menu.
2. Run `Oryn-Setup.exe`.
3. Select **Install Oryn** to install the core app. To choose language packs,
   media tools, or keyboard shortcuts first, select **Customize installation**.
   Setup shows the additional download size before you install.
4. Select **Open Oryn**. Right-click its tray icon and select **Open Oryn**
   to show the ring. If you enabled the ring shortcut, you can also press
   the keys shown on the completion screen.

Setup installs Oryn for your account in `%LOCALAPPDATA%\Programs\Oryn` and
adds a Start menu shortcut. To start the app when you sign in to Windows,
select **Customize installation > General > Launch at sign-in** during setup.

For a portable installation, keep the executables, libraries, `ocr`, and
`licenses` together. Quit any running copy of Oryn, then open `Oryn.exe` in
that folder.

## Add or remove components

Right-click the tray icon and select **Settings > Languages and components**.
Turn each component on to download it or off to remove it, then select **Apply**.
Setup lists the download size of each component.

| Tab | What to select |
| --- | --- |
| **Recognition** | English optical character recognition (OCR) is included. Add Arabic, Latin scripts, Cyrillic, Greek, Devanagari, or Korean to read images in those scripts. |
| **Translation** | Add each direction you use. For example, English to Spanish and Spanish to English are separate downloads. |
| **General** | Choose video downloads, FFmpeg media tools, offline transcription, or launch at sign-in. |

Recognition reads characters in an image. Translation changes the language.
For example, to translate an Arabic screenshot into English, install **Arabic**
under **Recognition** and the Arabic-to-English direction under **Translation**.

## Open the ring and search

Click the tray icon or use the ring shortcut. The default home ring starts with
**Notes** at the top. Clockwise, the other slots are **Capture**, **Annotate**,
**Shelf**, **Clipboard**, **Music**, **Translate**, and **Tools**.

- Press **1** through **8** to run a slot, starting at the top. You can also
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

In a browser, use the [browser ring](files.md#save-a-page-or-selection) to save a link, copy a clean URL, save video or audio, or clip text to Notes. To keep your home layout in browsers, turn off **Settings > Browser ring** in the tray menu.

## Customize the home ring

1. In the tray menu, select **Settings > Customize home ring**.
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
**Settings > Alt while dragging** in the tray menu, then hold **Alt** during the drag.

## Change the appearance

Select **Settings > Appearance** or search for `appearance`.

| Setting | Effect |
| --- | --- |
| Material | Choose Smoked glass (default), Bubble, Frosted glass, Acrylic, or Solid. Bubble gently magnifies the background across the ring and catches light as you hover over tools. |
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
