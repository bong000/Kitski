# Use desktop tools

## Use edge tabs

Drag Timer, Music, or Notes to pick it up as a floating disc. Drop it near
another tab on the same edge to line them up. After you drop a tab, it stays collapsed until you move the pointer
away and hover again. Hover to see the remaining time, track title, or note title.
Select the tab to open the tool.

Kitski remembers the monitor, edge, and position of each tab separately.
If the available height changes, Kitski adjusts the position proportionally.
If a monitor is disconnected, Kitski uses another display without replacing
the saved location. Drag the tab to save a new location.

## Take notes

Open **Notes** at the top of the default ring, search for `notes`, or select
**Settings > Features > Notes > Open Notes**. Start typing. Kitski saves your changes locally
and uses the first nonblank line as the tab title.

| Task | Action |
| --- | --- |
| Create a tab | Select **+** or press **Ctrl+N** or **Ctrl+T**. |
| Rename a note | Click the title or the active tab, or press **F2**. Press **Enter** to save or **Esc** to cancel. Clear the title to use the first line again. |
| Switch tabs | Select a title, scroll over the tabs, or press **Ctrl+Tab** or **Ctrl+Shift+Tab**. **Ctrl+Page Down** and **Ctrl+Page Up** also work. |
| Save immediately | Press **Ctrl+S**. If Kitski reports **Not saved**, keep the note open and copy your text elsewhere before troubleshooting. |
| Dock Notes | Select the minus button or press **Esc**. Hover over the edge tab to preview the title. Select it to edit. |
| Keep Notes visible | Right-click the title bar and select **Always on top**. |
| Move the tab | Drag it to the left or right edge of the screen. Kitski restores the docked tab at startup. |
| Hide Notes | Close the editor, or right-click the tab and select **Hide pill**. Your notes remain saved. |
| Delete a note | Select the trash icon and confirm. Deleting a note also deletes its recording. |

## Record a voice note

1. Open a note and select the microphone.
2. Select **Stop** to attach the recording. Switching tabs or docking also
   stops recording. Each note holds one clip of up to two hours.
3. Select **Play** to listen. Select a position on the waveform to seek.
4. To append text to the note, select **Transcribe**. Install
   [offline transcription](setup.md#add-or-remove-components) first.
   Wait for the result or cancel before switching notes.

To remove the clip but keep the text, select the **X** beside the waveform
and confirm. To keep an existing clip and record another, create a new note.

## Set a timer

Type `timer 5m` or `remind me in 20 minutes to stretch` in Search and press
**Enter**. Kitski starts the countdown at the edge of the screen.

To set a duration in the timer window:

1. Open **Tools > Timer** or search for `timer`.
2. Select hours, minutes, or seconds. Type two digits, scroll, or use the arrow
   keys to adjust the selected value.
3. Press **Space** or **Enter** to start, pause, or resume. Press **R** to reset
   the timer to its starting duration.

Switching away from a running timer docks it. To keep it visible, right-click
the timer and select **Always on top**. To dock it manually, select
the minimize icon or press **Esc**. The small clock shows progress around its
rim. Hover to see the remaining time. Drag the clock to either edge.

Select the clock to reopen the timer. Right-click for start, pause, resume,
restart, or hide options, depending on its state. The close icon stops the countdown. Quitting Kitski stops the timer and saves
its duration and position.

## Set an alarm

Search for `wake me up at 8am`, `alarm 7:30 tomorrow`, or
`alarm 9am weekdays for Standup` and press **Enter**. To set an alarm
manually, open **Timer**, select **Alarm**, and set the hour and minute
in 24-hour time. Select the check mark to start.

Select the sliders beside **Alarm** to change the sound, type a label,
or choose **Once**, **Daily**, or **Weekdays**. Select the check mark
to return to the clock. You can also change sound and label in timer mode.

Hover over the bell to see the alarm time and label. When the pill
expands, select the snooze icon for five more minutes or the check mark
to dismiss. Dismissing a repeating alarm schedules the next occurrence.

Kitski supports one active timer or alarm at a time. It restores scheduled
alarms on startup. Keep Kitski running and your PC awake for an on-time alert.

## Keep the display awake

Search for **Stay awake**.
Kitski asks Windows to keep the display and computer awake during inactivity.
Search for **Allow sleep**, toggle the tray option again, or quit Kitski to
return to normal power settings.

## See through a window with Peek

Peek makes the active window transparent.
[Enable the Peek shortcut](setup.md#configure-global-shortcuts) before you use it.

1. Focus the window you want to see through.
2. Press **Alt+Q**. After Peek starts, you can release **Alt** and keep holding
   **Q**. Scroll to adjust opacity.
3. To see through the next window at the center, hold **Shift** and scroll down.
   Scroll up to restore it. If your shortcut uses **Shift**, use **Ctrl** instead.
4. Release **Q** to restore the windows.

For hands-free use, enable **Pin Peek** and use **Ctrl+Alt+O** to toggle it.
If a window stays faded, select **Restore Peek** in the tray menu. Protected
windows and some windows with custom rendering might not support Peek.

[Back to the Kitski manual](../README.md)
