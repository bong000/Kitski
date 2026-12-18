# Set up Oryn

[Oryn manual](../README.md) · [Keyboard shortcuts](#configure-global-shortcuts) · [Appearance](#change-the-appearance)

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

To run a portable build instead, open `Oryn.exe` in the build folder. Keep
the executables, libraries, `ocr`, and `licenses` together. Don't run the
installed copy and portable copy at the same time.

## Add or remove components

Right-click the tray icon and select **Settings > Languages and components**.
Turn each component on to download it or off to remove it, then select **Apply**.
Setup shows download sizes, not the final space on disk.

| Tab | What to select |
| --- | --- |
| **Recognition** | English optical character recognition (OCR) is included. Add Arabic, Latin scripts, Cyrillic, Greek, Devanagari, or Korean to read images in those scripts. |
| **Translation** | Add each direction you use. For example, English to Spanish and Spanish to English are separate downloads. |
| **General** | Add FFmpeg for recording and media conversion, offline transcription for speech, or automatic startup. |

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
  for the current selection. It doesn't index your files or save search history.
- Use **Up**, **Down**, **Tab**, **Shift+Tab**, or the scroll wheel to
  move through results. Press **Enter** to run a command.
- Press **Backspace** to edit, **Ctrl+Backspace** to clear the query, or
  **Esc** to return to the ring. In a submenu, select the center to go back.
- With files selected, press **Space** on the ring to preview the selection.

**Tools** includes Smart Paste, Quick Look, Convert, Timer, Pick colour,
Compress, Crop, and Sign. If an action already appears on the parent ring, Oryn
omits it from the submenu. Search still finds it.

## Customize the home ring

1. In the tray menu, select **Settings > Customize home ring**.
2. Select a slot, then select a tool under **Everyday** or **More tools**.
3. To swap two tools, drag one onto the other. Selecting an already assigned
   tool also swaps the slots. Select **Reset** to restore the eight defaults.

Changes save immediately. They affect the home and browser rings, not the
actions for a file selection. Search always stays in the center.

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
| Material | Choose Smoked glass (default), Bubble, Frosted glass, Acrylic, or Solid. Bubble bends background colors around the edge and catches light when you hover over a tool. The blur stays live, but Oryn samples the desktop only once per opening for the edge effect. |
| Transparency | Drag the slider. Oryn saves the value when you release it. The default is 33%. |
| Accent | Select a preset or the rainbow swatch. Use the spectrum and brightness control or enter six hexadecimal digits, such as `#4CA6FF`. Press **Enter** to save or **Esc** to cancel. |
| Adaptive contrast | Limits transparency evenly across the ring and adjusts the accent for readability. |
| Follow system appearance | Uses the Windows light or dark app theme. |
| Reduce transparency | Removes transparency and blur without changing the selected material. |
| Highlight background | Show a rounded background behind the hovered ring item. By default, only the icon and label change color. Windows High Contrast uses an outline. |

The ring, Search, Timer, and Audio mixer use the selected material. Search keeps
the live blur as the ring changes shape. Larger panels, menus, and notices use
a stronger tint so you can read text over busy backgrounds. Capture applies
the theme to the toolbar, not to the screenshot.

Notes keeps a solid writing surface. Music uses colors from the album cover.
Document pages, signature canvases, and media previews keep their own colors.
Windows contrast and transparency settings take priority.

Drag a tool's top strip to move it. Drag the edges of Quick Look or Compare
to resize the window. Both also support maximizing.

## Update or remove Oryn

Quit Oryn from the tray before you install a new version or remove the app.
To uninstall it, open Windows **Settings > Apps > Installed apps**, find
**Oryn**, and select **Uninstall**. Uninstalling doesn't delete your
[saved settings and personal data](privacy.md).
