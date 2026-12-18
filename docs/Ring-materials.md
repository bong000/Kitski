# Compare ring materials

[Oryn manual](../README.md) · [Change the appearance](setup.md#change-the-appearance) · [All benchmarks](Oryn-Performance.md)

## Oryn 0.2.9 on Windows x64

The ring opened in **134 to 146 ms** across all five materials.
Solid used the least RAM at **30 MiB**.

| Material | First frame on first open (ms) | First frame on reopen (ms) | Fully open (ms) | RAM while open (MiB) | RAM after closing (MiB) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Smoked glass | 11.3 | 9.6 | 135.0 | 32.7 | 32.7 |
| Bubble | 22.6 | 20.2 | 145.8 | 35.4 | 35.3 |
| Frosted glass | 10.5 | 8.3 | 134.5 | 33.6 | 33.6 |
| Acrylic | 13.5 | 8.2 | 134.4 | 33.5 | 33.5 |
| Solid | 11.5 | 5.0 | 133.6 | 30.0 | 29.9 |

Timing starts when Oryn receives the open request. The first frame is ready
when Windows synchronizes it. The ring is fully open when the animation ends.

Each test started a fresh process at 96 DPI with empty clipboard history.
After the initial frame measurement, the table shows medians for 10 openings.
RAM covers the entire process, including shared pages. The test sampled RAM
again 65 ms after closing the ring.

[Raw samples](Ring-materials.csv) list memory in bytes. Styles 0 through 4
follow table order. Trial 0 is the first opening. See also the [previous comparison](Previous-materials.md).
