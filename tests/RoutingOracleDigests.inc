// SPDX-License-Identifier: AGPL-3.0-only
// RT-01's oracle (docs/p2/ROUTING.md section 11, A5): rendered by `wildband_routing_tests --print-digests`. The first ten
// configurations from the engine at 7e5afd9, before the routing's first edit to it; the last two (A9) from 9a0dbf2, whose
// first ten are those same samples. [rate][configuration]: 44.1, 48 and 96 kHz; the configurations as RoutingTests.cpp numbers them

static const uint64_t kOracle[3][12] = {
    { 0x8428ded61d753e26ull, 0xc219c054015af9f7ull, 0xad4d6b2cf20a6020ull, 0xbd42adcdcd597fb3ull, 0xbef7e07f40e44b7cull, 0xde30448e0de6404aull, 0x8192ce4e0382a45full, 0xa5fe01b69bd193c1ull, 0xaa0d83221c0d3dacull, 0x6667a576b0885e60ull, 0xc403455b904485a3ull, 0xac3b04300dbb3ad2ull, },
    { 0x1ff7614012f0b301ull, 0x9f088af07da74250ull, 0x2a3cc730dad56e3cull, 0x3a2517e403989650ull, 0x6e0f8b1df2b167c9ull, 0x2e5f69d563b49acaull, 0xdc497fba1acc2035ull, 0xc81030850ac9e797ull, 0xa711b07b8e33be73ull, 0x2cd56847ea293b0aull, 0x0ccee94166715617ull, 0x2d1f524a7f6919edull, },
    { 0xd42a9f85bd8f983dull, 0x86facea74dc5afe3ull, 0xc5dd71d509b7e101ull, 0xc562b5e1cba20c67ull, 0x27d0de3c8ed2acd6ull, 0x05fa40becccf150cull, 0x84018bb55a6b6558ull, 0x1bd85ab84a8049b0ull, 0xa7ecf8630ea489eaull, 0x521e2add52eab32eull, 0x1b48b3b36b07bcacull, 0x38e37b16ca64a20eull, },
};
