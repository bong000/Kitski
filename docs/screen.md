# Capture and annotate your screen

[Oryn manual](../README.md) · [Read text and QR codes](text.md) · [Compress a screenshot](convert.md#compress-a-file-or-screenshot)

Use **Capture** for a still image or recording. Use **Annotate** (Live Ink)
to draw over a presentation or app without editing the underlying document.
Hover over a toolbar icon to see its name.

## Take a screenshot

1. Select **Capture** on the ring or in the tray menu.
2. Drag to select a region, or choose a mode before you select the content.
3. Adjust the selection and add any marks you want.
4. Press **Enter** or **Ctrl+C** to copy, **Ctrl+S** to save a PNG, or **P** to
   keep a reference on the screen. Press **Esc** to cancel.

| Task | Control |
| --- | --- |
| Choose a region, window, display, or all displays | **R**, **W**, **F**, or **A**, respectively |
| Move or resize the selection | Arrow keys to move. **Shift** + arrow keys to resize. |
| Start over | Select **Reselect**. |
| Add an arrow, rectangle, ellipse, pen stroke, highlight, number, or text | Press **1** through **7**, respectively. Select a color and stroke width on the toolbar. |
| Undo or redo | **Ctrl+Z** or **Ctrl+Y** |
| Hide or show the toolbar | **Tab** |
| Copy text, read a QR code, translate, or measure | **O**, **Q**, **T**, or **M** after selecting a region |
| Switch to recording | **V** or the video camera icon |

To share a smaller screenshot without saving it first, copy the selection.
Open **Smart Paste > Compress and paste** in the destination app.

## Pin a reference

Pin a capture, a Quick Look page, an image file, or a clipboard image to keep
it visible while you work. Drag it to move it. Scroll to zoom, or hold **Ctrl**
and scroll to adjust opacity.

Press **C** to copy, **S** to save, or **H** to request exclusion from
compatible capture apps. Right-click to dismiss the reference.

**Important:** Capture exclusion doesn't guarantee privacy. Some apps can
still capture the reference. Protected video and secure desktops might not
appear in screenshots.

## Record a video

[Install FFmpeg](setup.md#add-or-remove-components) before you record.
Keep enough free space on the temporary drive for the video and uncompressed audio.

1. Search for **Quick Record**, or open **Capture** and press **V**.
2. Select a region, window, or display.
3. Choose 30 or 60 frames per second. Turn on the microphone, system audio,
   or both if you need sound. Both inputs start off.
4. Select the red record button. Drag the elapsed time to move the controls.
   Select the pen to annotate live, or **Pause** to suspend recording.
5. Select **Stop** or use your enabled stop shortcut (**Ctrl+Alt+R** by default
   when enabled). Oryn saves an MP4 in the `Oryn` folder under **Videos**.

**Important:** Window mode records a fixed rectangle. If you move the window
or cover it, the recording includes whatever occupies that area. Marks from
the screenshot editor don't carry over into the live recording.

In the review window, play the recording, copy it, save another MP4, or open
its folder. You can also trim, compress, export a GIF, or select
**Transcribe to Notes** with the offline transcription component installed.

Oryn tries hardware encoding with NVENC, Quick Sync, or AMF before it uses
software encoding. Availability depends on your hardware and driver.

## Draw over a presentation

Select **Annotate** on the ring or **Tools > Live Ink** in the tray. You can
also search for an individual mode, such as **Laser pointer** or **Whiteboard**.
Drag the toolbar by its margins. Open **Tools** for additional drawing modes
or **Colour and stroke** to change the appearance of your marks.

| Tool or action | How to use it |
| --- | --- |
| Pen and highlighter | Press **P** to draw or **H** to highlight. |
| Laser pointer | Press **L** to point without leaving a permanent stroke. |
| Arrow and shapes | Press **R** for an arrow or **C** for an ellipse. Use the toolbar for a rectangle. Hold **Shift** to snap arrows or constrain shapes. |
| Number steps | Select the number tool and mark steps in order. |
| Eraser and clear | Press **E** to erase individual marks. Select **Clear** to remove all marks. |
| Spotlight | Press **S** to emphasize one area. Scroll to resize it. |
| Presentation mode | Press **K** to highlight the pointer and show keys while Live Ink has focus. It doesn't display typing from other apps. |
| Freeze and magnifier | Press **D** to freeze or release the screen. Press **M** for a magnified frozen view and scroll to adjust it. |
| Fading ink | Press **F** for marks that disappear automatically. |
| Whiteboard | Press **B** to draw on a blank surface. |
| Undo and redo | Press **Z** or **Y**. |
| Interact with the app underneath | Press **Space** for the cursor. Use the Live Ink shortcut to resume drawing. |
| Keep or end a session | Select **Copy screen** or **Save** to keep the result. Press **Esc** while Live Ink has focus to exit. |

## Measure a region or copy a color

- **Pixel ruler:** Select a region in Capture and press **M**, or search for `ruler`.
  Drag a rectangle to measure its width and height in pixels. Select
  **Copy dimensions** to put the numbers on the clipboard.
- **Pick colour:** Select **Tools > Pick colour**. Move the magnifier over
  a pixel, then click or press **Enter** or **Ctrl+C** to copy its `#RRGGBB`
  value. Press **Esc** to cancel. The magnifier runs separately from Capture.
