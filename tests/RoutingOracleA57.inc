// SPDX-License-Identifier: AGPL-3.0-only
// RT-01's six rounding-level rows, re-baselined (docs/p2/ROUTING.md section 16.10, A57: R3 approved for these six rows only).
// Rendered at 7cb0b8f by `wildband_routing_tests --dump-oracle`, their digests by `--digests`; D7 rounding-level there against
// A51's samples, which are the oracle's (docs/p2/evidence/A57-rt01.txt). The oracle, RoutingOracleDigests.inc, is kept byte for
// byte and still reported for these rows. [rate][row]: 44.1, 48 and 96 kHz; the rows in kRebaselinedA57's order

static const int kRebaselinedA57[6] = { kLoopPlain, kLoopRoom, kLoopKorupt, kLoopBoth, kLoopDry, kOtherControl };
static const uint64_t kOracleA57[3][6] = {
    { 0xee424d6cc8dc73b7ull, 0x2f1ec3d155c11369ull, 0x358b36b1f05f5760ull, 0x936298f2f378b07bull, 0x98727a67ed103948ull, 0xabd663448fe45465ull, },
    { 0x8641860fb9076048ull, 0x4fdac52ad494b9bdull, 0x8c04b7c2ceb3bd39ull, 0x3be4930b45d15888ull, 0x9e1326eb7e6d2d85ull, 0x71babffd62f28852ull, },
    { 0x6b514dd421c3e39bull, 0x9481d298bb2e2d4eull, 0x63c6e1319cd5b165ull, 0x24e8ffb4bbc868b8ull, 0x68c26b5505d5a0f3ull, 0x68b47fe4b7e37205ull, },
};
