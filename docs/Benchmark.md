# Orbit offline translation benchmark

Windows x64, Intel Core i5-11400F. CPU only, 3 intra-op threads. Quantized MarianMT with ONNX Runtime 1.23.2, extended graph optimizations. These are measurements on short synthetic text, not accuracy scores or guarantees for documents. Fresh-process timings include launch, model loading, translation and exit, but not screenshot OCR; filesystem cache was not flushed.

| Direction | One sentence, fresh process (3 trials) | Median | Six lines, one worker | Peak worker working set |
| --- | --- | --- | --- | --- |
| English to Arabic | 1360, 1354, 1463 ms | 1360 ms | 2188 ms | 358.4 MiB |
| Arabic to English | 1381, 1344, 1358 ms | 1358 ms | 2338 ms | 359.0 MiB |

A second configuration (basic graph optimizations, disabled CPU arena and prepacking) reduced fresh-process medians to 1192 and 1176 ms, but six-line times rose to 2974 and 2998 ms. It saved about 7 MiB at peak. The release keeps extended optimizations for better multi-line performance. All translation model memory is released when the worker exits.

## Phrase review

Numbers and time were retained in these examples. The Arabic phrase about changing an appointment came back as “change my date”, and the greeting was more informal than the original. Check context before pasting.

| Original | Actual output | Inference only |
| --- | --- | --- |
| Hello, how are you? | مرحباً، كيف حالك؟ | 172 ms |
| Please send me the file before the meeting. | رجاءً أرسل لي الملف قبل الاجتماع | 172 ms |
| The train leaves at 6:30 tomorrow morning. | القطار يغادر في السادسة والنصف صباح الغد | 172 ms |
| Your verification code is 482915. | رمز التحقق الخاص بك هو 482915. | 203 ms |
| I need to reschedule my appointment. | أحتاج إلى إعادة جدولة موعدي | 141 ms |
| Do not close this window. | لا تغلق هذه النافذة. | 125 ms |
| مرحبا كيف حالك؟ | Hey, how you doing? | 188 ms |
| من فضلك أرسل لي الملف قبل الاجتماع. | Please send me the file before the meeting. | 203 ms |
| يغادر القطار غدا الساعة السادسة والنصف صباحا. | The train leaves tomorrow at 6:30 a.m. | 250 ms |
| رمز التحقق الخاص بك هو 482915. | Your verification code is 482915. | 187 ms |
| أريد تغيير موعدي. | I want to change my date. | 172 ms |
| لا تغلق هذه النافذة. | Don't close that window. | 172 ms |

Run the included benchmark script from the source root after building and adding both translation packs in release. The Python harness is only for measuring process launches; Orbit runs natively without it.
