// SPDX-License-Identifier: AGPL-3.0-only
// RT-01's two swap rows, restated (docs/p2/ROUTING.md section 16.13, A60: R3 approved by the owner for these two rows only,
// 2026-12-09). The owner passed both transitions by ear in auditions/p2-routing-4 (12a10f6). These are that candidate's own
// digests, by its `wildband_routing_tests --print-digests`; the tree this was written on gave the same 36. They say that the
// renders are the engine's as auditioned. They are not sample-equal to the oracle, and the audition proves no equivalence.
// The oracle, RoutingOracleDigests.inc, is kept byte for byte and still reported for these rows. [rate][row]: 44.1, 48 and
// 96 kHz; the rows in kRestatedA60's order

static const int kRestatedA60[2] = { kSwap, kSwapBoth };
static const uint64_t kOracleA60[3][2] = {
    { 0xe27daf61c1f44fa7ull, 0xbae1b560582af336ull, },
    { 0x3b33f2a1b90a530bull, 0x7382f6c94a04d525ull, },
    { 0x62c22acb7b2341eeull, 0xbb0d63011fd16d0dull, },
};
