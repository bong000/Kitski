# Understand data storage

## What stays on your computer

| Data | Where it goes | How to remove it |
| --- | --- | --- |
| Recent clipboard history | In memory while Kitski runs. Enabled by default. | Clear history in the tray or quit Kitski. The current item stays on the Windows clipboard. |
| Starred clipboard items | `%LOCALAPPDATA%\Oryn\favourites.dat` | Unstar individual items. |
| Settings and note text | `HKEY_CURRENT_USER\Software\Oryn` and its `Notes` subkey | Delete notes in Notes. Uninstalling keeps personal settings. |
| Voice clips | `%LOCALAPPDATA%\Oryn\Voice` | Remove a clip from its note or delete the note. |
| Saved signature | `%LOCALAPPDATA%\Oryn\signature.dat` | Use the trash icon on the signature pad. |
| Shelf | File paths in `%LOCALAPPDATA%\Oryn\shelf.txt` | Remove rows or clear the shelf. The originals remain on disk. |
| Saved links | Page titles and full URLs protected by Windows for your account in `%LOCALAPPDATA%\Oryn\shelf-links.dat` | Remove links or clear the shelf. |
| Temporary shelf | Temporary references and imported files | Close the shelf. Save clipboard imports elsewhere first. |
| Shelf collections | Windows protects saved groups of file paths and links for your account in `%LOCALAPPDATA%\Oryn\shelf-collections.dat`. | Select the collection in Shelf and choose **Delete collection**. |
| Workflows, snippets, and quicklinks | Names and Windows-protected action data in `HKEY_CURRENT_USER\Software\Oryn\Actions`. Names are readable for search. | Select **Workflows > Saved actions**, choose an item, and select **Remove from search**. |
| Recordings and exports | Screen recordings go to **Videos > Oryn**. File conversions normally save copies beside the originals. | Delete the output files in File Explorer. |

Kitski uses Windows Data Protection API (DPAPI) for note text, saved signatures,
favorites, and voice data. It encrypts recordings in chunks and upgrades
legacy Oryn PCM recordings when you access them. Transcription uses a temporary
decrypted stream that Windows deletes when the last handle closes.

Apps running under your Windows account can access data protected by that
account. When you copy a signature, Kitski marks it for exclusion from clipboard
history. Other apps can read it from the clipboard.

Kitski skips clipboard items marked as sensitive. Pause history before copying
secrets from apps that omit this marker. To preserve exact URLs, turn off
**Auto-clean links**.

Browser actions read the current page address, title, or selected text when you choose an action. Shelf previews use saved information and make no network requests.

## App and file search

Kitski reads app names from Windows. Kitski Index stores file and folder
names, paths, sizes, creation and modification times, directory identifiers and journal positions in
`%LOCALAPPDATA%\Oryn\Index`. It skips file contents. Old names can remain
in the snapshot until the next rebuild. To remove the snapshots, select
**Personal folders** in **Settings > Features > Search > Search source**,
quit Kitski, and delete the Index folder.

On a new install, setup selects **Everything** if it is running. You can change
the selection before installing. In this mode, Kitski sends file search terms to the running
Everything process on your PC. Everything maintains its own index.
**Personal folders** keeps names in memory and releases them about two
minutes after you close Search.

**Remember files** is off by default. When enabled, Kitski stores up to 32
paths with a time and action for files opened from Search, saved screenshots,
recordings, and conversion outputs. Windows protects this list with DPAPI
under your user account. Turn the option off to delete the list.

Ranking stores up to 128 app and action identifiers with usage counts in
the registry. It excludes queries and file paths. To clear the counts,
select **Settings > Features > Search > Reset ranking**.

## When Kitski uses the network

- **Update checks:** Kitski requests the latest release header from GitHub once a day. If the release address changes, Kitski requests release metadata using the repository ID. You can turn off automatic checks in **Settings > About**.
- **Video downloads:** Once you confirm the link and destination, yt-dlp contacts the video site and its media hosts.
- **Component downloads:** Setup downloads optional packs over HTTPS and
  verifies each download against its expected SHA-256 digest.
- **Translation:** Installed models process text locally. If you
  choose a target in Google Translate, Kitski sends the text to Google in your
  browser. The URL can appear in browser history.
- **Other apps:** Kitski uses the local Windows media session for playback.
  Your media provider, browser, and desktop Office apps have their own network
  and privacy settings.

OCR, background removal, speech transcription, command search, and link
cleaning run locally. Bubble samples the background when the ring, Timer, or
Audio mixer opens. Kitski keeps these colors in memory until you close the tool.

## Upgrade from Oryn

Kitski uses the existing Oryn folders and registry keys listed above. Setup replaces the Oryn Start menu shortcut and updates the same entry in Installed apps.

## Upgrade from Orbit

On the first upgraded launch, Kitski copies missing preferences and notes from
`HKEY_CURRENT_USER\Software\Orbit` and missing favorites, signature, and shelf
files from `%LOCALAPPDATA%\Orbit`. Kitski keeps the original data and your existing settings.

[Back to the Kitski manual](../README.md)
