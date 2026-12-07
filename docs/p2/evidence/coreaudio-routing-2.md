RT-13 (docs/p2/ROUTING.md, A24, A34): RP-16's CoreAudio sweep with LP-14's rows and DP-8's row, from the second sealed
candidate's own app (auditions/p2-routing-2, COMMIT 4c68d34; its SHA256SUMS verified before and after):
WILDBAND.app --measure=<file> --receive, muted by --measure, on the MiniFuse 1, the radio live, 2026-12-07T05:03:17Z to
05:22:39Z. This session ran no other command during the sweep; other activity on the machine was not observed. The app's
output follows, unchanged.

Device: MiniFuse 1, Mac OSX 26.6.2, Mac17,6, 2026-12-06T23:03:18.818-06:00

| model | DISSOLVE | ROOM | rate | buffer (asked/got) | period ms | callbacks | mean us | p99.9 us | max us | max % of period | late callbacks | max host-time gap ms | radio underruns | reconnects | engine faults | radio LIVE % of window | mean radio level 0..1 | MIC on % of window | mean MIC level 0..1 | KORUPT | LOOP playing % of window | patch |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| sympathetic strings | off | off | 44100 (44100) | 32 / 32 | 0.726 | 27595 | 24.0 | 35 | 37 | 5.1 | 0 | 0.73 | 0 | 0 | 0 | 100 | 0.71 | 0 | 0.00 | off | 0 | as set |
| sympathetic strings | off | off | 44100 (44100) | 64 / 64 | 1.451 | 13783 | 46.5 | 60 | 57 | 3.9 | 0 | 1.45 | 0 | 0 | 0 | 100 | 0.72 | 0 | 0.00 | off | 0 | as set |
| sympathetic strings | off | off | 44100 (44100) | 128 / 128 | 2.902 | 6896 | 70.3 | 95 | 98 | 3.4 | 0 | 2.91 | 0 | 0 | 0 | 100 | 0.60 | 0 | 0.00 | off | 0 | as set |
| sympathetic strings | off | off | 44100 (44100) | 512 / 512 | 11.610 | 1723 | 453.3 | 545 | 552 | 4.8 | 0 | 11.61 | 0 | 0 | 0 | 100 | 0.59 | 0 | 0.00 | off | 0 | as set |
| sympathetic strings | off | off | 48000 (48000) | 32 / 32 | 0.667 | 30012 | 20.1 | 35 | 32 | 4.8 | 0 | 0.69 | 0 | 0 | 0 | 100 | 0.62 | 0 | 0.00 | off | 0 | as set |
| sympathetic strings | off | off | 48000 (48000) | 64 / 64 | 1.333 | 15016 | 38.7 | 50 | 54 | 4.0 | 0 | 1.35 | 0 | 0 | 0 | 100 | 0.65 | 0 | 0.00 | off | 0 | as set |
| sympathetic strings | off | off | 48000 (48000) | 128 / 128 | 2.667 | 7510 | 64.4 | 85 | 87 | 3.3 | 0 | 2.69 | 0 | 0 | 0 | 100 | 0.65 | 0 | 0.00 | off | 0 | as set |
| sympathetic strings | off | off | 48000 (48000) | 512 / 512 | 10.667 | 1875 | 345.1 | 410 | 422 | 4.0 | 0 | 10.69 | 0 | 0 | 0 | 100 | 0.74 | 0 | 0.00 | off | 0 | as set |
| sympathetic strings | off | off | 96000 (96000) | 32 / 32 | 0.333 | 60060 | 8.6 | 15 | 24 | 7.3 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.74 | 0 | 0.00 | off | 0 | as set |
| sympathetic strings | off | off | 96000 (96000) | 64 / 64 | 0.667 | 30040 | 29.3 | 50 | 50 | 7.5 | 0 | 0.67 | 0 | 0 | 0 | 100 | 0.71 | 0 | 0.00 | off | 0 | as set |
| sympathetic strings | off | off | 96000 (96000) | 128 / 128 | 1.333 | 15017 | 61.3 | 85 | 82 | 6.2 | 0 | 1.34 | 0 | 0 | 0 | 100 | 0.63 | 0 | 0.00 | off | 0 | as set |
| sympathetic strings | off | off | 96000 (96000) | 512 / 512 | 5.333 | 3752 | 193.3 | 210 | 215 | 4.0 | 0 | 5.34 | 0 | 0 | 0 | 100 | 0.66 | 0 | 0.00 | off | 0 | as set |
| modal | off | off | 48000 (48000) | 32 / 32 | 0.667 | 30057 | 17.2 | 30 | 31 | 4.7 | 0 | 0.69 | 0 | 0 | 0 | 100 | 0.67 | 0 | 0.00 | off | 0 | as set |
| modal | half before, half after | off | 48000 (48000) | 32 / 32 | 0.667 | 30002 | 20.0 | 35 | 35 | 5.2 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.65 | 0 | 0.00 | off | 0 | as set |
| sympathetic strings | off | off | 48000 (48000) | 32 / 32 | 0.667 | 30050 | 18.9 | 35 | 40 | 6.0 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.69 | 0 | 0.00 | off | 0 | as set |
| sympathetic strings | half before, half after | off | 48000 (48000) | 32 / 32 | 0.667 | 30023 | 20.9 | 35 | 36 | 5.4 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.75 | 0 | 0.00 | off | 0 | as set |
| inharmonic string | off | off | 48000 (48000) | 32 / 32 | 0.667 | 30039 | 16.7 | 35 | 34 | 5.1 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.73 | 0 | 0.00 | off | 0 | as set |
| inharmonic string | half before, half after | off | 48000 (48000) | 32 / 32 | 0.667 | 30002 | 18.2 | 30 | 31 | 4.6 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.66 | 0 | 0.00 | off | 0 | as set |
| switched every second | off | off | 48000 (48000) | 32 / 32 | 0.667 | 30047 | 21.1 | 40 | 39 | 5.9 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.67 | 0 | 0.00 | off | 0 | as set |
| switched every second | half before, half after | off | 48000 (48000) | 32 / 32 | 0.667 | 30055 | 23.2 | 40 | 44 | 6.6 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.70 | 0 | 0.00 | off | 0 | as set |
| modal | half before, half after | on, its heaviest (defaults) | 48000 (48000) | 32 / 32 | 0.667 | 30028 | 26.9 | 50 | 49 | 7.4 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.73 | 0 | 0.00 | off | 0 | as set |
| sympathetic strings | half before, half after | on, its heaviest (defaults) | 48000 (48000) | 32 / 32 | 0.667 | 30004 | 27.3 | 50 | 56 | 8.3 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.72 | 0 | 0.00 | off | 0 | as set |
| inharmonic string | half before, half after | on, its heaviest (defaults) | 48000 (48000) | 32 / 32 | 0.667 | 30031 | 26.4 | 50 | 53 | 8.0 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.73 | 0 | 0.00 | off | 0 | as set |
| switched every second | half before, half after | on, its heaviest (defaults) | 48000 (48000) | 32 / 32 | 0.667 | 30009 | 29.4 | 55 | 57 | 8.6 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.73 | 0 | 0.00 | off | 0 | as set |
| modal | half before, half after | off | 48000 (48000) | 32 / 32 | 0.667 | 30037 | 25.8 | 50 | 50 | 7.5 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.71 | 0 | 0.00 | off | 100 | as set |
| sympathetic strings | half before, half after | off | 48000 (48000) | 32 / 32 | 0.667 | 30059 | 25.9 | 45 | 48 | 7.1 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.65 | 0 | 0.00 | off | 100 | as set |
| inharmonic string | half before, half after | off | 48000 (48000) | 32 / 32 | 0.667 | 30042 | 24.7 | 45 | 47 | 7.0 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.67 | 0 | 0.00 | off | 100 | as set |
| switched every second | half before, half after | on, its heaviest (defaults) | 48000 (48000) | 32 / 32 | 0.667 | 30025 | 37.9 | 65 | 74 | 11.0 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.72 | 0 | 0.00 | on | 100 | as set |
| switched every second | half before, half after | on, its heaviest (defaults) | 48000 (48000) | 32 / 32 | 0.667 | 30022 | 38.0 | 65 | 75 | 11.3 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.74 | 0 | 0.00 | on | 100 | DP-8 |
| modal | off | off | 96000 (96000) | 32 / 32 | 0.333 | 60064 | 8.1 | 15 | 23 | 7.0 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.73 | 0 | 0.00 | off | 0 | as set |
| modal | half before, half after | off | 96000 (96000) | 32 / 32 | 0.333 | 60035 | 9.7 | 15 | 27 | 8.1 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.69 | 0 | 0.00 | off | 0 | as set |
| sympathetic strings | off | off | 96000 (96000) | 32 / 32 | 0.333 | 60022 | 8.8 | 15 | 24 | 7.3 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.64 | 0 | 0.00 | off | 0 | as set |
| sympathetic strings | half before, half after | off | 96000 (96000) | 32 / 32 | 0.333 | 60004 | 9.8 | 15 | 28 | 8.5 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.50 | 0 | 0.00 | off | 0 | as set |
| inharmonic string | off | off | 96000 (96000) | 32 / 32 | 0.333 | 60065 | 8.0 | 15 | 27 | 8.2 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.68 | 0 | 0.00 | off | 0 | as set |
| inharmonic string | half before, half after | off | 96000 (96000) | 32 / 32 | 0.333 | 60084 | 9.2 | 15 | 26 | 7.8 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.74 | 0 | 0.00 | off | 0 | as set |
| switched every second | off | off | 96000 (96000) | 32 / 32 | 0.333 | 60086 | 9.2 | 15 | 28 | 8.4 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.76 | 0 | 0.00 | off | 0 | as set |
| switched every second | half before, half after | off | 96000 (96000) | 32 / 32 | 0.333 | 60099 | 10.6 | 15 | 32 | 9.5 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.79 | 0 | 0.00 | off | 0 | as set |
| modal | half before, half after | on, its heaviest (defaults) | 96000 (96000) | 32 / 32 | 0.333 | 60030 | 15.7 | 25 | 25 | 7.4 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.79 | 0 | 0.00 | off | 0 | as set |
| sympathetic strings | half before, half after | on, its heaviest (defaults) | 96000 (96000) | 32 / 32 | 0.333 | 60010 | 15.6 | 25 | 27 | 8.0 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.78 | 0 | 0.00 | off | 0 | as set |
| inharmonic string | half before, half after | on, its heaviest (defaults) | 96000 (96000) | 32 / 32 | 0.333 | 60050 | 14.9 | 20 | 36 | 10.9 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.79 | 0 | 0.00 | off | 0 | as set |
| switched every second | half before, half after | on, its heaviest (defaults) | 96000 (96000) | 32 / 32 | 0.333 | 60096 | 16.4 | 25 | 33 | 9.9 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.79 | 0 | 0.00 | off | 0 | as set |
| modal | half before, half after | off | 96000 (96000) | 32 / 32 | 0.333 | 60100 | 13.0 | 20 | 34 | 10.3 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.79 | 0 | 0.00 | off | 100 | as set |
| sympathetic strings | half before, half after | off | 96000 (96000) | 32 / 32 | 0.333 | 60005 | 13.2 | 20 | 35 | 10.5 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.79 | 0 | 0.00 | off | 100 | as set |
| inharmonic string | half before, half after | off | 96000 (96000) | 32 / 32 | 0.333 | 59998 | 12.9 | 20 | 40 | 11.9 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.78 | 0 | 0.00 | off | 100 | as set |
| switched every second | half before, half after | on, its heaviest (defaults) | 96000 (96000) | 32 / 32 | 0.333 | 60000 | 25.3 | 35 | 38 | 11.5 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.78 | 0 | 0.00 | on | 100 | as set |
| switched every second | half before, half after | on, its heaviest (defaults) | 96000 (96000) | 32 / 32 | 0.333 | 60002 | 25.3 | 35 | 37 | 11.1 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.77 | 0 | 0.00 | on | 100 | DP-8 |

Positive control (one callback deliberately held for three buffer periods at the last setting): late callbacks counted = 1, max host-time gap 1.42 ms. The late-callback counter responds to an overrun.
