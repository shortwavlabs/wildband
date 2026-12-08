A57's historical comparisons (ROUTING.md §16.10; the owner's authorization of 2026-12-08)
==============================================================================
One temporary historical worktree, detached, outside the checkout (<scratch>/hist/wt), reused for the four revisions in
turn: e15f3dc (RQ-01), ddc9961 (KI-01), f3f379b (LI-01), 7acef6b (RT-01 rows 10 and 6). One build directory inside it
(build-hist, Unix Makefiles, no build type, as <checkout>/build), test targets only, named; JUCE and eurorack from the
checkout's pinned sources (FETCHCONTENT_SOURCE_DIR_JUCE, EURORACK_DIR; read only; the pin checks passed at each configure).
Before each switch, the worktree's own edits were saved here as a patch, and checked equal to it:
  e15f3dc-rq01-dump.patch, ddc9961-ki01-dump.patch, f3f379b-li01-dump.patch (tests/D7Dump.h and a --dump mode);
  7acef6b-rt0110-probe.patch (rt01-10's and rt01-6's probe points; tests only).
Each historical binary passed its own digest check before its samples were used (rq01.txt, ki01.txt, li01.txt §1;
rt01-10-and-6.txt §1), and every dump was checked against its registered digest as it was written.

The timebox (about four working hours from the first historical build): started 2026-12-08 11:58:46 CST (the first
configure), the probes done 12:13:54 CST by the system clock. Disk: the worktree 72 MB (its build 60 MB); the session's
scratch for this work 2.1 GB (the dumps and probe files), within the 10 GiB bound.

Results:
- rq01.txt: RQ-01's 3 configurations x 4 rates, against 488987a's own samples: 12 rounding-level (-147.8 to -151.9 dB).
- ki01.txt: KI-01's 19 configurations x 3 rates, against e33e4d3's: 57 rounding-level (-133.1 to -170.1 dB).
- li01.txt: LI-01's 42 differing configurations, against f273d37's: unclamped (RD12's limit off, probe build), 114
  rounding-level and 15 exact; clamped (the product's +-4), 102 rounding-level and 20 changes in sound (7 configurations,
  KORUPT on). The clamp is LI-01's only change in sound.
- rt01-10-and-6.txt: rt01-10's cause measured (the moves' transitions, RD10 and D3, carried by RINGS' and ROOM's memory),
  with its controls; rt01-6's cause (C) confirmed against the historical engine.
A rounding-level result reclassifies a line; it re-baselines nothing (ROUTING.md §16.10). The re-baselines are the owner's.

2026-12-08, after the scratch was deleted at the owner's word: the binaries cited here are preserved in
docs/p2/evidence/renders/a57-preserved/binaries/hist/. The compared sample files these records say are kept in the
session's scratch were retired at the owner's word the same day: deleted; their sha256 stay here
(A57-preserved.txt, section 4).
