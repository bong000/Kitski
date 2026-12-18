# Understand data storage

[Oryn manual](../README.md) · [Clipboard controls](clipboard.md) · [Install components](setup.md)

## What stays on your computer

| Data | Where it goes | How to remove it |
| --- | --- | --- |
| Recent clipboard history | Memory only, while Oryn runs. History starts on. | Clear history in the tray or quit Oryn. This doesn't clear the Windows clipboard. |
| Starred clipboard items | `%LOCALAPPDATA%\Oryn\favourites.dat` | Unstar individual items. Clearing recent history doesn't remove them. |
| Settings and note text | `HKEY_CURRENT_USER\Software\Oryn` and its `Notes` subkey | Delete notes in Notes. Uninstalling keeps personal settings. |
| Voice clips | `%LOCALAPPDATA%\Oryn\Voice` | Remove a clip from its note or delete the note. |
| Saved signature | `%LOCALAPPDATA%\Oryn\signature.dat` | Use the trash icon on the signature pad. Clearing the drawing doesn't delete the saved version. |
| Shelf | File paths in `%LOCALAPPDATA%\Oryn\shelf.txt` | Remove rows or clear the shelf. The originals remain on disk. |
| Temporary shelf | Temporary references and imported files | Close the shelf. Save clipboard imports elsewhere first. |
| Recordings and exports | Screen recordings go to **Videos > Oryn**. File conversions normally save copies beside the originals. | Delete the output files in File Explorer. |

Oryn uses Windows Data Protection API (DPAPI) for note text, saved signatures,
favorites, and voice data. It encrypts recordings in chunks and upgrades
legacy Oryn PCM recordings when you access them. Transcription uses a temporary
decrypted stream that Windows deletes when the last handle closes.

This protection doesn't isolate data from every process running as your
Windows account. A signature copied to the clipboard is independent of the
saved version. Oryn marks it for exclusion from history, but other apps can
still access the current clipboard.

Oryn respects clipboard exclusion markers. Not every app marks sensitive
content. Pause history before copying secrets. **Auto-clean links** is
separate from history. Turn it off as well if a URL must remain unchanged.

## When Oryn uses the network

- **Component downloads:** Setup downloads optional packs over HTTPS and
  verifies each download against its expected SHA-256 digest.
- **Translation:** Installed models process text locally. If you explicitly
  choose a target in Google Translate, Oryn sends the text to Google in your
  browser. The URL can appear in browser history. There is no automatic
  online fallback.
- **Other apps:** Oryn uses the local Windows media session for playback.
  Your media provider, browser, and desktop Office apps have their own network
  and privacy settings.

OCR, background removal, speech transcription, command search, and link
cleaning run locally. With Bubble selected, Oryn samples the area behind
the ring, Timer, or Audio mixer once when it opens. Search reuses the ring's
filtered colors. Oryn discards the samples when you close the surface and
doesn't save them to disk.

## Upgrade from Orbit

On the first upgraded launch, Oryn copies missing preferences and notes from
`HKEY_CURRENT_USER\Software\Orbit` and missing favorites, signature, and shelf
files from `%LOCALAPPDATA%\Orbit`. It keeps the original data and doesn't
replace existing Oryn settings.
