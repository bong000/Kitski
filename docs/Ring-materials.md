# Compare ring materials

## Oryn 0.5.0 on Windows x64

Bubble opened in **140 ms**. Solid used the least memory at **30 MiB**.
[Change the material in Appearance](setup.md#change-the-appearance).

| Material | First frame on first open (ms) | First frame on reopen (ms) | Fully open (ms) | RAM while open (MiB) | RAM after closing (MiB) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Bubble | 13.8 | 15.1 | 139.5 | 34.9 | 34.9 |
| Smoked glass | 8.7 | 5.4 | 134.6 | 31.8 | 31.8 |
| Frosted glass | 7.8 | 6.0 | 134.7 | 32.8 | 32.9 |
| Acrylic | 8.5 | 6.2 | 133.1 | 33.0 | 33.0 |
| Solid | 6.9 | 4.4 | 136.6 | 30.1 | 30.1 |

Timing starts when Kitski receives the open request. The first frame is ready
when Windows synchronizes it. The ring is fully open when the animation ends.

Each style ran in a separate test process at 96 DPI. The first timing column
shows one opening. The other columns show medians for 10 subsequent openings.
RAM includes shared pages in the ring test process, with Music and indexing
inactive. The test sampled RAM again 65 ms after closing the ring.

[Raw samples](Ring-materials.csv) list memory in bytes. Style IDs 0 through 4
correspond to Smoked glass, Bubble, Frosted glass, Acrylic, and Solid.
Trial 0 is the first opening. See also the [previous comparison](Previous-materials.md).

[Back to the Kitski manual](../README.md)
