// Model X-D - 8-voice, three-oscillator analogue-style synth for the MPC, by Husky Audio. The sound engine is in xd.h.
// pads -> chord memory and arpeggiator (player.h) -> 3 oscillators + sub + noise -> saturation -> ladder or morphing filter -> highpass -> amp -> chorus -> tape delay -> reverb -> limiter.
// Pitch bend, mod wheel, sustain pedal and pressure are supported. Pressure can be shared (channel), per pad (polyphonic
// aftertouch) or MPE; by default it opens the filter (Mod 2) and adds vibrato (Mod 5) for the pressed note alone.
// LFOs and delay follow the project tempo.
#include "mpc_plugin.h"
#include "dsp/mpe.h"
#include "player.h"
namespace {
// The order is permanent: add new parameters at the end only.
enum P { VOL, CUT, RES, FENV, DRV, SUB, DET, DRIFT,
         W1, O1, F1, M1, W2, O2, F2, M2, W3, O3, F3, M3, SUBW, NTYPE, NLEV, SHAPE,
         FTYPE, KEY, SLOPE, PAN, AA, AD, AS, AR, FA, FD, FS, FR, MA, MD, MS, MR,
         MODE, UNI, SPREAD, GLIDE, LW1, LR1, LS1, LF1, LW2, LR2, LS2, LF2,
         S1, D1, X1, S2, D2, X2, S3, D3, X3, S4, D4, X4, BEND, VAMP, VFIL, OFM,
         SATA, SATT, SATP, SATM, CMIX, CRATE, CDEP, CWID, DSYNC, DTIME, DFB, DMIX, DPING, DLO, DHI, DWOW,
         RTYPE, RPRE, RDEC, RDAMP, RMIX, RSIZE, RWID, RLO, S5, D5, X5, S6, D6, X6, VRATE,
         XMOD, SYNC2, BASS, ROUTE, HPC, QUAL, GRIT, SPACE, MUT, VARI, CHORD, ARP, ARATE, AOCT, AGATE, ASWING, ALATCH, JHPF, ACCENT, OSCM, CMODE, CNOISE, COUNT };   // enableMpe() adds the standard MPE settings after these
const std::vector<std::string> kWaves = {"Saw", "Square", "Triangle", "Sine", "Sharktooth", "Pulse", "Supersaw", "Sync Saw"}, kOct = {"32'", "16'", "8'", "4'", "2'"};
const std::vector<std::string> kLfo = {"Sine", "Triangle", "Saw", "Square", "S&H", "Random"}, kSrc = {"Off", "Env 3", "LFO 1", "LFO 2", "Velocity", "Pressure", "Mod Wheel", "Slide"}, kDst = {"Pitch", "PWM/Shape", "Cutoff", "Resonance", "Drive", "Pan", "Amp", "Vibrato", "X-Mod", "Detune", "Osc2 Pitch"};
const std::vector<std::string> kDiv = {"Free", "4 Bars", "2 Bars", "1 Bar", "1/2", "1/2T", "1/4.", "1/4", "1/4T", "1/8.", "1/8", "1/8T", "1/16.", "1/16", "1/16T", "1/32"};
const float kArp[8] = {1, .75f, .5f, 1.f / 3, .375f, .25f, 1.f / 6, .125f};
const float kBeats[16] = {0, 16, 8, 4, 2, 4.f / 3, 1.5f, 1, 2.f / 3, .75f, .5f, 1.f / 3, .375f, .25f, 1.f / 6, .125f};
enum { FREE, B4, B2, B1, H, HT, QD, Q, QT, ED, E8, ET, SD, S16, ST, T32 };
}
class ModelXD : public mpc::Plugin
{
public:
    ModelXD() : mpc::Plugin(makeInfo())
    {
        using namespace mpc; using namespace xd;
        auto pct = [&](const char* id, const char* n, float d, float lo = 0) { addParam(floatParam(id, n, lo, 100, d, "%", 0)); };
        auto sec = [&](const std::string& id, const std::string& n, float hi, float d) { addParam(floatParam(id.c_str(), n.c_str(), 1, hi, d, "ms", 0, .3f)); };
        // quick page
        addParam(floatParam("volume", "Master", -40, 6, -6, "dB", 1)); addParam(logParam("cutoff", "Cutoff", 20, 20000, 1400, "Hz", 0)); pct("reso", "Resonance", 20); pct("fenv", "Filter Env", 35, -100); pct("drive", "Drive", 25); pct("sub", "Sub Level", 30); pct("detune", "Detune", 35); pct("drift", "Vintage Drift", 25);
        // oscillators
        const int o[3] = {2, 2, 1}, w[3] = {SAW, SAW, SHARK}; const float f[3] = {0, 7, -5}, m[3] = {80, 65, 50};
        for (int i = 0; i < 3; ++i) { const std::string k = "osc" + std::to_string(i + 1), n = "Osc" + std::to_string(i + 1); addParam(choiceParam((k + "wave").c_str(), (n + " Wave").c_str(), kWaves, w[i])); addParam(choiceParam((k + "oct").c_str(), (n + " Octave").c_str(), kOct, o[i])); addParam(floatParam((k + "fine").c_str(), (n + " Fine").c_str(), -1200, 1200, f[i], "ct", 0)); pct((k + "mix").c_str(), (n + " Mix").c_str(), m[i]); }
        addParam(choiceParam("subwave", "Sub Wave", {"Square -1", "Square -2", "Sine -1", "Sine -2"}, 0)); addParam(choiceParam("noisetype", "Noise Type", {"White", "Pink", "Crackle"}, 1)); pct("noise", "Noise Level", 0); pct("shape", "PWM/Shape", 50);
        // filter page
        addParam(choiceParam("ftype", "Filter Model", {"Ladder 24", "OTA 24", "SEM 12", "Diode 18", "MS-20"}, 0)); pct("key", "Key Track", 30); pct("slope", "Slope/Morph", 0); addParam(floatParam("pan", "Pan", -50, 50, 0, "", 0));
        // envelopes
        const float dv[3][4] = {{3, 700, 75, 180}, {3, 500, 30, 250}, {3, 600, 0, 300}}; const char* const en[3] = {"Amp", "Filt", "Env3"}; const char* const ei[3] = {"amp", "fil", "mod"};
        for (int e = 0; e < 3; ++e) { const std::string k = ei[e], n = en[e]; sec(k + "a", n + " Attack", 8000, dv[e][0]); sec(k + "d", n + " Decay", 12000, dv[e][1]); pct((k + "s").c_str(), (n + " Sustain").c_str(), dv[e][2]); sec(k + "r", n + " Release", 12000, dv[e][3]); }
        addParam(choiceParam("mode", "Voice Mode", {"Poly", "Mono Legato", "Mono Retrig", "Unison"}, 0)); addParam(intParam("uni", "Unison Voices", 2, 8, 5)); pct("spread", "Stereo Spread", 70); addParam(floatParam("glide", "Glide", 0, 2000, 0, "ms", 0, .4f));
        for (int i = 0; i < 2; ++i) { const std::string k = "lfo" + std::to_string(i + 1), n = "LFO" + std::to_string(i + 1); addParam(choiceParam((k + "wave").c_str(), (n + " Wave").c_str(), kLfo, i ? 1 : 0)); addParam(logParam((k + "rate").c_str(), (n + " Rate").c_str(), .02f, 30, i ? .4f : 5.f, "Hz", 2)); addParam(choiceParam((k + "sync").c_str(), (n + " Sync").c_str(), kDiv, 0)); addParam(floatParam((k + "fade").c_str(), (n + " Fade In").c_str(), 0, 5000, 0, "ms", 0, .4f)); }
        const int ms[4] = {S_WHEEL, S_AT, S_OFF, S_OFF}, md[4] = {D_CUT, D_CUT, D_PITCH, D_PWM}; const float ma[4] = {40, 30, 0, 0};
        for (int i = 0; i < 4; ++i) { const std::string k = "mod" + std::to_string(i + 1), n = "Mod" + std::to_string(i + 1); addParam(choiceParam((k + "src").c_str(), (n + " Source").c_str(), kSrc, ms[i])); addParam(choiceParam((k + "dst").c_str(), (n + " Dest").c_str(), kDst, md[i])); pct((k + "amt").c_str(), (n + " Amount").c_str(), ma[i], -100); }
        addParam(intParam("bend", "Bend Range", 0, 24, 2, "st")); pct("velamp", "Vel to Amp", 50); pct("velfil", "Vel to Filter", 25); pct("oscfm", "Osc3 FM", 0);
        // effects
        pct("satamt", "Sat Amount", 0); addParam(choiceParam("sattype", "Sat Type", {"Tape", "Wavefold", "Both"}, 0)); addParam(choiceParam("satpos", "Sat Position", {"Pre Filter", "Post Filter"}, 0)); pct("satmix", "Sat Mix", 100);
        pct("chomix", "Chorus Mix", 60); addParam(logParam("chorate", "Chorus Rate", .05f, 6, .5f, "Hz", 2)); pct("chodep", "Chorus Depth", 50); pct("chowid", "Chorus Width", 80);
        addParam(choiceParam("dlysync", "Delay Sync", kDiv, ED)); addParam(floatParam("dlytime", "Delay Time", 10, 2000, 375, "ms", 0, .5f)); pct("dlyfb", "Delay Fdbk", 35); pct("dlymix", "Delay Mix", 0); addParam(boolParam("dlyping", "Ping-Pong", true)); addParam(logParam("dlylo", "Delay LowCut", 20, 2000, 180, "Hz", 0)); addParam(logParam("dlyhi", "Delay HiCut", 500, 18000, 5500, "Hz", 0)); pct("dlywow", "Wow/Flutter", 25);
        addParam(choiceParam("revtype", "Reverb Type", {"Hall", "Plate"}, 0)); addParam(floatParam("revpre", "Pre-Delay", 0, 250, 18, "ms", 0, .6f)); addParam(floatParam("revdec", "Decay", .2f, 20, 2.6f, "s", 1, .45f)); pct("revdamp", "Damping", 40); pct("revmix", "Reverb Mix", 0); pct("revsize", "Reverb Size", 65); pct("revwid", "Reverb Width", 100); addParam(logParam("revlo", "Reverb LoCut", 20, 1000, 140, "Hz", 0));
        // pressure to vibrato (100 % = 1 semitone each way), and a spare slot ready for an MPE controller's slide
        addParam(choiceParam("mod5src", "Mod5 Source", kSrc, S_AT)); addParam(choiceParam("mod5dst", "Mod5 Dest", kDst, D_VIB)); pct("mod5amt", "Mod5 Amount", 35, -100);
        addParam(choiceParam("mod6src", "Mod6 Source", kSrc, S_SLIDE)); addParam(choiceParam("mod6dst", "Mod6 Dest", kDst, D_PWM)); pct("mod6amt", "Mod6 Amount", 0, -100); addParam(logParam("vibrate", "Vibrato Rate", .5f, 12, 5.5f, "Hz", 1));
        // oscillator 1 modulating and restarting oscillator 2; bass given back at high resonance; a second (highpass) filter
        pct("xmod", "Osc1>2 X-Mod", 0); addParam(boolParam("sync2", "Osc2 Sync", false)); pct("bass", "Bass Comp", 60); addParam(choiceParam("route", "Highpass", {"Off", "Serial", "Parallel"}, 0)); addParam(logParam("hpcut", "Highpass Freq", 20, 8000, 120, "Hz", 0)); addParam(choiceParam("quality", "Quality", {"Eco 1x", "HQ 2x"}, 1));
        // performance: two macros (also CC 12 and CC 13), Mutate (how far) and Variation (which one), chords and the arpeggiator
        pct("grit", "Grit", 0); pct("space", "Space", 0); pct("mutate", "Mutate", 0); addParam(intParam("vari", "Variation", 1, 128, 1)); addParam(choiceParam("chord", "Chord", {"Off", "Octave", "Fifth", "Major", "Minor", "Sus4", "Major 7", "Minor 7", "Dom 7", "Minor 9"}, 0));
        addParam(choiceParam("arp", "Arp Mode", {"Off", "Up", "Down", "Up/Down", "Random", "Chord"}, 0)); addParam(choiceParam("arprate", "Arp Rate", {"1/4", "1/8.", "1/8", "1/8T", "1/16.", "1/16", "1/16T", "1/32"}, 5)); addParam(intParam("arpoct", "Arp Octaves", 1, 4, 1)); pct("arpgate", "Arp Gate", 55, 5); pct("arpswing", "Arp Swing", 50, 50); addParam(boolParam("arplatch", "Arp Latch", false));
        // vintage models
        addParam(choiceParam("junohpf", "Juno HPF", {"Off", "+1", "+2", "+3"}, 0)); pct("accent", "Accent", 50); addParam(choiceParam("oscmodel", "Osc Model", {"Vintage VCO", "Juno DCO"}, 0)); addParam(choiceParam("chomode", "Chorus Mode", {"Off", "Juno I", "Juno II", "Juno I+II", "Ensemble"}, 0)); addParam(boolParam("chonoise", "Chorus Noise", false));

        std::vector<float> d((size_t)COUNT); for (int i = 0; i < COUNT; ++i) d[(size_t)i] = param(i).def;
        auto prog = [&](const char* name, std::initializer_list<std::pair<int, float>> set) { std::vector<float> v = d; for (auto& s : set) v[(size_t)s.first] = s.second; addProgram(name, v); };
#include "presets.inc"
        enableMpe();   // last: adds the MPC's standard MPE settings and their page
    }
    void prepare(double sampleRate, int) override { sync(); play_.prepare(sampleRate); }
    void reset() override { mpeIn_.reset(); ccGrit_ = ccSpace_ = 0; play_.clear(); engine_.reset(); }
    void process(mpc::ProcessContext& ctx) override
    {
        sync(); if (ctx.transport.valid) play_.transport(ctx.transport.tempoValid ? ctx.transport.bpm : 120.0, ctx.transport.ppqPos, ctx.transport.playing && ctx.transport.ppqValid);
        float* L = ctx.outputs[0]; float* R = ctx.numOutputs > 1 ? ctx.outputs[1] : nullptr; int frame = 0, m = 0;
        while (frame < ctx.numFrames)
        {
            while (m < ctx.numMidiEvents && ctx.midi[m].sampleOffset <= frame) midi(ctx.midi[m++]);
            int end = m < ctx.numMidiEvents ? mpc::clamp(ctx.midi[m].sampleOffset, frame + 1, ctx.numFrames) : ctx.numFrames; if (!R) end = mpc::clamp(end, frame + 1, frame + 16);
            play_.render(L + frame, R ? R + frame : scratch_, end - frame); frame = end;
        }
        while (m < ctx.numMidiEvents) midi(ctx.midi[m++]);
    }
    bool formatValue(int i, float v, std::string& out) override
    {
        char b[32];
        if (i == SLOPE)
        {
            const int m = getInt(FTYPE); if (m == 0 || m == 1) std::snprintf(b, sizeof b, "%.0f dB/oct", 24 - .18f * v); else if (m == 3) std::snprintf(b, sizeof b, "%.0f dB/oct", 18 - .06f * v); else if (m == 4) std::snprintf(b, sizeof b, "HP %.0f Hz", 20.f * std::exp2(.08f * v));
            else { const char* const n[4] = {"Lowpass", "Notch", "Bandpass", "Highpass"}; const float q = v * .03f; const int k = (int)(q + .5f); if (std::fabs(q - k) < .1f) std::snprintf(b, sizeof b, "%s", n[k]); else std::snprintf(b, sizeof b, "%s %.0f", q < 1 ? "LP>Notch" : q < 2 ? "Notch>BP" : "BP>HP", (q - std::floor(q)) * 100); }
            out = b; return true;
        }
        if ((i >= AA && i <= MR && (i - AA) % 4 != 2) && v >= 1000) { std::snprintf(b, sizeof b, "%.2f s", v * .001f); out = b; return true; }
        if (i == CUT && v >= 1000) { std::snprintf(b, sizeof b, "%.2f k", v * .001f); out = b; return true; }
        return false;
    }
private:
    static constexpr char kUid[5] = "HjcL";
    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo i; i.name = "Model X-D"; i.vendor = "Husky Audio"; i.uniqueId = MPC_FOURCC(kUid[0], kUid[1], kUid[2], kUid[3]);
        i.version = 1100; i.isInstrument = true; i.numInputs = 0; i.numOutputs = 2; i.tailSamples = 44100 * 10; return i;
    }
    float pc(int i) const { return get(i) * .01f; }
    void sync()
    {
        xd::Params& p = engine_.p; const float db = get(VOL); p.volume = db <= -39.9f ? 0.f : std::pow(10.f, db * .05f) * 2.f;
        p.cutoff = get(CUT); p.reso = pc(RES); p.fenv = pc(FENV); p.drive = pc(DRV); p.sub = pc(SUB); p.detune = pc(DET); p.drift = pc(DRIFT);
        for (int i = 0; i < 3; ++i) { p.wave[i] = getInt(W1 + i * 4); p.oct[i] = getInt(O1 + i * 4) - 2; p.fine[i] = get(F1 + i * 4); p.mix[i] = pc(M1 + i * 4); for (int k = 0; k < 4; ++k) p.env[i][k] = k == 2 ? pc(AA + i * 4 + 2) : get(AA + i * 4 + k) * .001f; }
        p.subWave = getInt(SUBW); p.noiseType = getInt(NTYPE); p.noise = pc(NLEV); p.shape = pc(SHAPE); p.ftype = getInt(FTYPE); p.key = pc(KEY); p.slope = pc(SLOPE); p.pan = get(PAN) * .02f;
        if (getInt(MODE) != p.mode) { play_.allOff(); p.mode = getInt(MODE); } p.uni = getInt(UNI); p.spread = pc(SPREAD); p.glide = get(GLIDE) * .001f;
        for (int i = 0; i < 2; ++i) { p.lwave[i] = getInt(LW1 + i * 4); p.lrate[i] = get(LR1 + i * 4); p.lbeats[i] = kBeats[getInt(LS1 + i * 4) & 15]; p.lfade[i] = get(LF1 + i * 4) * .001f; }
        for (int i = 0; i < 6; ++i) { const int s = i < 4 ? S1 + i * 3 : S5 + (i - 4) * 3; p.msrc[i] = getInt(s); p.mdst[i] = mpc::clamp(getInt(s + 1), 0, (int)xd::D_VIB); p.mamt[i] = pc(s + 2); }
        p.jhpf = getInt(JHPF); p.accent = pc(ACCENT); p.dco = getInt(OSCM) == 1; p.chMode = getInt(CMODE); p.choNoise = getInt(CNOISE) != 0; p.xmod = pc(XMOD); p.sync2 = getInt(SYNC2) != 0; p.bass = pc(BASS); p.route = getInt(ROUTE); p.hpCut = get(HPC); p.os = getInt(QUAL) == 0 ? 1 : 2; p.grit = std::min(1.f, pc(GRIT) + ccGrit_); p.space = std::min(1.f, pc(SPACE) + ccSpace_);
        play_.set(getInt(ARP), getInt(CHORD), mpc::clamp(getInt(AOCT), 1, 4), kArp[getInt(ARATE) & 7], pc(AGATE), pc(ASWING), getInt(ALATCH) != 0);
        p.vibRate = get(VRATE); const mpc::MpeSettings ms = mpe(); perf_ = mpePerformance(); mpeIn_.setSettings(ms);
        if (ms.enabled != p.mpe) { play_.allOff(); mpeIn_.reset(); engine_.clearNotes(); engine_.setAt(0); engine_.bend(0); p.mpe = ms.enabled; }
        p.bendRange = get(BEND); p.velAmp = pc(VAMP); p.velFil = pc(VFIL); p.fm = pc(OFM);
        p.satAmt = pc(SATA); p.satType = getInt(SATT); p.satPost = getInt(SATP); p.satMix = pc(SATM); p.choMix = pc(CMIX); p.choRate = get(CRATE); p.choDepth = pc(CDEP); p.choWidth = pc(CWID);
        p.dlyBeats = kBeats[getInt(DSYNC) & 15]; p.dlyMs = get(DTIME); p.dlyFb = pc(DFB) * .97f; p.dlyMix = pc(DMIX); p.dlyPing = getInt(DPING); p.dlyLo = get(DLO); p.dlyHi = get(DHI); p.dlyWow = pc(DWOW);
        p.revType = getInt(RTYPE); p.revPre = get(RPRE); p.revDecay = get(RDEC); p.revDamp = pc(RDAMP); p.revMix = pc(RMIX); p.revSize = pc(RSIZE); p.revWidth = pc(RWID); p.revLo = get(RLO);
        if (pc(MUT) > .001f) mutate(p, pc(MUT), (uint32_t)getInt(VARI));
    }
    // Nudges the timbre around the current preset. The same Variation always gives the same sound; at 0 % the preset is untouched. Never touches Master, octaves or oscillator 1's pitch.
    static void mutate(xd::Params& p, float m, uint32_t seed)
    {
        uint32_t i = 0; auto r = [&] { return m * xd::hash(seed * 4099u + 17u * ++i); }; auto add = [&](float& v, float a, float hi = 1.f) { v = mpc::clamp(v + a * r(), std::min(v, 0.f), std::max(v, hi)); }; auto mul = [&](float& v, float oct) { v *= std::exp2(oct * r()); };
        p.fine[1] += 12 * r(); p.fine[2] += 14 * r(); add(p.detune, .35f); add(p.shape, .4f, .95f); p.shape = std::max(p.shape, .04f); if (p.mix[1] > 0) add(p.mix[1], .4f); if (p.mix[2] > 0) add(p.mix[2], .4f);
        mul(p.cutoff, 1.3f); p.cutoff = mpc::clamp(p.cutoff, 60.f, 20000.f); add(p.reso, .3f, .82f); p.fenv = mpc::clamp(p.fenv + .4f * r(), -1.f, 1.f); add(p.drive, .3f); p.xmod = mpc::clamp(p.xmod + std::max(0.f, .5f * (std::fabs(r()) - .5f)), 0.f, 1.f);
        mul(p.env[1][0], 1.5f); mul(p.env[1][1], 2.f); add(p.env[1][2], .4f); mul(p.env[2][1], 2.f); mul(p.env[0][3], .8f); for (float& x : p.lrate) mul(x, 1.2f);
        for (int k = 0; k < 6; ++k) if (p.mdst[k] != xd::D_PITCH && p.mdst[k] != xd::D_OSC2 && p.mdst[k] != xd::D_AMP) p.mamt[k] = mpc::clamp(p.mamt[k] * (1.f + .8f * r()), -1.f, 1.f);
        add(p.choDepth, .4f); add(p.satAmt, p.satAmt > 0 ? .3f : 0.f);
    }
    void midi(const mpc::MidiEvent& e)
    {
        if (mpeIn_.handle(e))   // MPE: each note has its own channel; the master channel moves every note
        {
            const int c = e.channel(); if (!isNoteChannel(c)) { engine_.bend(mpeIn_.masterBend()); engine_.setAt(perf_.pressOn ? mpeIn_.masterPressure() : 0.f); return; }
            engine_.setChannel(c, perf_.pressOn ? mpeIn_.pressure(c) : 0.f, mpeIn_.bendSemitones(c), perf_.slideOn ? mpeIn_.slide(c) * 2.f - 1.f : 0.f); return;
        }
        if (e.status() == 0xA0) { engine_.setPoly(e.data[1], e.data[2] / 127.f); return; }   // pressure of one pad
        if (e.isNoteOn()) play_.noteOn(e.note(), e.velocity() / 127.f, e.channel()); else if (e.isNoteOff()) play_.noteOff(e.note(), e.channel()); else if (e.isAllNotesOff()) play_.allOff(); else if (e.isPitchBend()) engine_.bend(e.pitchBend() / 8192.f);
        else if (e.isAftertouch()) engine_.setAt(e.data[1] / 127.f); else if (e.isController() && e.controller() == 1) engine_.setWheel(e.controllerValue() / 127.f); else if (e.isController() && e.controller() == 64) play_.sustain(e.controllerValue() >= 64);
        else if (e.isController() && e.controller() == 12) ccGrit_ = e.controllerValue() / 127.f; else if (e.isController() && e.controller() == 13) ccSpace_ = e.controllerValue() / 127.f;   // added to the Grit and Space knobs
        else if (e.isController() && e.controller() == 74) engine_.setSlideAll(e.controllerValue() / 63.5f - 1.f);
    }
    bool isNoteChannel(int c) const { return mpeIn_.settings().isNoteChannel(c); }
    mpc::dsp::MpeInput mpeIn_; mpc::MpePerformance perf_; xd::Player play_; xd::Engine& engine_ = play_.e; float ccGrit_ = 0, ccSpace_ = 0; float scratch_[16] = {};
};
MPC_PLUGIN_ENTRY(ModelXD)
