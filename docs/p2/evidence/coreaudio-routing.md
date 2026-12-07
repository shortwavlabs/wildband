RT-13 (docs/p2/ROUTING.md, A24): RP-16's CoreAudio sweep with LP-14's rows and DP-8's row, from the sealed candidate's own app
(auditions/p2-routing, COMMIT e9fa44c; its SHA256SUMS verified before and after): WILDBAND.app --measure=<file> --receive, muted by
--measure, on the MiniFuse 1, the radio live, 2026-12-07T01:11:28Z to 01:30:50Z. The screen was locked. This session ran three
short commands in the sweep's first 21 seconds (01:11:31Z to 01:11:48Z: reading PR #52's text and editing a text file) and
none after; other activity on the machine was not observed. (Corrected 2026-12-07: this header first said that no other
work of this session ran during the sweep.) The app's output follows, unchanged.

Device: MiniFuse 1, Mac OSX 26.6.2, Mac17,6, 2026-12-06T19:11:29.838-06:00

| model | DISSOLVE | ROOM | rate | buffer (asked/got) | period ms | callbacks | mean us | p99.9 us | max us | max % of period | late callbacks | max host-time gap ms | radio underruns | reconnects | engine faults | radio LIVE % of window | mean radio level 0..1 | MIC on % of window | mean MIC level 0..1 | KORUPT | LOOP playing % of window | patch |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| sympathetic strings | off | off | 44100 (44100) | 32 / 32 | 0.726 | 27593 | 23.3 | 35 | 45 | 6.2 | 0 | 0.73 | 0 | 0 | 0 | 100 | 0.72 | 0 | 0.00 | off | 0 | as set |
| sympathetic strings | off | off | 44100 (44100) | 64 / 64 | 1.451 | 13790 | 46.2 | 60 | 62 | 4.2 | 0 | 1.45 | 0 | 0 | 0 | 100 | 0.71 | 0 | 0.00 | off | 0 | as set |
| sympathetic strings | off | off | 44100 (44100) | 128 / 128 | 2.902 | 6898 | 71.2 | 90 | 99 | 3.4 | 0 | 2.91 | 0 | 0 | 0 | 100 | 0.72 | 0 | 0.00 | off | 0 | as set |
| sympathetic strings | off | off | 44100 (44100) | 512 / 512 | 11.610 | 1723 | 456.5 | 545 | 545 | 4.7 | 0 | 11.61 | 0 | 0 | 0 | 100 | 0.72 | 0 | 0.00 | off | 0 | as set |
| sympathetic strings | off | off | 48000 (48000) | 32 / 32 | 0.667 | 30024 | 20.3 | 35 | 32 | 4.8 | 0 | 0.69 | 0 | 0 | 0 | 100 | 0.72 | 0 | 0.00 | off | 0 | as set |
| sympathetic strings | off | off | 48000 (48000) | 64 / 64 | 1.333 | 15011 | 39.1 | 50 | 55 | 4.2 | 0 | 1.35 | 0 | 0 | 0 | 100 | 0.72 | 0 | 0.00 | off | 0 | as set |
| sympathetic strings | off | off | 48000 (48000) | 128 / 128 | 2.667 | 7501 | 65.0 | 85 | 87 | 3.3 | 0 | 2.69 | 0 | 0 | 0 | 100 | 0.72 | 0 | 0.00 | off | 0 | as set |
| sympathetic strings | off | off | 48000 (48000) | 512 / 512 | 10.667 | 1875 | 343.0 | 400 | 408 | 3.8 | 0 | 10.69 | 0 | 0 | 0 | 100 | 0.69 | 0 | 0.00 | off | 0 | as set |
| sympathetic strings | off | off | 96000 (96000) | 32 / 32 | 0.333 | 60080 | 8.5 | 15 | 25 | 7.4 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.72 | 0 | 0.00 | off | 0 | as set |
| sympathetic strings | off | off | 96000 (96000) | 64 / 64 | 0.667 | 30014 | 29.5 | 50 | 50 | 7.5 | 0 | 0.67 | 0 | 0 | 0 | 100 | 0.73 | 0 | 0.00 | off | 0 | as set |
| sympathetic strings | off | off | 96000 (96000) | 128 / 128 | 1.333 | 15005 | 61.8 | 85 | 84 | 6.3 | 0 | 1.34 | 0 | 0 | 0 | 100 | 0.72 | 0 | 0.00 | off | 0 | as set |
| sympathetic strings | off | off | 96000 (96000) | 512 / 512 | 5.333 | 3754 | 195.2 | 215 | 221 | 4.1 | 0 | 5.34 | 0 | 0 | 0 | 100 | 0.71 | 0 | 0.00 | off | 0 | as set |
| modal | off | off | 48000 (48000) | 32 / 32 | 0.667 | 30045 | 17.4 | 30 | 31 | 4.6 | 0 | 0.69 | 0 | 0 | 0 | 100 | 0.71 | 0 | 0.00 | off | 0 | as set |
| modal | half before, half after | off | 48000 (48000) | 32 / 32 | 0.667 | 30018 | 20.2 | 35 | 34 | 5.2 | 0 | 0.69 | 0 | 0 | 0 | 100 | 0.71 | 0 | 0.00 | off | 0 | as set |
| sympathetic strings | off | off | 48000 (48000) | 32 / 32 | 0.667 | 30045 | 19.2 | 35 | 36 | 5.4 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.71 | 0 | 0.00 | off | 0 | as set |
| sympathetic strings | half before, half after | off | 48000 (48000) | 32 / 32 | 0.667 | 30039 | 20.8 | 35 | 38 | 5.7 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.73 | 0 | 0.00 | off | 0 | as set |
| inharmonic string | off | off | 48000 (48000) | 32 / 32 | 0.667 | 30025 | 16.8 | 35 | 37 | 5.5 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.71 | 0 | 0.00 | off | 0 | as set |
| inharmonic string | half before, half after | off | 48000 (48000) | 32 / 32 | 0.667 | 30048 | 18.5 | 30 | 31 | 4.6 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.63 | 0 | 0.00 | off | 0 | as set |
| switched every second | off | off | 48000 (48000) | 32 / 32 | 0.667 | 30000 | 21.2 | 40 | 38 | 5.8 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.69 | 0 | 0.00 | off | 0 | as set |
| switched every second | half before, half after | off | 48000 (48000) | 32 / 32 | 0.667 | 30043 | 23.1 | 40 | 44 | 6.7 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.79 | 0 | 0.00 | off | 0 | as set |
| modal | half before, half after | on, its heaviest (defaults) | 48000 (48000) | 32 / 32 | 0.667 | 30051 | 27.3 | 50 | 50 | 7.5 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.79 | 0 | 0.00 | off | 0 | as set |
| sympathetic strings | half before, half after | on, its heaviest (defaults) | 48000 (48000) | 32 / 32 | 0.667 | 30012 | 27.7 | 50 | 54 | 8.1 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.77 | 0 | 0.00 | off | 0 | as set |
| inharmonic string | half before, half after | on, its heaviest (defaults) | 48000 (48000) | 32 / 32 | 0.667 | 29999 | 26.4 | 50 | 55 | 8.3 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.78 | 0 | 0.00 | off | 0 | as set |
| switched every second | half before, half after | on, its heaviest (defaults) | 48000 (48000) | 32 / 32 | 0.667 | 30016 | 29.3 | 50 | 54 | 8.0 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.79 | 0 | 0.00 | off | 0 | as set |
| modal | half before, half after | off | 48000 (48000) | 32 / 32 | 0.667 | 30021 | 25.4 | 45 | 46 | 6.9 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.77 | 0 | 0.00 | off | 100 | as set |
| sympathetic strings | half before, half after | off | 48000 (48000) | 32 / 32 | 0.667 | 30011 | 26.2 | 45 | 54 | 8.1 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.79 | 0 | 0.00 | off | 100 | as set |
| inharmonic string | half before, half after | off | 48000 (48000) | 32 / 32 | 0.667 | 30048 | 24.6 | 45 | 50 | 7.5 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.74 | 0 | 0.00 | off | 100 | as set |
| switched every second | half before, half after | on, its heaviest (defaults) | 48000 (48000) | 32 / 32 | 0.667 | 30015 | 38.6 | 70 | 74 | 11.0 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.77 | 0 | 0.00 | on | 100 | as set |
| switched every second | half before, half after | on, its heaviest (defaults) | 48000 (48000) | 32 / 32 | 0.667 | 30022 | 37.6 | 65 | 69 | 10.4 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.63 | 0 | 0.00 | on | 100 | DP-8 |
| modal | off | off | 96000 (96000) | 32 / 32 | 0.333 | 60076 | 8.2 | 15 | 24 | 7.1 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.63 | 0 | 0.00 | off | 0 | as set |
| modal | half before, half after | off | 96000 (96000) | 32 / 32 | 0.333 | 60093 | 9.6 | 15 | 27 | 8.2 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.76 | 0 | 0.00 | off | 0 | as set |
| sympathetic strings | off | off | 96000 (96000) | 32 / 32 | 0.333 | 60033 | 8.8 | 15 | 24 | 7.3 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.75 | 0 | 0.00 | off | 0 | as set |
| sympathetic strings | half before, half after | off | 96000 (96000) | 32 / 32 | 0.333 | 60030 | 9.9 | 15 | 28 | 8.5 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.75 | 0 | 0.00 | off | 0 | as set |
| inharmonic string | off | off | 96000 (96000) | 32 / 32 | 0.333 | 60099 | 8.1 | 15 | 28 | 8.5 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.73 | 0 | 0.00 | off | 0 | as set |
| inharmonic string | half before, half after | off | 96000 (96000) | 32 / 32 | 0.333 | 60109 | 9.2 | 15 | 25 | 7.6 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.73 | 0 | 0.00 | off | 0 | as set |
| switched every second | off | off | 96000 (96000) | 32 / 32 | 0.333 | 60056 | 9.3 | 15 | 28 | 8.5 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.67 | 0 | 0.00 | off | 0 | as set |
| switched every second | half before, half after | off | 96000 (96000) | 32 / 32 | 0.333 | 60046 | 10.8 | 20 | 32 | 9.5 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.74 | 0 | 0.00 | off | 0 | as set |
| modal | half before, half after | on, its heaviest (defaults) | 96000 (96000) | 32 / 32 | 0.333 | 60037 | 15.9 | 25 | 42 | 12.5 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.76 | 0 | 0.00 | off | 0 | as set |
| sympathetic strings | half before, half after | on, its heaviest (defaults) | 96000 (96000) | 32 / 32 | 0.333 | 60085 | 15.7 | 25 | 28 | 8.4 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.75 | 0 | 0.00 | off | 0 | as set |
| inharmonic string | half before, half after | on, its heaviest (defaults) | 96000 (96000) | 32 / 32 | 0.333 | 60082 | 15.0 | 20 | 27 | 8.2 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.67 | 0 | 0.00 | off | 0 | as set |
| switched every second | half before, half after | on, its heaviest (defaults) | 96000 (96000) | 32 / 32 | 0.333 | 60105 | 16.3 | 25 | 25 | 7.6 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.72 | 0 | 0.00 | off | 0 | as set |
| modal | half before, half after | off | 96000 (96000) | 32 / 32 | 0.333 | 60055 | 13.1 | 20 | 27 | 8.0 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.71 | 0 | 0.00 | off | 100 | as set |
| sympathetic strings | half before, half after | off | 96000 (96000) | 32 / 32 | 0.333 | 60014 | 13.3 | 20 | 36 | 10.7 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.68 | 0 | 0.00 | off | 100 | as set |
| inharmonic string | half before, half after | off | 96000 (96000) | 32 / 32 | 0.333 | 60001 | 12.8 | 20 | 36 | 10.7 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.84 | 0 | 0.00 | off | 100 | as set |
| switched every second | half before, half after | on, its heaviest (defaults) | 96000 (96000) | 32 / 32 | 0.333 | 60057 | 25.3 | 35 | 34 | 10.1 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.86 | 0 | 0.00 | on | 100 | as set |
| switched every second | half before, half after | on, its heaviest (defaults) | 96000 (96000) | 32 / 32 | 0.333 | 59999 | 24.9 | 35 | 41 | 12.2 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.84 | 0 | 0.00 | on | 100 | DP-8 |

Positive control (one callback deliberately held for three buffer periods at the last setting): late callbacks counted = 1, max host-time gap 1.42 ms. The late-callback counter responds to an overrun.
