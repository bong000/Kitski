# Compare ring materials

[Oryn manual](../README.md) · [Change the appearance](setup.md#change-the-appearance) · [All benchmarks](Oryn-Performance.md)

## Oryn 0.2.9 on Windows x64

Each material ran in a separate test process at 96 DPI with empty clipboard
history. The first opening is listed separately. The other columns show
medians for the next 10 openings. Times are in milliseconds.

| Material | First sync | Repeat sync | Animation finished | Open RAM (MiB) | Hidden RAM (MiB) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Smoked glass | 11.3 | 9.6 | 135.0 | 32.7 | 32.7 |
| Bubble | 22.6 | 20.2 | 145.8 | 35.4 | 35.3 |
| Frosted glass | 10.5 | 8.3 | 134.5 | 33.6 | 33.6 |
| Acrylic | 13.5 | 8.2 | 134.4 | 33.5 | 33.5 |
| Solid | 11.5 | 5.0 | 133.6 | 30.0 | 29.9 |

Sync measures the interval from the open request until Windows synchronizes
the first submitted frame. It excludes hardware input, startup, and physical
display latency. Animation time starts at the same request.

RAM includes shared pages for the whole test process. It isn't additional
memory above the normal tray. The hidden sample follows dismissal by 65 ms.

[Raw samples](Ring-materials.csv) list memory in bytes. Styles 0 through 4
follow table order. Trial 0 is the first opening. See also the [previous comparison](Previous-materials.md).
