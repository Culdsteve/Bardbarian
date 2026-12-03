// bardgen - Bardbarian from the command line: compose a loop, write MIDI, render WAV / MP3.
//
//   bardgen --style forge --key G --length 60 --seed 7 --mid out.mid --wav out.wav --mp3 out.mp3
//
// Options
//   --style  forge|wheel|wrath|fanfare|tender|pyre|battle   (or 0..6)
//   --key    C, C#, Db, D ... B  (minor tonic; default per style)
//   --mode   auto|aeolian|dorian|phrygian|harmonic
//   --tempo  BPM (0 = style default)        --length SECONDS (30..120)
//   --seed   N                              --intensity 0..1
//   --no-choir  --no-perc  --accel on|off
//   --preset NAME   --rate 44100|48000   --kbps 320   --bits 16|24
//   --loop-ready (default) | --passes N [--tail SEC]
//   --solo INSTRUMENT_ID (horns, choir, perc, ...)  --no-limit (diagnostics)  --list

#include "AudioExport.h"
#include "Composer.h"
#include "OrchestraEngine.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

using namespace bard;

namespace
{
int fail (const std::string& m)
{
    std::fprintf (stderr, "bardgen: %s\n", m.c_str());
    return 1;
}

std::string lower (std::string s)
{
    for (auto& c : s) c = (char) std::tolower ((unsigned char) c);
    return s;
}

int parseKey (std::string k)
{
    static const char* names[] = { "c", "c#", "d", "d#", "e", "f", "f#", "g", "g#", "a", "a#", "b" };
    k = lower (k);
    if (k.size() > 1 && k[1] == 'b')
    {
        for (int i = 0; i < 12; ++i)
            if (k[0] == names[i][0] && names[i][1] == 0) return (i + 11) % 12;
        return -1;
    }
    for (int i = 0; i < 12; ++i) if (k == names[i]) return i;
    return -1;
}
} // namespace

int main (int argc, char* argv[])
{
    GenSettings g;
    std::string mid, wav, mp3, presetName = factoryPresets().front().name, solo;
    double rate = 48000.0, tail = 4.0;
    int kbps = 320, bits = 24, passes = 0;
    bool noLimit = false;

    for (int i = 1; i < argc; ++i)
    {
        const std::string a = argv[i];
        auto next = [&] () -> std::string { return i + 1 < argc ? std::string (argv[++i]) : std::string(); };
        if (a == "--style")
        {
            const std::string v = lower (next());
            static const char* ids[] = { "forge", "wheel", "wrath", "fanfare", "tender", "pyre", "battle" };
            g.style = -1;
            for (int k = 0; k < NumStyles; ++k) if (v == ids[k] || v == std::to_string (k)) g.style = k;
            if (v == "doom") g.style = StyleDoom;
            if (g.style < 0) return fail ("unknown style " + v);
        }
        else if (a == "--key") { g.key = parseKey (next()); if (g.key < 0) return fail ("unknown key"); }
        else if (a == "--mode")
        {
            const std::string v = lower (next());
            g.mode = v == "aeolian" ? ModeAeolian : v == "dorian" ? ModeDorian : v == "phrygian" ? ModePhrygian
                   : v == "harmonic" ? ModeHarmonicMinor : ModeAuto;
        }
        else if (a == "--tempo") g.tempo = std::atof (next().c_str());
        else if (a == "--length") g.lengthSeconds = std::atof (next().c_str());
        else if (a == "--seed") g.seed = (uint32_t) std::strtoul (next().c_str(), nullptr, 10);
        else if (a == "--intensity") g.intensity = (float) std::atof (next().c_str());
        else if (a == "--no-choir") g.choir = false;
        else if (a == "--no-perc") g.percussion = false;
        else if (a == "--accel") g.accelerando = lower (next()) == "on" ? 1 : 0;
        else if (a == "--mid") mid = next();
        else if (a == "--wav") wav = next();
        else if (a == "--mp3") mp3 = next();
        else if (a == "--preset") presetName = next();
        else if (a == "--rate") rate = std::atof (next().c_str());
        else if (a == "--kbps") kbps = std::atoi (next().c_str());
        else if (a == "--bits") bits = std::atoi (next().c_str());
        else if (a == "--passes") passes = std::max (1, std::atoi (next().c_str()));
        else if (a == "--tail") tail = std::atof (next().c_str());
        else if (a == "--loop-ready") passes = 0;
        else if (a == "--solo") solo = lower (next());
        else if (a == "--no-limit") noLimit = true;
        else if (a == "--list")
        {
            for (int k = 0; k < NumStyles; ++k) std::printf ("%d  %-16s %s\n", k, styleName (k), styleDescription (k));
            for (const auto& p : factoryPresets()) std::printf ("preset: %s\n", p.name.c_str());
            return 0;
        }
        else return fail ("unknown option " + a + " (see the comment at the top of Source/Cli/Main.cpp)");
    }

    const auto t0 = std::chrono::steady_clock::now();
    const GenResult r = compose (g);
    std::printf ("%s\n", r.summary.c_str());
    for (const auto& t : r.score.tracks)
        std::printf ("  ch%-2d %-14s %5zu notes\n", t.instrument + 1, t.name.c_str(), t.notes.size());

    if (! mid.empty() && ! writeBinaryFile (mid, r.score.toMidiFile())) return fail ("cannot write " + mid);

    if (wav.empty() && mp3.empty()) return 0;

    const Preset* preset = nullptr;
    for (const auto& p : factoryPresets()) if (lower (p.name) == lower (presetName)) preset = &p;
    if (! preset) return fail ("unknown preset " + presetName);

    RenderOptions o;
    o.sampleRate = rate;
    o.loopReady = passes == 0;
    o.loops = std::max (1, passes);
    o.tailSeconds = tail;
    o.bypassLimiter = noLimit;
    if (! solo.empty())
    {
        o.instrumentMask = 0;
        for (int i = 0; i < NumInstruments; ++i) if (solo == instrumentId (i)) o.instrumentMask = 1u << i;
        if (! o.instrumentMask) return fail ("unknown instrument " + solo);
    }
    StereoBuffer audio;
    if (! renderScore (r.score, preset->inst, preset->global, o, audio)) return fail ("render failed");
    const double secs = (double) audio.size() / rate;
    const double took = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    float peak = 0.0f;
    double sum = 0.0;
    for (size_t i = 0; i < audio.size(); ++i)
    {
        peak = std::max ({ peak, std::abs (audio.left[i]), std::abs (audio.right[i]) });
        sum += audio.left[i] * audio.left[i] + audio.right[i] * audio.right[i];
    }
    std::printf ("rendered %.2f s in %.2f s (%.1fx realtime), peak %.2f dBFS, rms %.2f dBFS\n", secs, took, secs / took,
                 20.0 * std::log10 (std::max (1e-9f, peak)), 10.0 * std::log10 (std::max (1e-12, sum / (2.0 * audio.size()))));

    if (! wav.empty() && ! writeWav (wav, audio, bits)) return fail ("cannot write " + wav);
    if (! mp3.empty())
    {
        std::string err;
        if (! writeMp3 (mp3, audio, kbps, err)) return fail (err);
    }
    return 0;
}
