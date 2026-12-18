# Navigate the native code

[Build Oryn](../docs/development.md) · [App manual](../README.md)

Start with the entry point for the process you want to change.

| Executable | Entry point | Responsibility |
| --- | --- | --- |
| `Oryn.exe` | [Orbit.cpp](Orbit.cpp) | Owns the tray, shortcut registration, ring, and docked tools. The source filename predates the Oryn name. |
| `Oryn.UI.exe` | [Tools.cpp](Tools.cpp) | Dispatches tool requests, opens editors and previews, and starts isolated Office conversion. |
| `Oryn.OCR.exe` | [OCR.cpp](OCR.cpp) | Runs image recognition and background removal. |
| `Oryn.Translate.exe` | [Translate.cpp](Translate.cpp) | Translates text with installed local models. |
| `Oryn.Packs.exe` and `Oryn-Setup.exe` | [Setup.cpp](Setup.cpp) | Manage optional components and per-user installation. The installer also embeds the core payload. |

## Change a command

1. Check [Protocol.hpp](Protocol.hpp) for the command or message identifier.
   Preserve existing values so the tray and helper agree.
2. Check [Home.hpp](Home.hpp) for the home catalog, [Ring.hpp](Ring.hpp)
   for selection rules, and [Palette.hpp](Palette.hpp) for search terms.
3. Update the relevant dispatcher, [tray menu](TrayMenu.hpp), or
   [shortcut list](ShortcutConfig.hpp). Add a test for the new route.
4. Update the corresponding guide in [docs](../docs).

## Find shared behavior

- [Studio.hpp](Studio.hpp) handles tool windows, layout, input, and scaling.
- [Painter.hpp](Painter.hpp) and [Backdrop.hpp](Backdrop.hpp) handle ring rendering and materials.
- [Engine.hpp](Engine.hpp) and [Documents.hpp](Documents.hpp) implement conversions.
- [AppPaths.hpp](AppPaths.hpp) migrates the user profile. [Process.hpp](Process.hpp) handles child process arguments and inherited streams.
