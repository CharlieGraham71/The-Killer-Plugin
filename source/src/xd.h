// Model X-D sound engine. Original code, no samples.
// per voice:  3 oscillators (cross-mod, hard sync) + sub + noise -> [saturation pre] -> filter (ladder or state-variable) -> [highpass in series or parallel]
//             -> [saturation post] -> amp -> pan.  In HQ all of this runs at twice the sample rate; one half-band filter then brings the mix of voices down.
// then:       chorus -> tape delay -> reverb -> look-ahead limiter
// Slow things (envelopes to filter, LFOs, matrix, pitch) are updated every 16 samples or less and ramped in between.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>
namespace xd {
constexpr int kVoices = 8, kBlock = 16; constexpr float kPi = 3.14159265f;
enum Wave { SAW, SQUARE, TRI, SINE, SHARK, PULSE, SUPER, SYNC };
enum Mode { POLY, LEGATO, RETRIG, UNISON };
enum Src { S_OFF, S_ENV3, S_LFO1, S_LFO2, S_VEL, S_AT, S_WHEEL, S_SLIDE };
enum Dst { D_PITCH, D_PWM, D_CUT, D_RES, D_DRIVE, D_PAN, D_AMP, D_VIB, D_XMOD, D_DET, D_OSC2, D_N };
enum Filt { F_LADDER, F_OTA, F_SEM, F_DIODE, F_MS20 };
inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
inline float tanhF(float x) { x = clampf(x, -3.6f, 3.6f); const float q = x * x; return clampf(x * (135135.f + q * (17325.f + q * (378.f + q))) / (135135.f + q * (62370.f + q * (3150.f + q * 28.f))), -1.f, 1.f); }
inline float sin1(float p) { p -= std::floor(p); float x = p < .25f ? p : p < .75f ? .5f - p : p - 1.f; const float q = x * x; return x * (6.2831853f + q * (-41.341702f + q * (81.605249f + q * (-76.7058597f + q * 42.0586940f)))); }   // sine of a phase 0..1
inline float blep(float p, float dt) { if (p < dt) { p /= dt; return p + p - p * p - 1.f; } if (p > 1.f - dt) { p = (p - 1.f) / dt; return p * p + p + p + 1.f; } return 0.f; }
inline float blamp(float p, float dt) { if (p < dt) { p = p / dt - 1.f; return -p * p * p * dt / 3.f; } if (p > 1.f - dt) { p = (p - 1.f) / dt + 1.f; return p * p * p * dt / 3.f; } return 0.f; }
inline float wrap(float p) { return p - std::floor(p); }
struct Rng { uint32_t s = 0x9e3779b9u; float uni() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float)(s >> 8) * (1.f / 16777216.f); } float bi() { return uni() * 2.f - 1.f; } };
inline float hash(uint32_t k) { k *= 0x9e3779b1u; k ^= k >> 15; k *= 0x85ebca77u; k ^= k >> 13; k *= 0xc2b2ae3du; k ^= k >> 16; return (float)(k >> 8) * (2.f / 16777216.f) - 1.f; }

struct Params
{
    float volume = .7f, cutoff = 2000, reso = .2f, fenv = .3f, drive = .2f, sub = 0, detune = .3f, drift = .2f;
    int wave[3] = {0, 0, 0}, oct[3] = {0, 0, 0}; float fine[3] = {}, mix[3] = {.8f, .6f, .4f}; int subWave = 0, noiseType = 0; float noise = 0, shape = .5f;
    int ftype = 0, jhpf = 0, chMode = 4; float accent = 0; bool dco = false, choNoise = false;   // ftype: see Filt; jhpf 0-3; chMode 0 off, 1-3 Juno I, II, I+II, 4 ensemble
     float key = .3f, slope = 0, pan = 0;
    float env[3][4] = {{.003f, .3f, .7f, .2f}, {.003f, .3f, .3f, .2f}, {.003f, .3f, .3f, .2f}};   // amp, filter, mod: A D S R
    int mode = 0, uni = 5; float spread = .7f, glide = 0;
    int lwave[2] = {0, 0}; float lrate[2] = {5, .5f}, lbeats[2] = {0, 0}, lfade[2] = {0, 0};
    int msrc[6] = {}, mdst[6] = {}; float mamt[6] = {}, vibRate = 5.5f; bool mpe = false; float bendRange = 2, velAmp = .5f, velFil = .2f, fm = 0;
    float satAmt = 0, satMix = 1; int satType = 0, satPost = 0; float choMix = 0, choRate = .6f, choDepth = .5f, choWidth = 1;
    float dlyBeats = .75f, dlyMs = 350, dlyFb = .35f, dlyMix = 0; int dlyPing = 0; float dlyLo = 150, dlyHi = 6000, dlyWow = .2f;
    int os = 2; float xmod = 0, bass = 0, hpCut = 120, grit = 0, space = 0; bool sync2 = false; int route = 0;   // route: 0 one filter, 1 into the highpass, 2 beside it
    int revType = 0; float revPre = 20, revDecay = 2.5f, revDamp = .4f, revMix = 0, revSize = .7f, revWidth = 1, revLo = 120;
};

// Brings a stereo signal from twice the rate down to the normal rate: 63-tap half-band filter, flat to 19 kHz, over 70 dB down where it would fold back.
struct Half
{
    float h[16], bL[128], bR[128]; int w = 0;
    Half() { double sum = 0, c[16]; auto bes = [](double x) { double r = 1, k = 1; for (int i = 1; i < 25; ++i) { k *= x / (2 * i); r += k * k; } return r; }; for (int i = 0; i < 16; ++i) { const double n = 2 * i + 1, u = n / 32.0; c[i] = std::sin(3.14159265358979 * n * .5) / (3.14159265358979 * n) * bes(7.2 * std::sqrt(1 - u * u)) / bes(7.2); sum += 2 * c[i]; } for (int i = 0; i < 16; ++i) h[i] = (float)(c[i] * .5 / sum); clear(); }
    void clear() { std::memset(bL, 0, sizeof bL); std::memset(bR, 0, sizeof bR); }
    void put(float l, float r) { bL[w] = bL[w + 64] = l; bR[w] = bR[w + 64] = r; w = (w + 1) & 63; }
    void get(float& l, float& r) const { const float* a = bL + w + 32; const float* b = bR + w + 32; float x = .5f * a[0], y = .5f * b[0]; for (int i = 0; i < 16; ++i) { const int k = 2 * i + 1; if (k < 32) { x += h[i] * (a[k] + a[-k]); y += h[i] * (b[k] + b[-k]); } } l = x; r = y; }
};
// Transparent below -4 dB, a soft knee above that, never above -0.4 dB. Looks 64 samples (1.5 ms) ahead, so peaks are turned down before they arrive instead of being clipped.
struct Limiter
{
    static constexpr int N = 64; float dL[N], dR[N], g[N]; float qv[N]; int qi[N]; int qh = 0, qn = 0, w = 0, t = 0; float env = 1, rel = .0003f; double sum = N;
    void prepare(float sr) { rel = 1.f - std::exp(-1.f / (.09f * sr)); clear(); }
    void clear() { for (int i = 0; i < N; ++i) { dL[i] = dR[i] = 0; g[i] = 1; } qh = qn = w = 0; t = 0; env = 1; sum = N; }
    void run(float& l, float& r)
    {
        const float pk = std::max(std::fabs(l), std::fabs(r)), T = .63f, C = .955f, need = pk <= T ? 1.f : (T + (C - T) * tanhF((pk - T) / (C - T))) / pk;
        while (qn && qv[(qh + qn - 1) & (N - 1)] >= need) --qn; if (qn && t - qi[qh] >= N) { qh = (qh + 1) & (N - 1); --qn; } const int e = (qh + qn++) & (N - 1); qv[e] = need; qi[e] = t++;
        const float m = qv[qh]; env = std::min(m, env + rel * (1.f - env)); sum += env - g[w]; g[w] = env; dL[w] = l; dR[w] = r; w = (w + 1) & (N - 1); if (w == 0) { sum = 0; for (float x : g) sum += x; if (t > 1 << 30) { for (int i = 0; i < qn; ++i) qi[(qh + i) & (N - 1)] -= t - N; t = N; } }
        const float a = (float)(sum / N); l = clampf(dL[w] * a, -.99f, .99f); r = clampf(dR[w] * a, -.99f, .99f);
    }
};

struct Env   // analogue-style curves; retriggers from wherever it is, so stolen notes never click
{
    int st = 0; float v = 0;
    void on() { st = 1; } void off() { if (st) st = 4; } bool active() const { return st != 0; }
    void set(const float* p, float sr) { a = 1.f - std::exp(-1.6f / (std::max(.0008f, p[0]) * sr)); d = 1.f - std::exp(-4.f / (std::max(.002f, p[1]) * sr)); s = p[2]; r = 1.f - std::exp(-4.6f / (std::max(.003f, p[3]) * sr)); }
    float run(int n)
    {
        for (int i = 0; i < n; ++i) switch (st)
        {
            case 1: v += a * (1.253f - v); if (v >= 1.f) { v = 1.f; st = 2; } break;
            case 2: v += d * (s - v); break;
            case 4: v += r * (-.0008f - v); if (v <= 0.f) { v = 0; st = 0; } break;
            default: return v;
        }
        return v;
    }
    float a = .01f, d = .001f, s = .5f, r = .001f;
};

struct Voice
{
    int note = -1; bool held = false; float vel = 0, uniPos = 0; uint32_t age = 0; float pitch = 60, target = 60; int ch = 0; int src = -1; float bl = 0, jh = 0, m1 = 0, m2 = 0, h1 = 0, h2 = 0, panPos = 0; float press = 0, pressT = 0, nb = 0, nbT = 0, sl = 0, slT = 0;   // this note's own pressure, bend and slide
    Env env[3]; float time = 0;
    float ph[3] = {}, sp[3][5] = {}, sph = 0; float drP = 0, drC = 0, dtP = 0, dtC = 0, offP = 0, offC = 0; int drN = 0;
    float s1 = 0, s2 = 0, s3 = 0, s4 = 0, i1 = 0, i2 = 0, xPrev = 0, ampL = 0, ampR = 0, g = .1f, k = 0, drv = 1, sat = 0, shp = .5f; float p0 = 0, p1 = 0, p2 = 0, ck = 0, dc = 0, dcx = 0; Rng rng;
    void clear() { s1 = s2 = s3 = s4 = i1 = i2 = xPrev = bl = jh = m1 = m2 = h1 = h2 = ampL = ampR = p0 = p1 = p2 = ck = dc = dcx = 0; for (auto& e : env) { e.st = 0; e.v = 0; } note = -1; held = false; press = pressT = nb = nbT = sl = slT = 0; }
};

class Engine
{
public:
    Params p;
    void prepare(double sampleRate)
    {
        sr = (float)sampleRate; for (int i = 0; i < kVoices; ++i) { v[i].rng.s = 0x1234567u * (uint32_t)(i * 2 + 3); v[i].offP = v[i].rng.bi(); v[i].offC = v[i].rng.bi(); for (int o = 0; o < 3; ++o) { v[i].ph[o] = v[i].rng.uni(); for (float& s : v[i].sp[o]) s = v[i].rng.uni(); } }
        const size_t dn = (size_t)(sr * 2.6f) + 64; dl.assign(dn, 0); dr.assign(dn, 0); ch.assign(kCho * 2, 0); pre.assign((size_t)(sr * .26f) + 8, 0);
        const float base[8] = {.0297f, .0371f, .0411f, .0437f, .0503f, .0561f, .0617f, .0683f}; for (int i = 0; i < 8; ++i) { flen[i] = base[i] * sr; fd[i].assign((size_t)(flen[i] * 1.5f) + 64, 0); }
        const float ap[4] = {.0047f, .0036f, .0127f, .0093f}; for (int i = 0; i < 4; ++i) apb[i].assign((size_t)(ap[i] * sr) + 1, 0);
        lim.prepare(sr); reset(); snap = true;
    }
    void reset()
    {
        for (auto& x : v) x.clear(); for (auto* b : {&dl, &dr, &ch, &pre}) std::fill(b->begin(), b->end(), 0.f); for (auto& b : fd) std::fill(b.begin(), b.end(), 0.f); for (auto& b : apb) std::fill(b.begin(), b.end(), 0.f);
        nHeld = 0; bendV = 0; wheel = at = atS = slAll = 0; revWas = false; jph = cl2 = cr2 = 0; swG = 1; vph = 0; clearNotes(); lim.clear(); half.clear(); dw = cw = pw = 0; for (int& x : fw) x = 0; for (int& x : aw) x = 0; std::memset(flp, 0, sizeof flp); fhp = fhp2 = hpL = hpR = 0; dlpL = dlpR = dhpL = dhpR = 0; clpL = clpR = 0; snap = true;
    }
    void transport(double b, double ppq, bool playing) { bpm = (float)(b > 20 ? b : 120); if (playing) for (int i = 0; i < 2; ++i) if (p.lbeats[i] > 0) { const double c = ppq / p.lbeats[i]; lcyc[i] = (uint32_t)(int64_t)std::floor(c); lph[i] = (float)(c - std::floor(c)); } }
    void bend(float x) { bendV = x; } void setWheel(float x) { wheel = x; } void setAt(float x) { at = x; }
    void setPoly(int n, float x) { poly[n & 127] = x; }                                                              // pressure of one pad or key
    void setChannel(int c, float press, float bendSt, float slide) { c &= 15; cPress[c] = press; cBend[c] = bendSt; cSlide[c] = slide; }   // MPE: one note per channel
    void setSlideAll(float x) { slAll = x; }   // CC 74 without MPE
    void clearNotes() { for (float& x : poly) x = 0; for (int c = 0; c < 16; ++c) cPress[c] = cBend[c] = cSlide[c] = 0; }
    void sustain(bool on) { pedal = on; if (!on) { for (auto& x : v) if (x.env[0].active() && !x.held) for (auto& e : x.env) if (e.st != 4) e.off(); } }
    void allOff() { nHeld = 0; pedal = false; for (auto& x : v) { x.held = false; for (auto& e : x.env) e.off(); } }
    void noteOn(int n, float vel, int c = 0, int src = -1)
    {
        if (src < 0) src = n; for (int i = 0; i < nHeld; ++i) if (held[i] == n && same(i, src, c)) { drop(i); break; }
        if (nHeld == 32) drop(0); held[nHeld] = n; hsrc[nHeld] = src; hch[nHeld++] = c;
        if (p.mode == POLY)
        {
            int b = -1; for (int i = 0; i < kVoices; ++i) if (v[i].note == n && v[i].src == src && (!p.mpe || v[i].ch == c) && v[i].env[0].active()) { b = i; break; }
            if (b < 0) for (int k = 0; k < kVoices; ++k) { int i = (next + k) % kVoices; if (!v[i].env[0].active()) { b = i; break; } }
            if (b < 0) { float lo = 9; for (int i = 0; i < kVoices; ++i) if (!v[i].held && v[i].env[0].v < lo) { lo = v[i].env[0].v; b = i; } }
            if (b < 0) { uint32_t old = 0; for (int i = 0; i < kVoices; ++i) if (clock - v[i].age >= old) { old = clock - v[i].age; b = i; } }
            next = (b + 1) % kVoices; v[b].src = src; static const float pp[kVoices] = {0, -.6f, .6f, -.3f, .3f, -1, 1, .15f}; v[b].panPos = pp[b]; start(v[b], n, vel, 0, true, lastPitch, c); lastPitch = (float)n;
        }
        else mono(n, vel, c, src, p.mode != LEGATO || nHeld == 1 || !v[0].env[0].active() || v[0].env[0].st == 4);
    }
    void noteOff(int src, int c = 0, int note = -1)   // releases what this key started; with note, only that one
    {
        auto hit = [&](int i) { return same(i, src, c) && (note < 0 || held[i] == note); };
        const bool top = nHeld && hit(nHeld - 1); for (int i = nHeld - 1; i >= 0; --i) if (hit(i)) drop(i);
        if (p.mode == POLY) { for (auto& x : v) if (x.src == src && (note < 0 || x.note == note) && (!p.mpe || x.ch == c) && x.held) release(x); }
        else if (nHeld == 0) { for (auto& x : v) if (x.held) release(x); }
        else if (top) mono(held[nHeld - 1], v[0].vel, hch[nHeld - 1], hsrc[nHeld - 1], false);
        if (note < 0) poly[src & 127] = 0;   // a ringing note keeps its last pressure (see follow())
    }
    void render(float* L, float* R, int n)   // adds nothing outside L/R; n up to any size
    {
        while (n > 0) { const int m = std::min(n, kBlock); chunk(L, R, m); L += m; R += m; n -= m; }
    }
private:
    static constexpr int kCho = 4096;
    bool same(int i, int src, int c) const { return hsrc[i] == src && (!p.mpe || hch[i] == c); }
    void drop(int i) { for (int j = i; j + 1 < nHeld; ++j) { held[j] = held[j + 1]; hch[j] = hch[j + 1]; hsrc[j] = hsrc[j + 1]; } --nHeld; }
    void follow(Voice& x) { if (!x.held) return; x.pressT = std::max(poly[x.src & 127], cPress[x.ch]); x.nbT = cBend[x.ch]; x.slT = cSlide[x.ch]; }   // stops at note-off, so a new note on the same pad or channel cannot disturb the old one's tail
    void release(Voice& x) { x.held = false; if (!pedal) for (auto& e : x.env) e.off(); }
    void start(Voice& x, int n, float vel, float pos, bool trig, float from, int c)
    {
        x.note = n; x.ch = c & 15; x.held = true; follow(x); if (trig && (p.mode == POLY || !x.env[0].active())) { x.press = x.pressT; x.nb = x.nbT; x.sl = x.slT; } x.target = (float)n; x.uniPos = pos; x.age = ++clock;
        if (trig) { x.vel = vel; if (!x.env[0].active()) { x.s1 = x.s2 = x.s3 = x.s4 = x.i1 = x.i2 = x.xPrev = x.bl = x.jh = x.m1 = x.m2 = x.h1 = x.h2 = 0; x.pitch = p.glide > .001f ? from : (float)n; x.shp = p.shape; if (p.dco) { x.ph[0] = x.ph[1] = x.ph[2] = x.sph = 0; for (int o = 0; o < 3; ++o) for (int j = 0; j < 5; ++j) x.sp[o][j] = .2f * j; } }
                    else if (p.mode == POLY) x.pitch = p.glide > .001f ? from : (float)n; for (auto& e : x.env) e.on(); x.time = 0; }
        if (p.glide <= .001f) x.pitch = (float)n;
    }
    void mono(int n, float vel, int chan, int src, bool trig)
    {
        const int c = p.mode == UNISON ? std::max(2, std::min(kVoices, p.uni)) : 1;
        for (int i = 0; i < kVoices; ++i) { if (i < c) { v[i].src = src; v[i].panPos = 0; start(v[i], n, vel, c > 1 ? 2.f * i / (c - 1) - 1.f : 0.f, trig || !v[i].env[0].active(), lastPitch, chan); } else if (v[i].env[0].active()) { v[i].held = false; for (auto& e : v[i].env) if (e.st != 4) e.off(); } }
        lastPitch = (float)n;
    }
    static float lfoWave(int w, float ph, uint32_t c, uint32_t seed)
    {
        switch (w) { case 0: return sin1(ph); case 1: return ph < .25f ? 4 * ph : ph < .75f ? 2 - 4 * ph : 4 * ph - 4; case 2: return 1 - 2 * ph; case 3: return ph < .5f ? 1.f : -1.f; case 4: return hash(c + seed);
                     default: { const float a = hash(c + seed), b = hash(c + 1 + seed), t = ph * ph * (3 - 2 * ph); return a + (b - a) * t; } }
    }
    template <int W> static inline float osc(float& ph, float dt, float w, float pm) { ph += dt; if (ph >= 1.f) ph -= 1.f; return val<W>(pm != 0.f ? wrap(ph + pm) : ph, dt, w); }
    template <int W> static inline float val(float q, float dt, float w)   // the wave at phase q, with its corners smoothed for a phase step of dt
    {
        if (W == SAW) return 2.f * q - 1.f - blep(q, dt);
        if (W == SQUARE) return (q < .5f ? 1.f : -1.f) + blep(q, dt) - blep(q < .5f ? q + .5f : q - .5f, dt);
        if (W == TRI) return tri(q, dt);
        if (W == SINE) return sin1(q);
        if (W == SHARK) return .62f * tri(q, dt) + .5f * (2.f * q - 1.f - blep(q, dt));
        if (W == PULSE) { float q2 = q + 1.f - w; if (q2 >= 1.f) q2 -= 1.f; return (q < w ? 1.f : -1.f) + blep(q, dt) - blep(q2, dt) - (2.f * w - 1.f); }
        // SYNC: a saw at w times the pitch, restarted on every cycle of the note
        const float r = 1.f + 3.6f * w, x = q * r, ds = std::min(.5f, dt * r); const int c = (int)x, last = (int)r; const float f = x - (float)c, end = r - (float)last; float y = 2.f * f - 1.f;
        if (c > 0 && f < ds) y -= blep(f, ds); if (c < last && f > 1.f - ds) y -= blep(f, ds); y -= end * blep(q, dt); return y;
    }
    // Oscillator 2 restarted by every cycle of oscillator 1 (phase p1, step d1). The jump is smoothed over the samples on both sides of it.
    template <int W> static void hard(float* o, int n, float& ph, float p1, float d1, float dt, float w, float g, const float* pm)
    {
        const float tiny = 1e-9f; for (int i = 0; i < n; ++i)
        {
            const float m = pm ? pm[i] : 0.f; p1 += d1; ph += dt; if (ph >= 1.f) ph -= 1.f; float y; auto at = [&](float q) { return val<W>(std::max(1e-6f, wrap(q + m)), tiny, w); };
            if (p1 >= 1.f) { p1 -= 1.f; const float t = p1 / d1, J = at(0) - at(wrap(ph - t * dt)); ph = t * dt; y = at(ph) + .5f * J * blep(p1, d1); }
            else if (p1 > 1.f - d1) { const float t = (1.f - p1) / d1, J = at(0) - at(wrap(ph + t * dt)); y = at(ph) + .5f * J * blep(p1, d1); }
            else y = val<W>(m != 0.f ? wrap(ph + m) : ph, dt, w);
            o[i] += g * y;
        }
    }
    void hardSync(Voice& x, float* o, int n, float p1, float d1, float hz, float w, float g, const float* pm)
    {
        const float dt = clampf(hz / vs, 1e-6f, .45f); float& ph = x.ph[1];
        switch (p.wave[1])
        {
            case SQUARE: hard<SQUARE>(o, n, ph, p1, d1, dt, w, g * .8f, pm); break; case TRI: hard<TRI>(o, n, ph, p1, d1, dt, w, g * 1.15f, pm); break; case SINE: hard<SINE>(o, n, ph, p1, d1, dt, w, g * 1.1f, pm); break;
            case SHARK: hard<SHARK>(o, n, ph, p1, d1, dt, w, g, pm); break; case PULSE: hard<PULSE>(o, n, ph, p1, d1, dt, clampf(w, .04f, .96f), g * .8f, pm); break; case SYNC: hard<SYNC>(o, n, ph, p1, d1, dt, clampf(w, 0.f, 1.f), g, pm); break;
            default: hard<SAW>(o, n, ph, p1, d1, dt, w, g, pm);
        }
    }
    static inline float tri(float q, float dt) { float t = q < .5f ? 4.f * q - 1.f : 3.f - 4.f * q; return t + 4.f * (blamp(q, dt) - blamp(q < .5f ? q + .5f : q - .5f, dt)) ; }
    template <int W> static void run(float* o, int n, float& ph, float dt, float w, float g, const float* fm, float fa) { if (fm) for (int i = 0; i < n; ++i) o[i] += g * osc<W>(ph, dt, w, fa * fm[i]); else for (int i = 0; i < n; ++i) o[i] += g * osc<W>(ph, dt, w, 0.f); }
    void oscil(Voice& x, int k, float* o, int n, float hz, float w, float g, const float* fm, float fa)
    {
        const float dt = clampf(hz / vs, 1e-6f, .45f); float& ph = x.ph[k];
        switch (p.wave[k])
        {
            case SAW: run<SAW>(o, n, ph, dt, w, g, fm, fa); break; case SQUARE: run<SQUARE>(o, n, ph, dt, w, g * .8f, fm, fa); break; case TRI: run<TRI>(o, n, ph, dt, w, g * 1.15f, fm, fa); break;
            case SINE: run<SINE>(o, n, ph, dt, w, g * 1.1f, fm, fa); break; case SHARK: run<SHARK>(o, n, ph, dt, w, g, fm, fa); break; case PULSE: run<PULSE>(o, n, ph, dt, clampf(w, .04f, .96f), g * .8f, fm, fa); break;
            case SYNC: run<SYNC>(o, n, ph, dt, clampf(w, 0.f, 1.f), g, fm, fa); break;
            default: { static const float dtn[5] = {0, -.56f, .61f, -1.f, .97f}, lv[5] = {.62f, .42f, .42f, .36f, .36f}; const float s = .004f + .030f * vDet; for (int j = 0; j < 5; ++j) run<SAW>(o, n, x.sp[k][j], std::min(.45f, dt * (1.f + s * dtn[j])), w, g * lv[j], fm, fa); }
        }
    }
    inline float saturate(float x, float a) const   // a 0..1; type 0 tape, 1 wavefolder, 2 both
    {
        float y = x; if (p.satType != 1) { const float d = 1.f + 9.f * a * a + 3.f * a; y = tanhF(y * d + .12f * a) - .12f * a; y *= 1.f / (1.f + 1.1f * a) * (1.f + .35f * a); }
        if (p.satType != 0) y = sin1(clampf(y, -4.f, 4.f) * (.16f + 1.05f * a)) * (1.f - .25f * a);
        return x + (y - x) * sSatMix;
    }
    void chunk(float* L, float* R, int n)
    {
        // ---- shared slow values
        if (snap) fT = p.ftype; const bool sw = fT != p.ftype; if (sw && swG <= .01f) { fT = p.ftype; for (auto& x : v) x.s1 = x.s2 = x.s3 = x.s4 = x.i1 = x.i2 = x.m1 = x.m2 = x.bl = 0; } swG = clampf(swG + (fT != p.ftype ? -.25f : .25f), 0.f, 1.f);   // changing the filter model: a 1.5 ms dip instead of a click
        jhC = sJh > 2.f ? 1.f - std::exp(-2.f * kPi * std::exp2(sJh) / sr / (p.os == 1 ? 1.f : 2.f)) : 0.f;
        const int os = p.os == 1 ? 1 : 2; if (os != lastOs) { lastOs = os; half.clear(); for (auto& x : v) x.xPrev = 0; } vs = sr * (float)os;
        const float sm = snap ? 1.f : (float)n / ((float)n + .012f * sr); wOut0 = 1.f - sSer - .2f * sPar; wHp0 = sSer + .8f * sPar; grit0 = sGrit; for (auto t : {std::pair<float*, float>(&sCut, std::log2(p.cutoff)), {&sRes, p.reso}, {&sFenv, p.fenv}, {&sGrit, p.grit}, {&sSpace, p.space}, {&sDrive, p.drive + .5f * p.grit * (1.f - p.drive)}, {&sSat, p.satAmt}, {&sSlope, p.slope}, {&sPan, p.pan}, {&sSub, p.sub + .4f * p.grit}, {&sNoise, p.noise}, {&sM0, p.mix[0]}, {&sM1, p.mix[1]}, {&sM2, p.mix[2]}, {&sFm, p.fm}, {&sXm, p.xmod}, {&sBass, p.bass}, {&sHp, std::log2(p.hpCut)}, {&sJh, p.jhpf == 1 ? 7.81f : p.jhpf == 2 ? 8.41f : p.jhpf == 3 ? 9.49f : 1.f}, {&sSer, p.route == 1 ? 1.f : 0.f}, {&sPar, p.route == 2 ? 1.f : 0.f}, {&sDet, p.detune}, {&sSpread, p.spread}, {&sKey, p.key}, {&sSatMix, p.satMix}, {&sFine[0], p.dco ? 100.f * std::round(p.fine[0] * .01f) : p.fine[0]}, {&sFine[1], p.dco ? 100.f * std::round(p.fine[1] * .01f) : p.fine[1]}, {&sFine[2], p.dco ? 100.f * std::round(p.fine[2] * .01f) : p.fine[2]}}) *t.first += (t.second - *t.first) * sm;
        if (snap) for (auto& x : v) x.shp = p.shape;
        float lf[2]; for (int i = 0; i < 2; ++i) { lf[i] = lfoWave(p.lwave[i], lph[i], lcyc[i], 77u + 991u * (uint32_t)i); const float hz = p.lbeats[i] > 0 ? bpm / 60.f / p.lbeats[i] : p.lrate[i]; lph[i] += hz * n / sr; while (lph[i] >= 1.f) { lph[i] -= 1.f; ++lcyc[i]; } if (p.lwave[i] >= 3 && p.lwave[i] != 5) { lsm[i] += (lf[i] - lsm[i]) * ((float)n / ((float)n + .0015f * sr)); lf[i] = lsm[i]; } }
        vph += p.vibRate * n / sr; vph -= std::floor(vph); vib = sin1(vph); prK = (float)n / ((float)n + .010f * sr); atS += (at - atS) * prK;
        const float gl = p.glide > .001f ? 1.f - std::exp(-(float)n / (p.glide * .32f * sr)) : 1.f;
        float mL[kBlock * 2] = {}, mR[kBlock * 2] = {}; { const float fh = std::min(std::exp2(sHp), .45f * sr); gH = std::tan(kPi * fh / vs); aH = 1.f / (1.f + gH * (gH + 1.4142f)); }
        for (int vi = 0; vi < kVoices; ++vi) { Voice& x = v[vi]; if (x.env[0].active()) voice(x, mL, mR, n, os, lf, gl); }
        if (os == 2) for (int i = 0; i < n; ++i) { half.put(mL[2 * i], mR[2 * i]); half.put(mL[2 * i + 1], mR[2 * i + 1]); half.get(mL[i], mR[i]); }
        eCho = p.choMix + .55f * sSpace * (1.f - p.choMix); eDly = p.dlyMix + .32f * sSpace * (1.f - p.dlyMix); eRev = p.revMix + .5f * sSpace * (1.f - p.revMix); if (sSpace < 1e-4f) { eCho = p.choMix; eDly = p.dlyMix; eRev = p.revMix; }
        effects(mL, mR, L, R, n); snap = false;
    }
    void voice(Voice& x, float* mL, float* mR, int n, int os, const float* lf, float gl)
    {
        const int N = n * os; const float inv = 1.f / (float)N;   // N: samples at the voice rate vs
        for (int i = 0; i < 3; ++i) x.env[i].set(p.env[i], sr);
        const float e0 = x.env[0].v, e1 = x.env[0].run(n), ef = x.env[1].run(n), em = x.env[2].run(n); x.time += n / sr;
        // drift: a fixed offset per voice plus a slow wander
        if (--x.drN <= 0) { x.drN = 40 + (int)(x.rng.uni() * 160); x.dtP = x.rng.bi(); x.dtC = x.rng.bi(); } x.drP += (x.dtP - x.drP) * .012f; x.drC += (x.dtC - x.drC) * .012f;
        const float drift = p.dco ? 0.f : p.drift, acc = p.ftype == F_DIODE ? p.accent * clampf((x.vel - .5f) * 2.2f, 0.f, 1.f) : 0.f;   // DCO: no drift at all. Accent: hard hits on the diode filter
        const float cents = drift * drift * (9.f * x.offP + 16.f * x.drP) + drift * 1.5f * x.offP, co = drift * (.10f * x.offC + .16f * x.drC);
        float d[D_N] = {}; follow(x); x.press += (x.pressT - x.press) * prK; x.sl += (x.slT - x.sl) * prK; x.nb += (x.nbT - x.nb) * std::min(1.f, prK * 3.f);
        for (int s = 0; s < 6; ++s) { float a; switch (p.msrc[s]) { case S_ENV3: a = em; break; case S_LFO1: a = lf[0] * fade(x, 0); break; case S_LFO2: a = lf[1] * fade(x, 1); break; case S_VEL: a = x.vel; break; case S_AT: a = std::max(atS, x.press); break; case S_SLIDE: a = p.mpe ? x.sl : slAll; break; case S_WHEEL: a = wheel; break; default: continue; } d[p.mdst[s]] += a * p.mamt[s]; }
        const float det = vDet = clampf(sDet + d[D_DET], 0.f, 1.f), pm = d[D_PITCH]; x.pitch += (x.target - x.pitch) * gl; const float note = x.pitch + bendV * p.bendRange + x.nb + vib * clampf(d[D_VIB], -1.f, 1.f) + 24.f * pm * std::fabs(pm) + .01f * cents + x.uniPos * det * det * .55f + x.uniPos * det * .04f, hz = 440.f * std::exp2((note - 69.f) * (1.f / 12.f));
        const float w0 = x.shp, w1 = clampf(p.shape + .5f * d[D_PWM], .03f, .97f), w = x.shp = w0 + (w1 - w0) * std::min(1.f, .25f + 1.f / n);
        float o3[kBlock * 2] = {}, o1[kBlock * 2] = {}, pmb[kBlock * 2], b[kBlock * 2] = {}; float f[3]; for (int k = 0; k < 3; ++k) f[k] = hz * std::exp2((float)p.oct[k] + sFine[k] * (1.f / 1200.f)); f[1] *= std::exp2(2.f * d[D_OSC2]);
        const float xm = clampf(sXm + d[D_XMOD], 0.f, 1.f), xa = xm * xm * 1.3f, fa = sFm * sFm * 1.1f; const bool fm = sFm > .002f, xo = xm > .004f;   // cross-mod moves the phase, so it goes through zero and never detunes the note
        if (sM2 > .0005f || fm) { oscil(x, 2, o3, N, f[2], w, 1.f, nullptr, 0); if (sM2 > .0005f) for (int i = 0; i < N; ++i) b[i] = o3[i] * sM2; }
        const float p1 = x.ph[0], d1 = clampf(f[0] / vs, 1e-6f, .45f); const bool run0 = sM0 > .0005f || xo;
        if (run0) { if (xo) { oscil(x, 0, o1, N, f[0], w, 1.f, fm ? o3 : nullptr, fa); for (int i = 0; i < N; ++i) b[i] += o1[i] * sM0; } else oscil(x, 0, b, N, f[0], w, sM0, fm ? o3 : nullptr, fa); }
        if (p.sync2 && (!run0 || p.wave[0] == SUPER)) x.ph[0] = wrap(p1 + (float)N * d1);
        if (sM1 > .0005f)
        {
            const bool md = fm || xo; if (md) for (int i = 0; i < N; ++i) pmb[i] = fa * o3[i] + xa * o1[i];
            if (p.sync2) hardSync(x, b, N, p1, d1, f[1], w, sM1, md ? pmb : nullptr); else oscil(x, 1, b, N, f[1], w, sM1, md ? pmb : nullptr, 1.f);
        }
        if (sSub > .0005f) { const float dt = clampf(hz * (p.subWave & 1 ? .25f : .5f) / vs, 1e-6f, .4f); if (p.subWave < 2) run<SQUARE>(b, N, x.sph, dt, 0, sSub * .85f, nullptr, 0); else run<SINE>(b, N, x.sph, dt, 0, sSub * 1.35f, nullptr, 0); }
        if (sNoise > .0005f) { const float wg = os == 2 ? 1.41421f : 1.f, cd = os == 2 ? .92736f : .86f; for (int i = 0; i < N; ++i)
        {
            float r = x.rng.bi(); if (p.noiseType == 1) { x.p0 = .99765f * x.p0 + r * .0990460f; x.p1 = .963f * x.p1 + r * .2965164f; x.p2 = .57f * x.p2 + r * 1.0526913f; r = (x.p0 + x.p1 + x.p2 + r * .1848f) * .32f; }
            else if (p.noiseType == 2) { const float u = x.rng.uni(); x.ck = x.ck * cd + (u < .0011f * 44100.f / vs ? r * 3.2f : 0.f); r = x.ck + r * .035f * wg; } else r *= wg; b[i] += r * sNoise * .8f;
        } }
        // ---- filter: two passes per normal sample (one per voice sample in HQ)
        const float oct = clampf(sCut + 6.5f * sFenv * ef * (1.f + .55f * acc) * (1.f - p.velFil * (1.f - x.vel)) + sKey * (note - 60.f) * (1.f / 12.f) + co + 5.f * d[D_CUT], 4.0f, 14.6f), fc = std::min(std::exp2(oct), sr * .47f);
        const float res = clampf(sRes + d[D_RES] + .15f * acc, 0.f, 1.f), drv = clampf(sDrive + d[D_DRIVE], 0.f, 1.f), g1 = std::tan(kPi * std::min(fc, .47f * sr) / ((float)(2 * os) * sr)) * (fT == F_DIODE ? .8367f : 1.f), rr = res * (2.f - res), k1 = fT == F_SEM ? 2.f - 1.95f * std::pow(res, .7f) : fT == F_DIODE ? 16.6f * rr + 3.6f * std::pow(res, 10.f) : fT == F_MS20 ? 1.85f * rr + .33f * std::pow(res, 6.f) : fT == F_OTA ? 3.7f * rr + .75f * std::pow(res, 10.f) : 3.6f * rr + 1.5f * std::pow(res, 10.f), dr1 = 1.f + 1.2f * drv + 6.8f * drv * drv;
        if (e0 <= 0.f && x.time < .003f) { x.g = g1; x.k = k1; x.drv = dr1; } const float dg = (g1 - x.g) * inv, dk = (k1 - x.k) * inv, dd = (dr1 - x.drv) * inv; float g = x.g, k = x.k, dv = x.drv; const float sl = sSlope, sat = sSat;
        // ---- amp and pan
        const float amp = swG * (1.f + .7f * acc) * e1 * (1.f - p.velAmp * (1.f - x.vel)) * clampf(1.f + d[D_AMP], 0.f, 2.f), pan = clampf(sPan + d[D_PAN] + (x.uniPos + .6f * x.panPos) * sSpread, -1.f, 1.f), a = (pan + 1.f) * .125f, un = p.mode == UNISON ? 1.f / std::sqrt((float)std::max(2, p.uni)) * 1.15f : 1.f; const float aL = amp * un * sin1(a + .25f) * 1.18f, aR = amp * un * sin1(a) * 1.18f, sL = (aL - x.ampL) * inv, sR = (aR - x.ampR) * inv; float gL = x.ampL, gR = x.ampR;
        const bool satOn = sat > .002f, prS = satOn && !p.satPost, poS = satOn && p.satPost; const float in = .42f;
        float m1 = 0, m2 = 0, m3 = 0, m4 = 0; { const float q = sl * 3.f; if (q < 1) { m4 = 1 - q; m3 = q; } else if (q < 2) { m3 = 2 - q; m2 = q - 1; } else { m2 = 3 - q; m1 = q - 2; } }
const float lp = sl < .3333f ? 1.f : sl < .6667f ? 2.f - 3.f * sl : 0.f, bp = sl < .3333f ? 0.f : sl < .6667f ? 3.f * sl - 1.f : 3.f - 3.f * sl, hp = sl < .3333f ? 3.f * sl : sl < .6667f ? 2.f - 3.f * sl : 3.f * sl - 2.f;   // SEM: low, notch, band, high
        const float gM = fT == F_MS20 ? std::tan(kPi * std::min(20.f * std::exp2(8.f * sl), .4f * sr) / ((float)(2 * os) * sr)) : 0.f, GM = gM / (1.f + gM), qM = 1.f / (1.f + gM);
        const int passes = 2; const float pg = .5f, blc = 1.f - std::exp(-2.f * kPi * std::min(190.f, .5f * fc) / vs), bk = sBass * .68f, wOut = 1.f - sSer - .2f * sPar, wHp = sSer + .8f * sPar, dO = (wOut - wOut0) * inv, dH = (wHp - wHp0) * inv, dG = (sGrit - grit0) * inv; float wo = wOut0, wh = wHp0, gr = grit0; const bool hpOn = wHp > .0002f || wHp0 > .0002f, grOn = sGrit > .0005f || grit0 > .0005f;
        for (int i = 0; i < N; ++i)
        {
            g += dg; k += dk; dv += dd; gL += sL; gR += sR; float s = b[i] * in, out = 0; x.jh += jhC * (s - x.jh); s -= x.jh; if (prS) s = saturate(s, sat); const float mid = .5f * (s + x.xPrev); x.xPrev = s;
            if (fT == F_LADDER)
            {
                const float G = g / (1.f + g), q = 1.f / (1.f + g), G2 = G * G, den = 1.f / (1.f + k * G2 * G2), comp = 1.f + .32f * k; x.bl += blc * (s - x.bl); const float low = bk * k * x.bl;   // gives back the bass that resonance takes away
                for (int h = 0; h < passes; ++h)
                {
                    const float xin = ((h ? s : mid) * comp + low) * dv, S = q * (G2 * G * x.s1 + G2 * x.s2 + G * x.s3 + x.s4), u = tanhF((xin - k * S) * den);
                    float y = (u - x.s1) * G; const float y1 = y + x.s1; x.s1 = y1 + y; y = (y1 - x.s2) * G; const float y2 = y + x.s2; x.s2 = y2 + y; y = (y2 - x.s3) * G; const float y3 = y + x.s3; x.s3 = y3 + y; y = (y3 - x.s4) * G; const float y4 = y + x.s4; x.s4 = y4 + y;
                    out += pg * (m4 * y4 + m3 * y3 + m2 * y2 + m1 * y1);
                }
            }
            else if (fT == F_OTA)   // four gentle OTA stages: the input stays clean, only the resonance path rounds off
            {
                const float G = g / (1.f + g), q = 1.f / (1.f + g), G2 = G * G, den = 1.f / (1.f + k * G2 * G2), comp = 1.f + .30f * k; x.bl += blc * (s - x.bl); const float low = bk * k * x.bl, trim = 1.f / (1.f + .10f * (dv - 1.f));
                for (int h = 0; h < passes; ++h)
                {
                    const float xin = 1.9f * tanhF(((h ? s : mid) * comp + low) * dv * trim * .526f), S = q * (G2 * G * x.s1 + G2 * x.s2 + G * x.s3 + x.s4), u = xin - k * tanhF((S + G2 * G2 * xin) * den);
                    float y = (u - x.s1) * G; const float y1 = y + x.s1; x.s1 = y1 + y; y = (y1 - x.s2) * G; const float y2 = y + x.s2; x.s2 = y2 + y; y = (y2 - x.s3) * G; const float y3 = y + x.s3; x.s3 = y3 + y; y = (y3 - x.s4) * G; const float y4 = y + x.s4; x.s4 = y4 + y;
                    out += pg * (m4 * y4 + m3 * y3 + m2 * y2 + m1 * y1);
                }
                out = tanhF(out * .85f) * 1.05f;
            }
            else if (fT == F_DIODE)   // four coupled diode stages (each one loads the one before), solved together with the feedback
            {
                const float c4 = 1.f / (1.f + g), c3 = 1.f / (1.f + 2.f * g - g * g * c4), c2 = 1.f / (1.f + 2.f * g - g * g * c3), c1 = 1.f / (1.f + 2.f * g - g * g * c2), b4 = c4 * c3 * c2 * c1 * g * g * g * g, den = 1.f / (1.f + k * b4), comp = 1.f + .10f * k; x.bl += blc * (s - x.bl); const float low = bk * 1.25f * k * x.bl;
                for (int h = 0; h < passes; ++h)
                {
                    const float xin = ((h ? s : mid) * comp + low) * dv, r3 = (x.s3 + g * c4 * x.s4) * c3, r2 = (x.s2 + g * r3) * c2, r1 = (x.s1 + g * r2) * c1, a4 = c4 * (x.s4 + g * (r3 + g * c3 * (r2 + g * c2 * r1)));
                    const float v0 = (xin - k * a4) * den, u = tanhF(v0 + .12f) * (v0 > 0 ? 1.f : .88f) - .1194f * (v0 > 0 ? 1.f : .88f);   // asymmetric, like real diodes
                    const float y1 = r1 + g * c1 * u, y2 = r2 + g * c2 * y1, y3 = r3 + g * c3 * y2, y4 = c4 * (x.s4 + g * y3); x.s1 = 2.f * y1 - x.s1; x.s2 = 2.f * y2 - x.s2; x.s3 = 2.f * y3 - x.s3; x.s4 = 2.f * y4 - x.s4;
                    out += pg * (y4 + sl * (y2 - y4)) * 1.25f;
                }
            }
            else if (fT == F_MS20)   // resonant highpass into resonant lowpass, two Sallen-Key stages whose feedback clips hard
            {
                const float G = g / (1.f + g), q = 1.f / (1.f + g), A = G * (1.f - G), den = 1.f / (1.f - k * A), kh = .8f * k, Ah = GM * (1.f - GM), dh = 1.f / (1.f - kh * Ah); auto clip = [](float z) { return z > 0 ? .62f * tanhF(z * 1.6129f) : .5f * tanhF(z * 2.f); };
                for (int h = 0; h < passes; ++h)
                {
                    float in1 = tanhF((h ? s : mid) * dv);
                    { const float bpv = clip((Ah * in1 + (1.f - GM) * qM * x.m1 - qM * x.m2) * dh), u = in1 + kh * bpv, a1 = GM * u + qM * x.m1, a2 = GM * a1 + qM * x.m2; x.m1 = 2.f * a1 - x.m1; x.m2 = 2.f * a2 - x.m2; in1 = u - 2.f * a1 + a2; }
                    const float bpv = clip((A * in1 + (1.f - G) * q * x.s1 - q * x.s2) * den), u = in1 + k * bpv, y1 = G * u + q * x.s1, y2 = G * y1 + q * x.s2; x.s1 = 2.f * y1 - x.s1; x.s2 = 2.f * y2 - x.s2; out += pg * y2;
                }
                out = tanhF(out * 1.1f);
            }
            else
            {
                const float a1 = 1.f / (1.f + g * (g + k));
                for (int h = 0; h < passes; ++h)
                {
                    const float xin = tanhF((h ? s : mid) * dv), hi = (xin - (g + k) * x.i1 - x.i2) * a1, b1 = g * hi + x.i1, l1 = g * b1 + x.i2; x.i1 = 1.6f * tanhF((g * hi + b1) * .625f); x.i2 = clampf(g * b1 + l1, -4.f, 4.f);
                    out += pg * (lp * l1 + bp * b1 * std::min(1.f, .55f + k) * 1.2f + hp * hi);
                }
                out = tanhF(out * .9f);
            }
            if (hpOn) { const float in2 = out + sPar * (tanhF(s * dv) * .8f - out), hi = (in2 - (gH + 1.4142f) * x.h1 - x.h2) * aH, b1 = gH * hi + x.h1, l1 = gH * b1 + x.h2; x.h1 = gH * hi + b1; x.h2 = gH * b1 + l1; wo += dO; wh += dH; out = wo * out + wh * hi; }
            if (poS) out = saturate(out, sat); if (grOn) { gr += dG; out += (sin1(clampf(out, -3.f, 3.f) * (.17f + .75f * gr)) * .85f - out) * std::min(1.f, 1.2f * gr); }
            mL[i] += out * gL; mR[i] += out * gR;
        }
        x.g = g1; x.k = k1; x.drv = dr1; x.ampL = aL; x.ampR = aR; if (!x.env[0].active()) { x.ampL = x.ampR = 0; }
        if (std::fabs(x.s4) < 1e-15f) { x.s1 *= .999f; }
    }
    float fade(const Voice& x, int i) const { return p.lfade[i] > .01f ? clampf(x.time / p.lfade[i], 0.f, 1.f) : 1.f; }
    static inline float rd(const std::vector<float>& b, int w, float d) { const int N = (int)b.size(); float r = (float)w - d; if (r < 0) r += (float)N; int i = (int)r; const float f = r - (float)i; if (i >= N) i -= N; const int j = i + 1 < N ? i + 1 : 0; return b[(size_t)i] + f * (b[(size_t)j] - b[(size_t)i]); }
    void effects(const float* mL, const float* mR, float* L, float* R, int n)
    {
        const float sm = snap ? 1.f : (float)n / ((float)n + .02f * sr), inv = 1.f / n; auto ramp = [&](float& cur, float to, float& step) { const float t = cur + (to - cur) * sm; step = (t - cur) * inv; };
        float cS, dS, rS, vS, fS; ramp(cCho, cM != p.chMode || p.chMode == 0 ? 0.f : eCho, cS); ramp(cDly, eDly, dS); ramp(cRev, eRev, rS); ramp(cVol, p.volume, vS); ramp(cFb, p.dlyFb, fS);
        if (snap) cM = p.chMode; if (cM != p.chMode && cCho < 1e-3f) { cM = p.chMode; for (float& x : ctap) x = 0; clpL = clpR = cl2 = cr2 = 0; } const bool jun = cM >= 1 && cM <= 3; const bool cOn = cCho > 1e-4f || eCho > 0, dOn = cDly > 1e-4f || eDly > 0, rOn = cRev > 1e-4f || eRev > 0;
        // chorus: three slow taps per side, 120 degrees apart
        cph = wrap(cph + p.choRate * n / sr); float t0[6], t1[6]; for (int i = 0; i < 6; ++i) { t0[i] = ctap[i]; const float ph = cph + (i % 3) / 3.f + (i > 2 ? .17f : 0.f); t1[i] = ctap[i] = sr * (.0072f + .0011f * i + p.choDepth * (.0030f * sin1(ph) + .00042f * sin1(ph * 1.f + cph2 + .2f * i))); if (snap || t0[i] <= 0) t0[i] = t1[i]; } cph2 = wrap(cph2 + (4.6f + p.choRate) * n / sr);
        // Juno chorus: one mono bucket-brigade delay per side, swept by triangles in opposite directions. I 0.51 Hz, II 0.86 Hz, I+II a fast shallow shimmer
        float j0[2] = {}, j1[2] = {}; const float jc = 1.f - std::exp(-2 * kPi * 9000.f / sr); if (jun) { jph = wrap(jph + (cM == 1 ? .513f : cM == 2 ? .863f : 9.75f) * n / sr); const float tr = jph < .5f ? 4.f * jph - 1.f : 3.f - 4.f * jph, mid = cM == 3 ? .0035f : .0035f, am = cM == 3 ? .0002f : .00185f; j1[0] = sr * (mid + am * tr); j1[1] = sr * (mid - am * tr); for (int i = 0; i < 2; ++i) { j0[i] = jt[i] > 0 ? jt[i] : j1[i]; jt[i] = j1[i]; } } else jt[0] = jt[1] = 0;
        // tape delay: time glides like a real tape speed change
        float want = p.dlyBeats > 0 ? p.dlyBeats * 60.f / bpm : p.dlyMs * .001f; while (want > 2.4f) want *= .5f; want *= sr; if (snap || dTime <= 0) dTime = want; const float dT0 = dTime; dTime += (want - dTime) * (n / (n + .18f * sr)); wph = wrap(wph + .7f * n / sr); fph = wrap(fph + 6.3f * n / sr);
        const float w0 = wow; wow = p.dlyWow * sr * (.0016f * sin1(wph) + .00016f * sin1(fph)); const float hiC = 1.f - std::exp(-2 * kPi * p.dlyHi / sr), loC = 1.f - std::exp(-2 * kPi * p.dlyLo / sr);
        // reverb: 4 diffusers into an 8-line network, slowly modulated
        const bool plate = p.revType == 1; const float sz = (plate ? .42f : .62f) + (plate ? .45f : .80f) * p.revSize, damp = 1.f - std::exp(-2 * kPi * (plate ? 13000.f : 9500.f) * std::exp2(-3.6f * p.revDamp) / sr), rlo = 1.f - std::exp(-2 * kPi * p.revLo / sr), df = plate ? .72f : .60f; float fg[8], tp[8], ts[8]; if (rOn != revWas) { revWas = rOn; if (!rOn) { for (auto& b : fd) std::fill(b.begin(), b.end(), 0.f); for (auto& b : apb) std::fill(b.begin(), b.end(), 0.f); std::fill(pre.begin(), pre.end(), 0.f); for (float& x : flp) x = 0; } rsz = sz; tpv[0] = 0; } if (rOn) { rsz += (sz - rsz) * (snap ? 1.f : .01f); rph = wrap(rph + .37f * n / sr); for (int i = 0; i < 8; ++i) { const float len = flen[i] * rsz; tp[i] = len + (plate ? 5.f : 9.f) * (sin1(rph + i * .125f) + 1.f); fg[i] = std::exp(-6.9078f * len / (p.revDecay * sr)); } if (tpv[0] <= 0) for (int i = 0; i < 8; ++i) tpv[i] = tp[i]; for (int i = 0; i < 8; ++i) { ts[i] = (tp[i] - tpv[i]) * inv; const float to = tp[i]; tp[i] = tpv[i]; tpv[i] = to; } }
        const float hpC = 1.f - std::exp(-2 * kPi * 4.f / sr);   // removes any constant offset
        const float preD = clampf(p.revPre * .001f * sr, 1.f, (float)pre.size() - 4);
        for (int s = 0; s < n; ++s)
        {
            float l = mL[s], r = mR[s]; const float u = (s + 1) * inv; cCho += cS; cDly += dS; cRev += rS; cVol += vS; cFb += fS;
            ch[(size_t)cw * 2] = l; ch[(size_t)cw * 2 + 1] = r;
            if (cOn && jun)
            {
                float w2[2]; for (int c = 0; c < 2; ++c) { const float q = (float)(cw + kCho) - (j0[c] + (j1[c] - j0[c]) * u); const int k = (int)q; const float f = q - k; const size_t a = (size_t)(k & (kCho - 1)) * 2, b = (size_t)((k + 1) & (kCho - 1)) * 2; const float x = .5f * (ch[a] + ch[a + 1]), y = .5f * (ch[b] + ch[b + 1]); w2[c] = x + f * (y - x); if (p.choNoise) w2[c] += .0011f * nz.bi(); }
                clpL += jc * (w2[0] - clpL); clpR += jc * (w2[1] - clpR); cl2 += jc * (clpL - cl2); cr2 += jc * (clpR - cr2); const float m = .5f * (cl2 + cr2), sd = .5f * (cl2 - cr2) * p.choWidth, c = cCho; l = l * (1.f - .45f * c) + 1.1f * c * (m + sd); r = r * (1.f - .45f * c) + 1.1f * c * (m - sd);
            }
            else if (cOn)
            {
                float wl = 0, wr = 0; for (int i = 0; i < 6; ++i) { const float d = t0[i] + (t1[i] - t0[i]) * u; const float q = (float)(cw + kCho) - d; const int k = (int)q; const float f = q - k; const int c = i > 2; const float a = ch[(size_t)(k & (kCho - 1)) * 2 + c], b = ch[(size_t)((k + 1) & (kCho - 1)) * 2 + c], y = a + f * (b - a); if (c) wr += y; else wl += y; }
                clpL += .62f * (wl * .52f - clpL); clpR += .62f * (wr * .52f - clpR); const float m = .5f * (clpL + clpR), sd = .5f * (clpL - clpR) * (.3f + .62f * p.choWidth), wm = m; const float c = cCho; l = l * (1.f - .42f * c) + c * .85f * (wm + sd + .35f * p.choWidth * (clpL - l) * .5f); r = r * (1.f - .42f * c) + c * .85f * (wm - sd + .35f * p.choWidth * (clpR - r) * .5f);
            }
            cw = (cw + 1) & (kCho - 1);
            if (dOn)
            {
                const float d = clampf(dT0 + (dTime - dT0) * u + w0 + (wow - w0) * u, 8.f, (float)dl.size() - 4); float a = rd(dl, dw, d), b = rd(dr, dw, d); dlpL += hiC * (a - dlpL); dlpR += hiC * (b - dlpR); dhpL += loC * (dlpL - dhpL); dhpR += loC * (dlpR - dhpR); a = dlpL - dhpL; b = dlpR - dhpR;
                float inL = l, inR = r; if (p.dlyPing) { const float m = .6f * (l + r); inL = m + b * cFb; inR = a * cFb; if (cFb < .5f) inR = a * std::max(cFb, .5f); } else { inL += a * cFb; inR += b * cFb; }
                dl[(size_t)dw] = tanhF(inL * .8f) * 1.25f; dr[(size_t)dw] = tanhF(inR * .8f) * 1.25f; l += a * cDly; r += b * cDly;
            }
            if (++dw >= (int)dl.size()) dw = 0;
            if (rOn)
            {
                pre[(size_t)pw] = .5f * (l + r); float x = rd(pre, pw, preD); if (++pw >= (int)pre.size()) pw = 0; fhp += rlo * (x - fhp); x -= fhp;
                for (int i = 0; i < 4; ++i) { float& z = apb[i][(size_t)aw[i]]; const float y = z - df * x; z = x + df * y; x = y; if (++aw[i] >= (int)apb[i].size()) aw[i] = 0; }
                float o[8], sum = 0; for (int i = 0; i < 8; ++i) { tp[i] += ts[i]; flp[i] += damp * (rd(fd[i], fw[i], tp[i]) - flp[i]); o[i] = flp[i]; }
                const float wl = o[0] - o[2] + o[4] - o[6], wr = o[1] - o[3] + o[5] - o[7]; for (int i = 0; i < 8; ++i) { o[i] *= fg[i]; }
                for (int h = 1; h < 8; h <<= 1) for (int i = 0; i < 8; ++i) if (!(i & h)) { const float a = o[i], b = o[i | h]; o[i] = a + b; o[i | h] = a - b; } (void)sum;
                for (int i = 0; i < 8; ++i) { fd[i][(size_t)fw[i]] = o[i] * .35355339f + ((i & 2) ? -x : x) * .5f; if (++fw[i] >= (int)fd[i].size()) fw[i] = 0; }
                const float m = .5f * (wl + wr), sd = .5f * (wl - wr) * p.revWidth, wg = cRev * .62f; l = l * (1.f - .45f * cRev) + wg * (m * (1.f - .15f * p.revWidth) + sd); r = r * (1.f - .45f * cRev) + wg * (m * (1.f - .15f * p.revWidth) - sd);
            }
            hpL += hpC * (l - hpL); hpR += hpC * (r - hpR); l = (l - hpL) * cVol; r = (r - hpR) * cVol; lim.run(l, r); L[s] = l; R[s] = r;
        }
    }
    float sr = 44100, bpm = 120; Voice v[kVoices]; int held[32] = {}, hch[32] = {}, hsrc[32] = {}, lastOs = 0, nHeld = 0, next = 0; uint32_t clock = 0; float lastPitch = 60, bendV = 0, wheel = 0, at = 0, atS = 0, vph = 0, vib = 0, prK = 1, slAll = 0, poly[128] = {}, cPress[16] = {}, cBend[16] = {}, cSlide[16] = {}; bool pedal = false, snap = true;
    float lph[2] = {}, lsm[2] = {}; uint32_t lcyc[2] = {}; float sCut = 11, sRes = 0, sFenv = 0, sDrive = 0, sSat = 0, sSlope = 0, sPan = 0, sSub = 0, sNoise = 0, sM0 = 0, sM1 = 0, sM2 = 0, sFm = 0, sXm = 0, sBass = 0, sHp = 7, sSer = 0, sPar = 0, sDet = 0, sSpread = 0, sKey = 0, sSatMix = 1, sGrit = 0, sSpace = 0, sFine[3] = {}, vDet = 0, vs = 44100, gH = .01f, aH = 1, eCho = 0, eDly = 0, eRev = 0; Half half; Limiter lim; float wOut0 = 1, wHp0 = 0, grit0 = 0, sJh = 1, jhC = 0, swG = 1, jph = 0, jt[2] = {}, cl2 = 0, cr2 = 0, tpv[8] = {}; int fT = 0, cM = 4; bool revWas = false; Rng nz;
    std::vector<float> dl, dr, ch, pre, fd[8], apb[4]; float flen[8] = {}, flp[8] = {}, ctap[6] = {}; int dw = 0, cw = 0, pw = 0, fw[8] = {}, aw[4] = {}; float fhp = 0, fhp2 = 0, dlpL = 0, dlpR = 0, dhpL = 0, dhpR = 0, clpL = 0, clpR = 0, cph = 0, cph2 = 0, wph = 0, fph = 0, wow = 0, dTime = 0, rph = 0, rsz = .8f, cCho = 0, cDly = 0, cRev = 0, cVol = 0, cFb = 0, hpL = 0, hpR = 0;
};
}
