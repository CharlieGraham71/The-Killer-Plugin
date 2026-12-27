// Turns pads into notes: chord memory (one pad plays a chord) and a tempo-synced arpeggiator. Sits between the MIDI input and the engine.
// While the MPC plays, steps sit on the song's grid; while it is stopped, the arpeggiator starts with the first pad.
#pragma once
#include "xd.h"
namespace xd {
enum ArpMode { A_OFF, A_UP, A_DOWN, A_UPDOWN, A_RANDOM, A_CHORD };
class Player
{
public:
    Engine e;
    void prepare(double r) { sr = r; e.prepare(r); clear(); }
    void clear() { nk = na = 0; offIn = 0; ped = false; pos = 0; restart(); }
    void set(int m, int ch, int oc, float beats, float g, float sw, bool l)
    {
        if ((m != 0) != (mode != 0)) { for (int i = 0; i < nk; ++i) e.noteOff(k[i].note, k[i].ch); stop(); e.sustain(false); ped = false; prune(); restart(); }
        const bool wasHeld = hold(); mode = m; chord = ch; oct = oc; if (std::fabs(beats - step) > 1e-6f) { step = beats; lastK = kNone; } gate = g; swing = (2.f * sw - 1.f) * beats; latch = l; if (wasHeld && !hold()) prune();
    }
    void transport(double b, double ppq, bool play) { e.transport(b, ppq, play); bpm = b > 20 ? b : 120; if (play) pos = ppq; if (play != playing) { playing = play; lastK = kNone; } }
    void noteOn(int n, float vel, int c)
    {
        if (mode && hold()) { bool any = false; for (int i = 0; i < nk; ++i) any |= k[i].down; if (!any) nk = 0; }   // latched: a fresh press starts a new set
        const bool empty = nk == 0; for (int i = 0; i < nk; ++i) if (k[i].note == n && k[i].ch == c) { drop(i); break; }
        if (nk == kMax) drop(0); k[nk++] = {n, vel, c, true};
        if (mode) { if (empty) { idx = 0; if (na == 0 || !playing) restart(); } return; }
        const int m = e.p.mode == POLY ? size(chord) : 1; for (int i = 0; i < m; ++i) { const int q = n + tab(chord)[i]; if (q < 128) e.noteOn(q, vel, c, n); }
    }
    void noteOff(int n, int c)
    {
        for (int i = 0; i < nk; ++i) if (k[i].note == n && k[i].ch == c) { if (mode && hold()) k[i].down = false; else drop(i); break; }
        if (!mode) e.noteOff(n, c);
    }
    void sustain(bool on) { ped = on; if (!mode) e.sustain(on); else if (!hold()) prune(); }   // with the arpeggiator on, the pedal latches it
    void allOff() { nk = na = 0; offIn = 0; ped = false; e.allOff(); }
    void render(float* L, float* R, int n)
    {
        const double spb = 60.0 / bpm * sr;
        while (n > 0)
        {
            int m = n; if (mode && nk) { long long c; const double T = next(c); const int w = (int)std::ceil((T - pos) * spb - 1e-6); if (w <= 0) { fire(c, spb); continue; } m = std::min(m, w); }
            if (offIn > 0) m = std::min(m, offIn); e.render(L, R, m); L += m; R += m; n -= m; pos += m / spb; if (offIn > 0 && (offIn -= m) <= 0) stop();
        }
    }
    static int size(int c) { static const int s[10] = {1, 2, 2, 3, 3, 3, 4, 4, 4, 4}; return s[c < 0 || c > 9 ? 0 : c]; }
    static const int* tab(int c) { static const int t[10][4] = {{0}, {0, 12}, {0, 7}, {0, 4, 7}, {0, 3, 7}, {0, 5, 7}, {0, 4, 7, 11}, {0, 3, 7, 10}, {0, 4, 7, 10}, {0, 3, 10, 14}}; return t[c < 0 || c > 9 ? 0 : c]; }
private:
    static constexpr int kMax = 16; static constexpr long long kNone = -(1LL << 60);
    struct Key { int note; float vel; int ch; bool down; }; struct Act { int note, src, ch; };
    bool hold() const { return latch || ped; }
    void drop(int i) { for (; i + 1 < nk; ++i) k[i] = k[i + 1]; --nk; }
    void prune() { for (int i = nk - 1; i >= 0; --i) if (!k[i].down) drop(i); }
    void restart() { idx = 0; lastK = kNone; if (!playing) pos = 0; }
    void stop() { for (int i = 0; i < na; ++i) e.noteOff(a[i].src, a[i].ch, a[i].note); na = 0; offIn = 0; }
    double at(long long c) const { return (double)c * step + ((c & 1) ? swing : 0.0); }
    double next(long long& c) const { const double tol = std::min(.02, step * .1); c = (long long)std::floor(pos / step) - 1; while (at(c) < pos - tol || c == lastK) ++c; return at(c); }   // a step that fell between two blocks still plays
    void fire(long long c, double spb)
    {
        lastK = c; Key q[kMax * 4]; int m = 0; for (int i = 0; i < nk; ++i) for (int j = 0; j < size(chord); ++j) { const int n = k[i].note + tab(chord)[j]; bool dup = n > 127; for (int z = 0; z < m; ++z) dup |= q[z].note == n; if (dup) continue; int z = m++; while (z > 0 && q[z - 1].note > n) { q[z] = q[z - 1]; --z; } q[z] = {n, k[i].vel, k[i].ch, false}; src[n] = k[i].note; }
        if (!m) return; const int P = m * oct; Act old[8]; int no = na; std::copy(a, a + na, old); const bool tie = gate >= .995f; if (!tie) stop(); na = 0; Act nw[8]; int nn = 0; float vel[8];
        auto add = [&](int i) { int n = q[i % m].note + 12 * (i / m); while (n > 127) n -= 12; for (int z = 0; z < nn; ++z) if (nw[z].note == n) return; if (nn < 8) { vel[nn] = q[i % m].vel; nw[nn++] = {n, src[q[i % m].note], q[i % m].ch}; } };
        switch (mode) { case A_UP: add((int)(idx % P)); break; case A_DOWN: add(P - 1 - (int)(idx % P)); break; case A_UPDOWN: { const int per = std::max(1, 2 * P - 2), i = (int)(idx % per); add(i < P ? i : per - i); break; }
                        case A_RANDOM: { int i = (int)(rng.uni() * P); if (i == lastR && P > 1) i = (i + 1) % P; lastR = i; add(std::min(i, P - 1)); break; } default: for (int j = 0; j < m; ++j) add(j + m * (int)(idx % oct)); }
        ++idx; if (tie) for (int i = 0; i < no; ++i) for (int z = 0; z < nn; ++z) if (old[i].note == nw[z].note) { e.noteOff(old[i].src, old[i].ch, old[i].note); old[i].note = -9; break; }
        for (int z = 0; z < nn; ++z) { e.noteOn(nw[z].note, vel[z], nw[z].ch, nw[z].src); a[na++] = nw[z]; } if (tie) for (int i = 0; i < no; ++i) if (old[i].note >= 0) e.noteOff(old[i].src, old[i].ch, old[i].note);
        offIn = std::max(32, (int)((at(c + 1) - at(c)) * spb * (tie ? 1.02 : gate)));   // a tied note ends just after the next one starts, or by itself if the pads were let go
    }
    double sr = 44100, bpm = 120, pos = 0; float step = .25f, gate = .5f, swing = 0; int mode = 0, chord = 0, oct = 1, nk = 0, na = 0, offIn = 0, lastR = -1; bool latch = false, ped = false, playing = false; long long lastK = kNone, idx = 0; Key k[kMax]; Act a[8]; int src[128] = {}; Rng rng;
};
}
