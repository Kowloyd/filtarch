// Testovi sekvencera i alata za obrasce (bez JUCE-a).
#include "../Source/DSP/FilterEngine.h"
#include "../Source/DSP/PatternTools.h"
#include <cstdio>
#include <vector>

using namespace fa::dsp;
static int failures = 0, checks = 0;
static void check (bool ok, const char* what, double v = 0) { ++checks; if (! ok) { ++failures; std::printf ("  FAIL  %s (%.5g)\n", what, v); } }

static SequenceData ramp()
{
    SequenceData d;
    for (int i = 0; i < kMaxSteps; ++i) d[(size_t) i].value[0] = (float) (i + 1) / 32.0f;
    return d;
}
static SequencerParams base() { SequencerParams p; p.run = true; p.sync = false; p.rateHz = 10; p.laneAmount[0] = 1.0; return p; }

int main()
{
    constexpr double sr = 48000;
    SequenceStore a, b;
    a.set (ramp());
    Sequencer s; s.setStores (&a, &b);
    const auto lane0 = [&s] { return s.next (0.0)[0]; };

    std::puts ("[1] Redoslijed koraka");
    {
        const auto order = [&] (SeqDirection d, std::vector<int> want)
        {
            auto p = base(); p.direction = d; p.loopStart = 2; p.loopEnd = 5; s.prepare (sr, p);
            for (size_t i = 0; i < want.size(); ++i) check (s.indexOf ((std::int64_t) i) + 1 == want[i], "redoslijed", (double) i);
        };
        order (SeqDirection::Forward,   { 3, 4, 5, 6, 3 });
        order (SeqDirection::Reverse,   { 6, 5, 4, 3, 6 });
        order (SeqDirection::PingPong,  { 3, 4, 5, 6, 5, 4, 3 });
        order (SeqDirection::Alternate, { 3, 6, 4, 5, 3 });
        auto p = base(); p.steps = 4; p.loopStart = 20; p.loopEnd = 1; s.prepare (sr, p); check (s.indexOf (7) == 3, "neispravne granice petlje su bezbjedne", s.indexOf (7));
        p.steps = 1; p.loopStart = 0; p.direction = SeqDirection::PingPong; s.prepare (sr, p); check (s.indexOf (5) == 0, "jedan korak");
    }

    std::puts ("[2] Vrijednosti, prelazi, gate i hold");
    {
        auto p = base(); s.prepare (sr, p); s.beginBlock ({});
        for (int step = 0; step < 20; ++step)
        {
            double v = 0; for (int i = 0; i < 4800; ++i) { v = lane0(); }
            check (std::abs (v - (step % 16 + 1) / 32.0) < 2.0e-3 || step == 0, "vrijednost koraka", v);
        }
        p.transition = SeqTransition::Glide; p.transitionTime = 1; s.prepare (sr, p); s.beginBlock ({}); double prev = 0, jump = 0;
        for (int i = 0; i < 4800 * 15; ++i) { const double v = lane0(); if (i > 4800) jump = std::max (jump, std::abs (v - prev)); prev = v; } check (jump < 1.0e-4, "glide je neprekidan", jump);
        p.transition = SeqTransition::Step; p.gate = 0.5; s.prepare (sr, p); s.beginBlock ({}); double v = 0; for (int i = 0; i < 4800 * 3 + 1200; ++i) v = lane0(); check (v > 0.1, "gate otvoren", v); for (int i = 0; i < 2400; ++i) v = lane0(); check (std::abs (v) < 1.0e-6, "gate zatvoren", v);
        p.gate = 1; s.prepare (sr, p); s.beginBlock ({}); for (int i = 0; i < 4800 * 5 + 100; ++i) v = lane0(); p.hold = true; s.setParams (p); s.beginBlock ({}); for (int i = 0; i < 48000; ++i) prev = lane0(); check (std::abs (prev - 6.0 / 32) < 1.0e-6, "hold", prev);
        p.hold = false; p.run = false; s.setParams (p); s.beginBlock ({}); for (int i = 0; i < 4800; ++i) v = lane0(); check (std::abs (v) < 1.0e-9 && s.currentStep() == -1, "zaustavljen je neutralan", v);
    }

    std::puts ("[3] Preskoceni koraci i vjerovatnoca");
    {
        auto d = ramp(); d[2].active = false; a.set (d); auto p = base(); s.prepare (sr, p); s.beginBlock ({}); double v = 0; for (int i = 0; i < 4800 * 2 + 2400; ++i) v = lane0(); check (std::abs (v - 2.0 / 32) < 1.0e-6, "zadrzava prethodnu", v);
        p.keepPrevious = false; s.prepare (sr, p); s.beginBlock ({}); for (int i = 0; i < 4800 * 2 + 2400; ++i) v = lane0(); check (std::abs (v) < 1.0e-6, "vraca se na nulu", v);
        p.probability = 0; s.prepare (sr, p); s.beginBlock ({}); double top = 0; for (int i = 0; i < 48000; ++i) top = std::max (top, std::abs (lane0())); check (top < 1.0e-9, "vjerovatnoca 0", top); a.set (ramp());
    }

    std::puts ("[4] Takt DAW-a");
    {
        auto p = base(); p.sync = true; s.prepare (sr, p); double ppq = 0, bpm = 120; int wrong = 0;
        for (int block = 0; block < 2000; ++block)
        {
            if (block == 700) ppq = 33.1; if (block == 1100) bpm = 87; if (block > 1300 && ppq > 40) ppq -= 4;
            s.beginBlock ({ true, bpm, ppq, true }); lane0();
            const double pos = ppq * 4.0; wrong += s.currentStep() != (int) (std::fmod (pos + 1.0e-9, 16.0));
            for (int i = 1; i < 256; ++i) lane0(); ppq += 256 * bpm / 60 / sr;
        }
        check (wrong <= 2, "korak prati takt kroz skok, loop i tempo", wrong);
        s.beginBlock ({ false, 120, ppq, true }); const double x = lane0(); double y = 0; for (int i = 0; i < 96000; ++i) y = lane0(); check (std::abs (x - y) < 0.05 && s.currentStep() >= 0, "staje sa transportom", y - x);
        s.beginBlock ({}); const int before = s.currentStep(); for (int i = 0; i < 9000; ++i) lane0(); check (s.currentStep() != before, "bez transporta radi slobodno");
        s.restart(); s.beginBlock ({}); lane0(); check (s.currentStep() == 0, "reset", s.currentStep());
    }

    std::puts ("[5] Ponovljivost, Morph i Evolve");
    {
        auto p = base(); p.humanize = 1; p.probability = 0.6; p.evolve = 1; p.swing = 0.7; p.transition = SeqTransition::Smooth; Sequencer t; t.setStores (&a, &b); s.prepare (sr, p); t.prepare (sr, p); s.beginBlock ({}); t.beginBlock ({}); bool same = true, range = true;
        for (int i = 0; i < 480000; ++i) { const double v = lane0(); if (i % 777 == 0) t.beginBlock ({}); same = same && std::abs (v - t.next (0.0)[0]) < 1.0e-12; range = range && std::abs (v) <= 1.0001; } check (same, "ista sekvenca daje isti rezultat"); check (range, "opseg");
        p = base(); p.morph = 0.5; s.prepare (sr, p); s.beginBlock ({}); double v = 0; for (int i = 0; i < 4800 * 7 + 2400; ++i) v = lane0(); check (std::abs (v - 8.0 / 64) < 1.0e-6, "morph na pola", v);
    }

    std::puts ("[6] Alati za obrasce");
    for (std::uint32_t seed = 1; seed < 300; ++seed)
    {
        const LaneSelection lanes { true, true, false, false, false, false }; const auto d = randomizePattern (ramp(), lanes, seed); double lo = 9, hi = -9; int active = 0; bool kept = true, scale = true;
        for (const auto& st : d)
        {
            lo = std::min (lo, (double) st.value[0]); hi = std::max (hi, (double) st.value[0]); active += st.active; kept = kept && std::abs (st.value[2]) < 1.0e-9f;
            const int semi = (int) std::lround (st.value[0] * 30), pc = ((semi % 12) + 12) % 12; scale = scale && std::abs (st.value[0] * 30 - semi) < 1.0e-3 && (pc == 0 || pc == 3 || pc == 5 || pc == 7 || pc == 10);
        }
        check (hi - lo > 0.2 && hi <= 1 && lo >= -1, "nasumicni obrazac ima raspon", hi - lo); check (active >= 16, "dovoljno koraka svira", active); check (kept, "iskljucena traka netaknuta"); check (scale, "cutoff je na pentatonici");
        const auto m = mutatePattern (d, lanes, 16, seed); int changed = 0; for (size_t i = 0; i < 32; ++i) changed += std::abs (m[i].value[0] - d[i].value[0]) > 0 ? 1 : 0; check (changed <= 4, "mutacija je mala", changed);
    }

    std::puts ("[7] U zvuku: iskljucen sekvencer ne mijenja nista, ukljucen mijenja; velicina bloka nije bitna");
    {
        const auto render = [&] (const EngineParams& e, int block)
        {
            FilterEngine eng; eng.setSequences (&a, &b); eng.prepare (sr, e); std::vector<float> L (48000), R; for (size_t i = 0; i < L.size(); ++i) L[i] = (float) (0.2 * std::sin (0.1 * (double) i)); R = L;
            for (size_t i = 0; i < L.size(); i += (size_t) block) { const int n = (int) std::min ((size_t) block, L.size() - i); eng.setParams (e); float* ch[2] { L.data() + i, R.data() + i }; eng.process (ch, 2, n); }
            return L;
        };
        EngineParams e; const auto off = render (e, 256); e.seq = base(); e.seq.run = false; check (render (e, 256) == off, "iskljucen"); e.seq.run = true; const auto on = render (e, 256); check (on != off, "ukljucen"); check (on == render (e, 1) && on == render (e, 1024), "velicina bloka");
        e.resonance = 1; e.driveDb = 24; e.seq.rateHz = 50; e.seq.laneOn.fill (true); e.seq.laneAmount.fill (1.0); a.set (randomizePattern (ramp(), e.seq.laneOn, 5)); bool finite = true; double pk = 0; for (float x : render (e, 128)) { finite = finite && std::isfinite (x); pk = std::max (pk, (double) std::abs (x)); } check (finite && pk < 100, "sve trake pri punoj kolicini", pk);
    }
    std::printf ("\n%d provjera, %d neuspjelih\n", checks, failures);
    return failures > 0 ? 1 : 0;
}
