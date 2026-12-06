LP-14 (docs/p1/LOOP.md, section 8): RP-16's CoreAudio sweep with LOOP's rows, from the sealed candidate's own app
(auditions/p1-loop, COMMIT 9c655b7; its SHA256SUMS verified after): WILDBAND.app --measure=<file> --receive, muted, on the
MiniFuse 1, the radio live, the machine otherwise idle, 2026-12-06T02:32:00Z to 02:50:32Z. The app's output follows, unchanged.

Device: MiniFuse 1, Mac OSX 26.6.2, Mac17,6, 2026-12-05T20:32:01.619-06:00

| model | DISSOLVE | ROOM | rate | buffer (asked/got) | period ms | callbacks | mean us | p99.9 us | max us | max % of period | late callbacks | max host-time gap ms | radio underruns | reconnects | engine faults | radio LIVE % of window | mean radio level 0..1 | MIC on % of window | mean MIC level 0..1 | KORUPT | LOOP playing % of window |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| sympathetic strings | off | off | 44100 (44100) | 32 / 32 | 0.726 | 27601 | 15.5 | 30 | 29 | 4.0 | 0 | 0.73 | 0 | 0 | 0 | 100 | 0.63 | 0 | 0.00 | off | 0 |
| sympathetic strings | off | off | 44100 (44100) | 64 / 64 | 1.451 | 13797 | 32.2 | 40 | 41 | 2.8 | 0 | 1.46 | 0 | 0 | 0 | 100 | 0.73 | 0 | 0.00 | off | 0 |
| sympathetic strings | off | off | 44100 (44100) | 128 / 128 | 2.902 | 6897 | 60.0 | 70 | 69 | 2.4 | 0 | 2.91 | 0 | 0 | 0 | 100 | 0.70 | 0 | 0.00 | off | 0 |
| sympathetic strings | off | off | 44100 (44100) | 512 / 512 | 11.610 | 1726 | 327.6 | 395 | 393 | 3.4 | 0 | 11.61 | 0 | 0 | 0 | 100 | 0.63 | 0 | 0.00 | off | 0 |
| sympathetic strings | off | off | 48000 (48000) | 32 / 32 | 0.667 | 30008 | 11.3 | 20 | 25 | 3.8 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.69 | 0 | 0.00 | off | 0 |
| sympathetic strings | off | off | 48000 (48000) | 64 / 64 | 1.333 | 15017 | 23.3 | 35 | 31 | 2.3 | 0 | 1.35 | 0 | 0 | 0 | 100 | 0.68 | 0 | 0.00 | off | 0 |
| sympathetic strings | off | off | 48000 (48000) | 128 / 128 | 2.667 | 7502 | 44.9 | 55 | 55 | 2.1 | 0 | 2.68 | 0 | 0 | 0 | 100 | 0.71 | 0 | 0.00 | off | 0 |
| sympathetic strings | off | off | 48000 (48000) | 512 / 512 | 10.667 | 1878 | 220.2 | 255 | 258 | 2.4 | 0 | 10.69 | 0 | 0 | 0 | 100 | 0.69 | 0 | 0.00 | off | 0 |
| sympathetic strings | off | off | 96000 (96000) | 32 / 32 | 0.333 | 60087 | 5.0 | 10 | 16 | 4.7 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.78 | 0 | 0.00 | off | 0 |
| sympathetic strings | off | off | 96000 (96000) | 64 / 64 | 0.667 | 30032 | 19.7 | 35 | 34 | 5.1 | 0 | 0.67 | 0 | 0 | 0 | 100 | 0.79 | 0 | 0.00 | off | 0 |
| sympathetic strings | off | off | 96000 (96000) | 128 / 128 | 1.333 | 15024 | 44.3 | 55 | 61 | 4.6 | 0 | 1.34 | 0 | 0 | 0 | 100 | 0.78 | 0 | 0.00 | off | 0 |
| sympathetic strings | off | off | 96000 (96000) | 512 / 512 | 5.333 | 3755 | 122.1 | 140 | 147 | 2.8 | 0 | 5.34 | 0 | 0 | 0 | 100 | 0.77 | 0 | 0.00 | off | 0 |
| modal | off | off | 48000 (48000) | 32 / 32 | 0.667 | 30060 | 9.0 | 20 | 21 | 3.2 | 0 | 0.69 | 0 | 0 | 0 | 100 | 0.78 | 0 | 0.00 | off | 0 |
| modal | half before, half after | off | 48000 (48000) | 32 / 32 | 0.667 | 30030 | 13.1 | 25 | 27 | 4.0 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.74 | 0 | 0.00 | off | 0 |
| sympathetic strings | off | off | 48000 (48000) | 32 / 32 | 0.667 | 30049 | 11.4 | 30 | 28 | 4.2 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.76 | 0 | 0.00 | off | 0 |
| sympathetic strings | half before, half after | off | 48000 (48000) | 32 / 32 | 0.667 | 30037 | 13.8 | 30 | 28 | 4.2 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.64 | 0 | 0.00 | off | 0 |
| inharmonic string | off | off | 48000 (48000) | 32 / 32 | 0.667 | 30019 | 8.8 | 25 | 26 | 4.0 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.70 | 0 | 0.00 | off | 0 |
| inharmonic string | half before, half after | off | 48000 (48000) | 32 / 32 | 0.667 | 30027 | 11.0 | 20 | 22 | 3.3 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.72 | 0 | 0.00 | off | 0 |
| switched every second | off | off | 48000 (48000) | 32 / 32 | 0.667 | 30041 | 14.4 | 30 | 31 | 4.6 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.75 | 0 | 0.00 | off | 0 |
| switched every second | half before, half after | off | 48000 (48000) | 32 / 32 | 0.667 | 30039 | 18.2 | 35 | 36 | 5.4 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.74 | 0 | 0.00 | off | 0 |
| modal | half before, half after | on, its heaviest (defaults) | 48000 (48000) | 32 / 32 | 0.667 | 30004 | 22.9 | 40 | 43 | 6.4 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.74 | 0 | 0.00 | off | 0 |
| sympathetic strings | half before, half after | on, its heaviest (defaults) | 48000 (48000) | 32 / 32 | 0.667 | 30035 | 24.3 | 45 | 50 | 7.5 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.73 | 0 | 0.00 | off | 0 |
| inharmonic string | half before, half after | on, its heaviest (defaults) | 48000 (48000) | 32 / 32 | 0.667 | 30038 | 22.3 | 45 | 43 | 6.5 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.74 | 0 | 0.00 | off | 0 |
| switched every second | half before, half after | on, its heaviest (defaults) | 48000 (48000) | 32 / 32 | 0.667 | 30038 | 25.4 | 45 | 47 | 7.1 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.72 | 0 | 0.00 | off | 0 |
| modal | half before, half after | off | 48000 (48000) | 32 / 32 | 0.667 | 30024 | 21.5 | 45 | 47 | 7.0 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.73 | 0 | 0.00 | off | 100 |
| sympathetic strings | half before, half after | off | 48000 (48000) | 32 / 32 | 0.667 | 30042 | 22.2 | 40 | 41 | 6.2 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.73 | 0 | 0.00 | off | 100 |
| inharmonic string | half before, half after | off | 48000 (48000) | 32 / 32 | 0.667 | 30007 | 20.3 | 40 | 41 | 6.2 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.70 | 0 | 0.00 | off | 100 |
| switched every second | half before, half after | on, its heaviest (defaults) | 48000 (48000) | 32 / 32 | 0.667 | 30007 | 34.8 | 60 | 67 | 10.1 | 0 | 0.68 | 0 | 0 | 0 | 100 | 0.68 | 0 | 0.00 | on | 100 |
| modal | off | off | 96000 (96000) | 32 / 32 | 0.333 | 60015 | 4.7 | 10 | 14 | 4.3 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.67 | 0 | 0.00 | off | 0 |
| modal | half before, half after | off | 96000 (96000) | 32 / 32 | 0.333 | 60030 | 6.4 | 10 | 20 | 5.9 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.69 | 0 | 0.00 | off | 0 |
| sympathetic strings | off | off | 96000 (96000) | 32 / 32 | 0.333 | 60018 | 5.2 | 10 | 19 | 5.7 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.64 | 0 | 0.00 | off | 0 |
| sympathetic strings | half before, half after | off | 96000 (96000) | 32 / 32 | 0.333 | 60050 | 6.5 | 10 | 21 | 6.2 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.72 | 0 | 0.00 | off | 0 |
| inharmonic string | off | off | 96000 (96000) | 32 / 32 | 0.333 | 60078 | 4.6 | 10 | 18 | 5.3 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.65 | 0 | 0.00 | off | 0 |
| inharmonic string | half before, half after | off | 96000 (96000) | 32 / 32 | 0.333 | 60013 | 5.8 | 10 | 17 | 5.0 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.73 | 0 | 0.00 | off | 0 |
| switched every second | off | off | 96000 (96000) | 32 / 32 | 0.333 | 60016 | 5.8 | 10 | 19 | 5.8 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.71 | 0 | 0.00 | off | 0 |
| switched every second | half before, half after | off | 96000 (96000) | 32 / 32 | 0.333 | 60047 | 7.3 | 15 | 26 | 7.9 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.76 | 0 | 0.00 | off | 0 |
| modal | half before, half after | on, its heaviest (defaults) | 96000 (96000) | 32 / 32 | 0.333 | 60016 | 11.5 | 20 | 34 | 10.2 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.76 | 0 | 0.00 | off | 0 |
| sympathetic strings | half before, half after | on, its heaviest (defaults) | 96000 (96000) | 32 / 32 | 0.333 | 60072 | 11.9 | 20 | 33 | 9.8 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.78 | 0 | 0.00 | off | 0 |
| inharmonic string | half before, half after | on, its heaviest (defaults) | 96000 (96000) | 32 / 32 | 0.333 | 60006 | 11.3 | 15 | 34 | 10.2 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.77 | 0 | 0.00 | off | 0 |
| switched every second | half before, half after | on, its heaviest (defaults) | 96000 (96000) | 32 / 32 | 0.333 | 60030 | 12.6 | 20 | 35 | 10.4 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.78 | 0 | 0.00 | off | 0 |
| modal | half before, half after | off | 96000 (96000) | 32 / 32 | 0.333 | 60042 | 9.9 | 15 | 29 | 8.6 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.80 | 0 | 0.00 | off | 100 |
| sympathetic strings | half before, half after | off | 96000 (96000) | 32 / 32 | 0.333 | 60089 | 10.1 | 15 | 32 | 9.5 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.79 | 0 | 0.00 | off | 100 |
| inharmonic string | half before, half after | off | 96000 (96000) | 32 / 32 | 0.333 | 60077 | 9.5 | 15 | 30 | 9.1 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.80 | 0 | 0.00 | off | 100 |
| switched every second | half before, half after | on, its heaviest (defaults) | 96000 (96000) | 32 / 32 | 0.333 | 60055 | 20.5 | 30 | 31 | 9.3 | 0 | 0.34 | 0 | 0 | 0 | 100 | 0.78 | 0 | 0.00 | on | 100 |

Positive control (one callback deliberately held for three buffer periods at the last setting): late callbacks counted = 1, max host-time gap 1.38 ms. The late-callback counter responds to an overrun.
