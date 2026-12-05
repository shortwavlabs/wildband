// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
// KORUPT's sub-oscillator investigation (docs/p1/KORUPT.md, section 10, KS): the VCV module itself, as a Rack plug-in
// binary, driven headlessly through the Rack SDK's library the way Rack's engine drives it. A context with an engine at the
// case's rate; the module made by the plug-in's own model (its constructor; then onReset if the case asks); the input in
// volts (sample x 5 V) on one channel; process() once per sample. Parameters, inputs and outputs are found by their
// names, not by index, so that a binary of another revision is driven as intended or refused. None of Rack's or
// Tapestry's code is in this repository; this file is not part of any build target.
//
//   c++ -std=c++17 -O2 -isystem "$RACK_SDK_DIR/include" -isystem "$RACK_SDK_DIR/dep/include" research/KoruptRackHost.cpp \
//       -L"$RACK_SDK_DIR" -lRack -o korupt_rack_host
//   DYLD_LIBRARY_PATH="$RACK_SDK_DIR" korupt_rack_host <plugin.dylib> <cases.tsv> <out-folder> <waves 0|1|2>
//
// (Rack marks its engine's constructor and setSampleRate as internal: they are what Rack itself calls; the compiler's
// deprecation warnings for them are expected.) The installed plug-in names its library /tmp/Rack2/libRack.dylib;
// DYLD_LIBRARY_PATH resolves that to the SDK's copy, so nothing is written to /tmp.
//
// cases.tsv, one case per line, tab-separated: id, rate, reset (0|1), input (raw float32, mono), then name=value pairs
// separated by ';' with the parameters' names as the module configures them. For each case it prints
// "id samples digest digest digest digest" (FNV-1a of the float bits of AUDIO, SUBHARMONIC, SQUARE, OSCILLATOR, in volts)
// and, with waves 1, writes <out-folder>/<id>.{audio,sub,osc}.f16 (volts, raw half precision, for the analysis only);
// with waves 2, <out-folder>/<id>.{audio,sub}.f32 (volts, raw float32, for the renders).
#include <rack.hpp>
#include <dlfcn.h>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace
{
uint64_t fnv (const std::vector<float>& v)
{
    uint64_t h = 1469598103934665603ull;
    for (float f : v) { uint32_t b; std::memcpy (&b, &f, 4); for (int i = 0; i < 4; ++i) { h ^= (b >> (8 * i)) & 0xffu; h *= 1099511628211ull; } }
    return h;
}
std::vector<float> readF32 (const std::string& path)
{
    std::vector<float> v;
    if (FILE* f = std::fopen (path.c_str(), "rb")) { float x; while (std::fread (&x, 4, 1, f) == 1) v.push_back (x); std::fclose (f); }
    return v;
}
bool writeF32 (const std::string& path, const std::vector<float>& v)
{
    FILE* f = std::fopen (path.c_str(), "wb");
    if (f == nullptr) return false;
    const bool ok = std::fwrite (v.data(), 4, v.size(), f) == v.size();
    return std::fclose (f) == 0 && ok;
}
bool writeF16 (const std::string& path, const std::vector<float>& v)
{
    std::vector<_Float16> h (v.size());
    for (size_t i = 0; i < v.size(); ++i) h[i] = (_Float16) v[i];
    FILE* f = std::fopen (path.c_str(), "wb");
    if (f == nullptr) return false;
    const bool ok = std::fwrite (h.data(), 2, h.size(), f) == h.size();
    return std::fclose (f) == 0 && ok;
}
int fail (const std::string& why) { std::fprintf (stderr, "korupt_rack_host: %s\n", why.c_str()); return 2; }
} // namespace

int main (int argc, char** argv)
{
    if (argc != 5) return fail ("usage: korupt_rack_host <plugin.dylib> <cases.tsv> <out-folder> <waves 0|1|2>");
    const std::string pluginPath = argv[1], casesPath = argv[2], out = argv[3];
    const int waves = std::atoi (argv[4]);

    rack::Context* context = new rack::Context;
    rack::contextSet (context);
    context->engine = new rack::engine::Engine;

    void* handle = dlopen (pluginPath.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (handle == nullptr) return fail (std::string ("dlopen: ") + dlerror());
    using InitFn = void (*) (rack::plugin::Plugin*);
    auto init = reinterpret_cast<InitFn> (dlsym (handle, "init"));
    if (init == nullptr) return fail ("the plug-in has no init");
    auto* plugin = new rack::plugin::Plugin;
    plugin->path = pluginPath.substr (0, pluginPath.find_last_of ('/'));
    plugin->handle = handle;
    init (plugin);
    rack::plugin::Model* model = nullptr;
    for (rack::plugin::Model* m : plugin->models) if (m->slug == "Korupt") model = m;
    if (model == nullptr) return fail ("no model Korupt in the plug-in");

    std::ifstream cases (casesPath);
    std::string line;
    int done = 0;
    while (std::getline (cases, line))
    {
        if (line.empty() || line[0] == '#') continue;
        std::vector<std::string> f;
        { std::stringstream s (line); std::string x; while (std::getline (s, x, '\t')) f.push_back (x); }
        if (f.size() < 4) return fail ("bad case: " + line);
        const std::string id = f[0];
        const float rate = std::stof (f[1]);
        const bool reset = f[2] == "1";
        const std::vector<float> input = readF32 (f[3]);
        if (input.empty()) return fail ("no input for " + id);

        context->engine->setSampleRate (rate);
        rack::engine::Module* m = model->createModule();      // its constructor reads the engine's rate (onSampleRateChange)
        if (! (context->engine->getSampleRate() == rate)) return fail ("the engine is not at the case's rate");
        if (reset) { rack::engine::Module::ResetEvent e; m->onReset (e); }      // Rack calls this only for "Initialize"

        const auto paramIndex = [m] (const std::string& name) { for (size_t i = 0; i < m->paramQuantities.size(); ++i) if (m->paramQuantities[i]->name == name) return (int) i; return -1; };
        const auto portIndex = [] (const std::vector<rack::engine::PortInfo*>& infos, const std::string& name) { for (size_t i = 0; i < infos.size(); ++i) if (infos[i]->name == name) return (int) i; return -1; };
        if (f.size() > 4)
        {
            std::stringstream s (f[4]);
            std::string kv;
            while (std::getline (s, kv, ';'))
            {
                const auto eq = kv.find ('=');
                const int i = eq == std::string::npos ? -1 : paramIndex (kv.substr (0, eq));
                if (i < 0) return fail ("no parameter: " + kv);
                m->params[(size_t) i].setValue (std::stof (kv.substr (eq + 1)));
            }
        }
        const int in = portIndex (m->inputInfos, "Audio");
        const int outs[4] = { portIndex (m->outputInfos, "Audio"), portIndex (m->outputInfos, "Subharmonic voice"), portIndex (m->outputInfos, "Square voice"), portIndex (m->outputInfos, "Oscillator voice") };
        if (in < 0 || outs[0] < 0 || outs[1] < 0 || outs[2] < 0 || outs[3] < 0) return fail ("a port is missing");
        for (auto& i : m->inputs) i.setChannels (0);      // unconnected, as in a patch with only the audio cable
        m->inputs[(size_t) in].setChannels (1);

        std::vector<float> o[4];
        for (auto& v : o) v.resize (input.size());
        rack::engine::Module::ProcessArgs args;
        args.sampleRate = rate;
        args.sampleTime = 1.0f / rate;
        for (size_t n = 0; n < input.size(); ++n)
        {
            m->inputs[(size_t) in].setVoltage (input[n] * 5.0f);
            args.frame = (int64_t) n;
            m->process (args);
            for (int k = 0; k < 4; ++k) o[k][n] = m->outputs[(size_t) outs[k]].getVoltage (0);
        }
        static const char* names[4] = { "audio", "sub", "square", "osc" };
        std::printf ("%s %zu", id.c_str(), input.size());
        for (int k = 0; k < 4; ++k)
        {
            if (waves == 1 && k != 2 && ! writeF16 (out + "/" + id + "." + names[k] + ".f16", o[k])) return fail ("cannot write " + id);
            if (waves == 2 && k < 2 && ! writeF32 (out + "/" + id + "." + names[k] + ".f32", o[k])) return fail ("cannot write " + id);
            std::printf (" %016llx", (unsigned long long) fnv (o[k]));
        }
        std::printf ("\n");
        delete m;
        ++done;
    }
    std::fprintf (stderr, "korupt_rack_host: %d cases\n", done);
    return done > 0 ? 0 : fail ("no cases");
}
