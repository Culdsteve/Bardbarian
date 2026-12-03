#include "Score.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>

namespace bard
{

double Score::tickToSeconds (double tick) const
{
    double secs = 0.0, lastTick = 0.0, bpm = tempos.empty() ? 120.0 : tempos.front().bpm;
    for (const auto& t : tempos)
    {
        if (t.tick > tick) break;
        secs += (t.tick - lastTick) / kPPQ * 60.0 / bpm;
        lastTick = t.tick;
        bpm = t.bpm;
    }
    return secs + (tick - lastTick) / kPPQ * 60.0 / bpm;
}

int Score::numBars() const
{
    int bars = 0;
    for (size_t i = 0; i < meters.size(); ++i)
    {
        const int end = i + 1 < meters.size() ? meters[i + 1].tick : lengthTicks;
        const int barLen = meters[i].numerator * kPPQ * 4 / meters[i].denominator;
        if (barLen > 0) bars += (end - meters[i].tick + barLen - 1) / barLen;
    }
    return bars;
}

void Score::tidy()
{
    for (auto& tr : tracks)
    {
        auto& n = tr.notes;
        n.erase (std::remove_if (n.begin(), n.end(), [this] (const NoteEvent& e) {
                     return e.tick < 0 || e.tick >= lengthTicks || e.note < 0 || e.note > 127 || e.length <= 0;
                 }), n.end());
        for (auto& e : n)
        {
            e.length = std::min (e.length, lengthTicks - e.tick);
            e.velocity = std::max (1, std::min (127, e.velocity));
        }
        std::stable_sort (n.begin(), n.end(), [] (const NoteEvent& a, const NoteEvent& b) {
            return a.tick != b.tick ? a.tick < b.tick : a.note < b.note;
        });
        // same pitch: a later note cuts the earlier one short; exact duplicates keep the louder
        std::vector<NoteEvent> out;
        out.reserve (n.size());
        std::map<int, size_t> lastOfPitch;
        for (const auto& e : n)
        {
            auto it = lastOfPitch.find (e.note);
            if (it != lastOfPitch.end())
            {
                auto& prev = out[it->second];
                if (prev.tick == e.tick)
                {
                    prev.velocity = std::max (prev.velocity, e.velocity);
                    prev.length = std::max (prev.length, e.length);
                    continue;
                }
                if (prev.tick + prev.length > e.tick) prev.length = std::max (1, e.tick - prev.tick - 1);
            }
            lastOfPitch[e.note] = out.size();
            out.push_back (e);
        }
        n.swap (out);

        tr.ccs.erase (std::remove_if (tr.ccs.begin(), tr.ccs.end(), [this] (const CcEvent& c) {
                          return c.tick < 0 || c.tick >= lengthTicks;
                      }), tr.ccs.end());
        for (auto& c : tr.ccs) c.value = std::max (0, std::min (127, c.value));
        std::stable_sort (tr.ccs.begin(), tr.ccs.end(), [] (const CcEvent& a, const CcEvent& b) { return a.tick < b.tick; });
        tr.lyrics.erase (std::remove_if (tr.lyrics.begin(), tr.lyrics.end(), [this] (const LyricEvent& l) {
                             return l.tick < 0 || l.tick >= lengthTicks;
                         }), tr.lyrics.end());
        std::stable_sort (tr.lyrics.begin(), tr.lyrics.end(), [] (const LyricEvent& a, const LyricEvent& b) { return a.tick < b.tick; });
    }
    tracks.erase (std::remove_if (tracks.begin(), tracks.end(), [] (const Track& t) { return t.notes.empty(); }), tracks.end());
}

// ---------------------------------------------------------------------------
// SMF writer
// ---------------------------------------------------------------------------
namespace
{
struct Raw
{
    int tick;
    int order;          // 0 meta, 1 note-off, 2 controller/program, 3 lyric, 4 note-on
    std::vector<uint8_t> bytes;
};

void putVlq (std::vector<uint8_t>& out, uint32_t v)
{
    uint8_t buf[5];
    int n = 0;
    buf[n++] = (uint8_t) (v & 0x7F);
    while ((v >>= 7) != 0) buf[n++] = (uint8_t) ((v & 0x7F) | 0x80);
    while (n > 0) out.push_back (buf[--n]);
}

void put32 (std::vector<uint8_t>& out, uint32_t v)
{
    for (int s = 24; s >= 0; s -= 8) out.push_back ((uint8_t) (v >> s));
}

Raw meta (int tick, uint8_t type, const std::vector<uint8_t>& data, int order = 0)
{
    Raw r { tick, order, { 0xFF, type } };
    putVlq (r.bytes, (uint32_t) data.size());
    r.bytes.insert (r.bytes.end(), data.begin(), data.end());
    return r;
}

Raw textMeta (int tick, uint8_t type, const std::string& s, int order = 0)
{
    return meta (tick, type, std::vector<uint8_t> (s.begin(), s.end()), order);
}

std::vector<uint8_t> chunk (std::vector<Raw> evs, int endTick)
{
    std::stable_sort (evs.begin(), evs.end(), [] (const Raw& a, const Raw& b) {
        return a.tick != b.tick ? a.tick < b.tick : a.order < b.order;
    });
    std::vector<uint8_t> body;
    int last = 0;
    for (const auto& e : evs)
    {
        putVlq (body, (uint32_t) (e.tick - last));
        last = e.tick;
        body.insert (body.end(), e.bytes.begin(), e.bytes.end());
    }
    putVlq (body, (uint32_t) std::max (0, endTick - last));
    body.insert (body.end(), { 0xFF, 0x2F, 0x00 });
    std::vector<uint8_t> out { 'M', 'T', 'r', 'k' };
    put32 (out, (uint32_t) body.size());
    out.insert (out.end(), body.begin(), body.end());
    return out;
}
} // namespace

std::vector<uint8_t> Score::toMidiFile (int trackIndex) const
{
    std::vector<std::vector<uint8_t>> chunks;

    // conductor track
    {
        std::vector<Raw> evs;
        evs.push_back (textMeta (0, 0x03, title.empty() ? std::string ("Bardbarian") : title));
        evs.push_back (meta (0, 0x59, { (uint8_t) (int8_t) keySharps, (uint8_t) (keyMinor ? 1 : 0) }));
        for (const auto& m : meters)
        {
            int dd = 0;
            while ((1 << dd) < m.denominator) ++dd;
            const int clocks = m.denominator == 8 && m.numerator % 3 == 0 ? 36 : 24;
            evs.push_back (meta (m.tick, 0x58, { (uint8_t) m.numerator, (uint8_t) dd, (uint8_t) clocks, 8 }));
        }
        for (const auto& t : tempos)
        {
            const uint32_t us = (uint32_t) std::llround (60000000.0 / t.bpm);
            evs.push_back (meta (t.tick, 0x51, { (uint8_t) (us >> 16), (uint8_t) (us >> 8), (uint8_t) us }));
        }
        chunks.push_back (chunk (evs, lengthTicks));
    }

    for (size_t ti = 0; ti < tracks.size(); ++ti)
    {
        if (trackIndex >= 0 && (int) ti != trackIndex) continue;
        const auto& tr = tracks[ti];
        const uint8_t ch = (uint8_t) (tr.instrument & 0x0F);
        std::vector<Raw> evs;
        evs.push_back (textMeta (0, 0x03, tr.name));
        evs.push_back ({ 0, 2, { (uint8_t) (0xC0 | ch), (uint8_t) (tr.gmProgram & 0x7F) } });
        for (const auto& c : tr.ccs)
            evs.push_back ({ c.tick, 2, { (uint8_t) (0xB0 | ch), (uint8_t) c.controller, (uint8_t) c.value } });
        for (const auto& l : tr.lyrics)
            evs.push_back (textMeta (l.tick, 0x05, l.text, 3));
        for (const auto& n : tr.notes)
        {
            evs.push_back ({ n.tick, 4, { (uint8_t) (0x90 | ch), (uint8_t) n.note, (uint8_t) n.velocity } });
            evs.push_back ({ n.tick + n.length, 1, { (uint8_t) (0x80 | ch), (uint8_t) n.note, 0 } });
        }
        chunks.push_back (chunk (evs, lengthTicks));
    }

    std::vector<uint8_t> out { 'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 1 };
    out.push_back ((uint8_t) (chunks.size() >> 8));
    out.push_back ((uint8_t) chunks.size());
    out.push_back ((uint8_t) (kPPQ >> 8));
    out.push_back ((uint8_t) kPPQ);
    for (const auto& c : chunks) out.insert (out.end(), c.begin(), c.end());
    return out;
}

std::vector<TimedEvent> Score::flatten (uint32_t mask) const
{
    struct Tmp { int tick; int order; uint8_t s, d1, d2; };
    std::vector<Tmp> tmp;
    for (const auto& tr : tracks)
    {
        if (! ((mask >> tr.instrument) & 1u)) continue;
        const uint8_t ch = (uint8_t) (tr.instrument & 0x0F);
        for (const auto& c : tr.ccs) tmp.push_back ({ c.tick, 1, (uint8_t) (0xB0 | ch), (uint8_t) c.controller, (uint8_t) c.value });
        for (const auto& n : tr.notes)
        {
            tmp.push_back ({ n.tick, 2, (uint8_t) (0x90 | ch), (uint8_t) n.note, (uint8_t) n.velocity });
            tmp.push_back ({ n.tick + n.length, 0, (uint8_t) (0x80 | ch), (uint8_t) n.note, 0 });
        }
    }
    std::stable_sort (tmp.begin(), tmp.end(), [] (const Tmp& a, const Tmp& b) {
        return a.tick != b.tick ? a.tick < b.tick : a.order < b.order;
    });
    std::vector<TimedEvent> out;
    out.reserve (tmp.size());
    for (const auto& t : tmp)
        out.push_back ({ tickToSeconds (t.tick), (double) t.tick / kPPQ, t.s, t.d1, t.d2 });
    return out;
}

bool writeBinaryFile (const std::string& path, const std::vector<uint8_t>& data)
{
    FILE* f = std::fopen (path.c_str(), "wb");
    if (! f) return false;
    const bool ok = std::fwrite (data.data(), 1, data.size(), f) == data.size();
    return std::fclose (f) == 0 && ok;
}

} // namespace bard
