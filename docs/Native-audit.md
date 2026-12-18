# Native code review for Oryn 0.2.7

This review covers the tray, tool handoff, edge tabs, mixer, local data,
and installer. It combines a source review with targeted Windows tests.
It is not a penetration test or a certification of third-party libraries.

## Findings and fixes

| Priority | Finding | Change |
| --- | --- | --- |
| High | Setup could follow a linked folder while updating or removing files. Checking a relative filename alone didn't protect the destination. | Check the destination and each path component before changing files. Reject linked paths, ambiguous names, and invalid manifest entries. Limit the uninstall manifest to 1 MiB. |
| High | If a mixer resize failed, layout could destroy the panel before the click handler finished using it. | Return immediately after layout. Refresh icons if an app changes without changing the number of rows. |
| Medium | A pending tool request could outlive the helper that was supposed to receive it. | Check the running child and destination process before delivery. Reject malformed packets, clear failed requests, and close process handles on exit. |
| Medium | Temporary copies of decrypted notes, signatures, and clipboard favorites could remain in freed memory. | Clear temporary buffers on scope exit. Validate favorites and bound text reads before allocating. This does not erase content still in use. |
| Medium | A saved fraction of screen height didn't identify a monitor or preserve an exact pixel. | Save each tab's display identifier, edge, offset, and available height. Resolve the monitor on restore. Keep the saved location if the display is missing. |

## Performance

- Clipboard thumbnails render from the image stream. This removes one
  full-size 32-bit canvas, or 31.6 MiB for a 3840 × 2160 image. This is
  the size of the avoided allocation, not a reduction in idle RAM.
  In a local test with a solid-color 4K PNG, the test process peaked at
  77.0 MiB before and 45.3 MiB after. Average preview time fell from
  68.7 ms to 43.8 ms. Each path ran twice in fresh processes with five
  previews per run. Real screenshots vary in complexity.
- Music skips an unused 192 × 192 bitmap and defers album processing while
  only the waveform is visible. It skips presenting unchanged waveform frames.
- Position storage adds no background polling. Oryn updates it on first
  placement and on drop, not during pointer movement.

## Verification

The home settings test writes and reads all three locations in separate
processes. It also checks a shifted desktop, a shorter work area, an unknown
display ID, and an invalid offset. The unknown ID simulates a missing monitor;
it doesn't test a physical unplug. The installer fixture checks path rejection
and runs install, upgrade, and uninstall in a temporary profile.

## Remaining limits

- Path checks don't prevent a concurrent process from replacing a directory
  between validation and use. Keep setup per-user and unelevated.
- Window and process checks help avoid stale requests. They don't authenticate
  other software running as the same user.
- The installer is unsigned. Signing and a separate dependency review remain
  release tasks. This review didn't test every codec or external helper.
- Before changing polling intervals, measure the effect on full-screen
  detection and media responsiveness. A lower polling rate can delay both.
