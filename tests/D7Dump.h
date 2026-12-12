// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
// D7's file format (tools/d7_measures.py; docs/p2/ROUTING.md, sections 16.3 and 16.10): stereo interleaved, 32-bit float. A
// suite's `--dump DIR LIST` writes its renders for the comparison with the historical engines (A57), each checked against its
// registered digest as it is written. LIST: `all`, `differ` (those whose digest differs, and configuration 0 as the
// comparison's control), or configuration numbers, `3,8,13`. The same file is applied to the historical revisions as a patch.
// DIR `sha256` (A58): nothing is written; each render's file is hashed in memory and its sha256 printed, to compare with
// the files A57 measured (docs/p2/evidence/A57-historical/), with no audio on disk.
#pragma once
#include <CommonCrypto/CommonDigest.h>
#include <cstdio>
#include <sstream>
#include <string>
#include <vector>

namespace d7
{
inline std::vector<float> interleave (const std::vector<float>& l, const std::vector<float>& r)
{
    std::vector<float> x (2 * l.size());
    for (size_t i = 0; i < l.size(); ++i) { x[2 * i] = l[i]; x[2 * i + 1] = r[i]; }
    return x;
}
inline bool write (const std::string& path, const std::vector<float>& l, const std::vector<float>& r)
{
    const std::vector<float> x = interleave (l, r);
    FILE* f = std::fopen (path.c_str(), "wb");
    if (f == nullptr) return false;
    const bool ok = std::fwrite (x.data(), sizeof (float), x.size(), f) == x.size();
    return std::fclose (f) == 0 && ok;
}
/** The sha256 the file `write` would make, computed in memory */
inline std::string sha256 (const std::vector<float>& l, const std::vector<float>& r)
{
    const std::vector<float> x = interleave (l, r);
    unsigned char h[CC_SHA256_DIGEST_LENGTH];
    CC_SHA256 (x.data(), (CC_LONG) (x.size() * sizeof (float)), h);
    std::string s;
    char b[3];
    for (const unsigned char c : h) { std::snprintf (b, sizeof b, "%02x", c); s += b; }
    return s;
}
inline bool listed (const std::string& list, int config)
{
    if (list == "all" || list == "differ") return true;
    std::stringstream s (list);
    for (std::string item; std::getline (s, item, ',');)
        if (! item.empty() && std::stoi (item) == config) return true;
    return false;
}
/** Writes one render (or, with DIR `sha256`, prints its file's sha256), if listed, and reports it against its registered
    digest. False if a file could not be written */
inline bool one (const std::string& dir, const char* suite, const std::string& list, int config, int rate, bool same,
                 const std::vector<float>& l, const std::vector<float>& r)
{
    if (! listed (list, config) || (list == "differ" && same && config != 0)) return true;
    const std::string name = std::string (suite) + "-" + std::to_string (config) + "-" + std::to_string (rate) + ".f32";
    if (dir == "sha256")
    {
        std::printf ("sha256  %s  %s: configuration %d at %d Hz, digest %s the registered one, %zu frames\n", sha256 (l, r).c_str(), name.c_str(),
                     config, rate, same ? "equals" : "DIFFERS FROM", l.size());
        return true;
    }
    const std::string path = dir + "/" + name;
    const bool ok = write (path, l, r);
    std::printf ("%s  %s: configuration %d at %d Hz, digest %s the registered one, %zu frames\n", ok ? "wrote " : "FAILED", path.c_str(),
                 config, rate, same ? "equals" : "DIFFERS FROM", l.size());
    return ok;
}
} // namespace d7
