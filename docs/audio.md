# Control music and audio

[Oryn manual](../README.md) · [Record system audio](screen.md#record-a-video)

## Open the music player

Start playback in a media app, then search for **Music player** or select
**Tools > Music player** in the tray. Oryn controls the media session that
Windows exposes. The source app determines which controls and cover art are
available. You don't need to sign in to Spotify through Oryn.

| Task | Action |
| --- | --- |
| Preview the current track | Hover over the edge tab to see the title. |
| Show playback controls | Select the tab at the screen edge. Use previous, play or pause, and next to control the track. |
| Seek in the track | Select a position on the progress bar if the source supports seeking. |
| Keep the player open | Select the pin. Use the collapse control to return to the edge without waiting. |
| Move the player | Drag the tab or record to either edge of any monitor. It lands collapsed. |
| Adjust master volume | Scroll over the Music tab. |
| Open the mixer | Select the record or preview artwork, or right-click the Music tab. |
| Close the player | Select **X**. Oryn stops monitoring the session, but the source app keeps playing. |

### Change playback preferences

Hold **Shift** and right-click the player or its tab.

| Setting | Behavior |
| --- | --- |
| **Start Music with Oryn** | Opens the collapsed player when Oryn starts. It doesn't launch Spotify, start playback, or change Windows startup settings. Off on a new profile. |
| **Prefer Spotify** | Uses the Spotify desktop session when available. Otherwise, Oryn uses the current Windows session. |
| **Expand on song change** | Shows a brief preview of each new track. Leave it off to keep the tab collapsed. |
| **Hide during full screen** | Hides the player when a full-screen app covers its monitor. Playback continues. Oryn pauses the visualizer and track checks until the app leaves full screen. On by default. |
| **Audio-reactive bars** | Uses audio from the default multimedia output to animate five frequency bands. Turn it off for a decorative animation. |

The record spins during playback. When a track changes, the player uses the
cover colors for its background and controls. Motion follows Windows animation
settings.

The visualizer uses Windows audio loopback, not the microphone. Other apps on
the same output can affect the bars. If Oryn can't access the output, it uses
the decorative animation. Protected audio might not be available. Oryn
doesn't save or transmit the samples.

## Adjust volume for one app

1. Search for **Audio mixer** or select **Tools > Audio mixer** in the tray.
2. Hover over an app icon to see its name and volume. Drag its slider or
   scroll over it. If the list scrolls instead, hold **Ctrl** while scrolling.
3. Select the icon or name to mute or unmute that app.

The top slider controls master volume. Use the output selector to switch
playback devices. Right-click the mixer to display names instead of icons or
open **Music settings**. Oryn stops checking audio sessions when you close
the mixer.
