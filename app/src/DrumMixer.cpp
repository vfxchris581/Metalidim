#include "DrumMixer.h"

#include <cmath>

using mdm::Articulation;
using mdm::Json;

namespace mix {

namespace {
constexpr float kPi = 3.14159265358979f;
const char* kNames[kStrips] = {"Kick", "Snare", "Hi-Hat", "Tom 1", "Tom 2", "Tom 3", "Floor 1", "Floor 2", "Ride", "Crash", "China/FX", "Room", "Master"};
const char* kIds[kStrips] = {"kick", "snare", "hihat", "tom1", "tom2", "tom3", "floor1", "floor2", "ride", "crash", "china", "room", "master"};

float toDb(float lin) { return lin > 1e-6f ? 20.0f * std::log10(lin) : -120.0f; }
bool changed(float a, float b) { return std::abs(a - b) > 1e-6f; }
float coeff(double sr, double ms) { return static_cast<float>(1.0 - std::exp(-1.0 / (sr * ms * 0.001))); }
}  // namespace

const char* stripName(int s) { return s >= 0 && s < kStrips ? kNames[s] : "?"; }
const char* stripId(int s) { return s >= 0 && s < kStrips ? kIds[s] : "?"; }

int stripOf(Articulation a) {
    switch (a) {
        case Articulation::Kick: return Kick;
        case Articulation::SnareCenter:
        case Articulation::SnareRimshot:
        case Articulation::SnareSidestick:
        case Articulation::SnareGhost: return Snare;
        case Articulation::HiHatClosed:
        case Articulation::HiHatTight:
        case Articulation::HiHatOpen:
        case Articulation::HiHatPedal:
        case Articulation::HiHatPedalSplash: return HiHat;
        case Articulation::RideBow:
        case Articulation::RideBell:
        case Articulation::RideEdge: return Ride;
        case Articulation::Crash1:
        case Articulation::Crash2:
        case Articulation::Crash1Choke:
        case Articulation::Crash2Choke:
        case Articulation::Splash: return Crash;
        case Articulation::China:
        case Articulation::Stack: return China;
        case Articulation::Tom1: return Tom1;
        case Articulation::Tom2: return Tom2;
        case Articulation::Tom3: return Tom3;
        case Articulation::FloorTom1: return Floor1;
        case Articulation::FloorTom2: return Floor2;
        case Articulation::Count: break;
    }
    return Kick;
}

DrumMixer::DrumMixer() { resetToDefaults(); }

void DrumMixer::prepare(double sampleRate, int maxBlock) {
    sr = sampleRate > 0 ? sampleRate : 44100;
    for (auto& b : buses) b.setSize(2, juce::jmax(1, maxBlock), false, true, false);
    reverb.setSampleRate(sr);
    lastSize = lastDamp = -1;
    for (int s = 0; s < kStrips; ++s) {
        dsp[static_cast<size_t>(s)].cHpf = -1;  // force coefficient update
        updateFilters(s);
    }
    reset();
}

void DrumMixer::reset() {
    for (auto& d : dsp) {
        d.hp.clear(); d.lo.clear(); d.mid.clear(); d.hi.clear();
        d.dyn = {};
    }
    masterDyn = {};
    reverb.reset();
}

void DrumMixer::beginBlock(int num) {
    for (auto& b : buses) {
        if (b.getNumSamples() < num) b.setSize(2, num, false, false, true);  // only if the host exceeds the prepared size
        b.clear(0, num);
    }
}

bool DrumMixer::anySolo() const {
    for (int s = 0; s <= Room; ++s) if (params[static_cast<size_t>(s)].solo.load()) return true;
    return false;
}

void DrumMixer::updateFilters(int s) {
    auto& p = params[static_cast<size_t>(s)];
    auto& d = dsp[static_cast<size_t>(s)];
    const float hpf = p.hpf.load(), low = p.low.load(), mid = p.mid.load(), midF = p.midFreq.load(), high = p.high.load();
    const double nyq = sr * 0.45;
    auto w = [&](double f) { return 2.0 * kPi * std::min(f, nyq) / sr; };
    if (changed(hpf, d.cHpf)) {
        d.cHpf = hpf;
        d.hpOn = hpf > 20.5f;
        const double w0 = w(hpf), cs = std::cos(w0), al = std::sin(w0) / (2 * 0.7071);
        const double a0 = 1 + al;
        d.hp.b0 = static_cast<float>((1 + cs) / 2 / a0); d.hp.b1 = static_cast<float>(-(1 + cs) / a0); d.hp.b2 = d.hp.b0;
        d.hp.a1 = static_cast<float>(-2 * cs / a0); d.hp.a2 = static_cast<float>((1 - al) / a0);
    }
    if (changed(low, d.cLow)) {
        d.cLow = low;
        d.loOn = std::abs(low) > 0.05f;
        const double A = std::pow(10.0, low / 40.0), w0 = w(100), cs = std::cos(w0), al = std::sin(w0) / 2 * std::sqrt(2.0), sa = 2 * std::sqrt(A) * al;
        const double a0 = (A + 1) + (A - 1) * cs + sa;
        d.lo.b0 = static_cast<float>(A * ((A + 1) - (A - 1) * cs + sa) / a0);
        d.lo.b1 = static_cast<float>(2 * A * ((A - 1) - (A + 1) * cs) / a0);
        d.lo.b2 = static_cast<float>(A * ((A + 1) - (A - 1) * cs - sa) / a0);
        d.lo.a1 = static_cast<float>(-2 * ((A - 1) + (A + 1) * cs) / a0);
        d.lo.a2 = static_cast<float>(((A + 1) + (A - 1) * cs - sa) / a0);
    }
    if (changed(mid, d.cMid) || changed(midF, d.cMidF)) {
        d.cMid = mid; d.cMidF = midF;
        d.midOn = std::abs(mid) > 0.05f;
        const double A = std::pow(10.0, mid / 40.0), w0 = w(midF), cs = std::cos(w0), al = std::sin(w0) / (2 * 1.0);
        const double a0 = 1 + al / A;
        d.mid.b0 = static_cast<float>((1 + al * A) / a0); d.mid.b1 = static_cast<float>(-2 * cs / a0); d.mid.b2 = static_cast<float>((1 - al * A) / a0);
        d.mid.a1 = d.mid.b1; d.mid.a2 = static_cast<float>((1 - al / A) / a0);
    }
    if (changed(high, d.cHigh)) {
        d.cHigh = high;
        d.hiOn = std::abs(high) > 0.05f;
        const double A = std::pow(10.0, high / 40.0), w0 = w(8000), cs = std::cos(w0), al = std::sin(w0) / 2 * std::sqrt(2.0), sa = 2 * std::sqrt(A) * al;
        const double a0 = (A + 1) - (A - 1) * cs + sa;
        d.hi.b0 = static_cast<float>(A * ((A + 1) + (A - 1) * cs + sa) / a0);
        d.hi.b1 = static_cast<float>(-2 * A * ((A - 1) + (A + 1) * cs) / a0);
        d.hi.b2 = static_cast<float>(A * ((A + 1) + (A - 1) * cs - sa) / a0);
        d.hi.a1 = static_cast<float>(2 * ((A - 1) - (A + 1) * cs) / a0);
        d.hi.a2 = static_cast<float>(((A + 1) - (A - 1) * cs - sa) / a0);
    }
}

// Runs one strip in place: phase, HPF, gate, EQ, compressor, then fader/pan (smoothed).
void DrumMixer::processStrip(int s, juce::AudioBuffer<float>& b, int num, bool audible) {
    auto& p = params[static_cast<size_t>(s)];
    auto& d = dsp[static_cast<size_t>(s)];
    updateFilters(s);
    float* L = b.getWritePointer(0);
    float* R = b.getWritePointer(1);
    const bool isInput = s < kInputs;
    const float phase = isInput && p.phase.load() ? -1.0f : 1.0f;
    const float gateThr = isInput ? p.gate.load() : -80.0f;
    const bool gateOn = gateThr > -79.5f;
    const float gateLin = std::pow(10.0f, gateThr / 20.0f);
    const float amount = isInput ? juce::jlimit(0.0f, 1.0f, p.comp.load()) : 0.0f;
    const bool compOn = amount > 0.001f;
    const float thr = -30.0f * amount, ratio = 2.0f + 4.0f * amount;
    const float makeup = std::pow(10.0f, (-thr * (1.0f - 1.0f / ratio) * 0.5f) / 20.0f);
    const float gAtt = coeff(sr, 0.1), gRel = coeff(sr, 80), cAtt = coeff(sr, 2), cRel = coeff(sr, 90);
    const int holdSamples = static_cast<int>(sr * 0.03);
    float maxGr = 0;
    for (int i = 0; i < num; ++i) {
        float l = L[i] * phase, r = R[i] * phase;
        if (d.hpOn) { l = d.hp.run(l, 0); r = d.hp.run(r, 1); }
        if (gateOn) {
            const float x = std::max(std::abs(l), std::abs(r));
            float target = 0;
            if (x > gateLin) { d.dyn.holdLeft = static_cast<float>(holdSamples); target = 1; }
            else if (d.dyn.holdLeft > 0) { d.dyn.holdLeft -= 1; target = 1; }
            d.dyn.gateGain += (target - d.dyn.gateGain) * (target > d.dyn.gateGain ? gAtt : gRel);
            l *= d.dyn.gateGain; r *= d.dyn.gateGain;
        }
        if (d.loOn) { l = d.lo.run(l, 0); r = d.lo.run(r, 1); }
        if (d.midOn) { l = d.mid.run(l, 0); r = d.mid.run(r, 1); }
        if (d.hiOn) { l = d.hi.run(l, 0); r = d.hi.run(r, 1); }
        if (compOn) {
            const float x = std::max(std::abs(l), std::abs(r));
            d.dyn.env += (x - d.dyn.env) * (x > d.dyn.env ? cAtt : cRel);
            const float over = toDb(d.dyn.env) - thr;
            const float gr = over > 0 ? over * (1.0f - 1.0f / ratio) : 0.0f;
            maxGr = std::max(maxGr, gr);
            const float g = std::pow(10.0f, -gr / 20.0f) * makeup;
            l *= g; r *= g;
        }
        L[i] = l; R[i] = r;
    }
    if (gateOn) maxGr = std::max(maxGr, -toDb(std::max(d.dyn.gateGain, 1e-3f)));
    // Fader + pan (balance), ramped over the block to avoid zipper noise.
    const float g = audible ? dbToGain(p.fader.load()) : 0.0f;
    const float pan = juce::jlimit(-1.0f, 1.0f, p.pan.load());
    const float tl = g * (pan > 0 ? 1.0f - pan : 1.0f), tr = g * (pan < 0 ? 1.0f + pan : 1.0f);
    const float dl = (tl - d.gl) / static_cast<float>(num), dr = (tr - d.gr) / static_cast<float>(num);
    float pkL = 0, pkR = 0;
    for (int i = 0; i < num; ++i) {
        d.gl += dl; d.gr += dr;
        L[i] *= d.gl; R[i] *= d.gr;
        pkL = std::max(pkL, std::abs(L[i]));
        pkR = std::max(pkR, std::abs(R[i]));
    }
    d.gl = tl; d.gr = tr;
    auto& m = meters[static_cast<size_t>(s)];
    m.peakL = std::max(m.peakL.load(), pkL);
    m.peakR = std::max(m.peakR.load(), pkR);
    m.gr = maxGr;
}

void DrumMixer::process(juce::AudioBuffer<float>& out, int num) {
    const bool solo = anySolo();
    bool inputSolo = false;
    for (int s = 0; s < kInputs; ++s) inputSolo = inputSolo || params[static_cast<size_t>(s)].solo.load();
    const bool roomSoloOnly = params[Room].solo.load() && !inputSolo;
    auto& roomBus = buses[Room];
    // Master accumulates in the room-free scratch: reuse out's channels directly (out is added to).
    juce::AudioBuffer<float> master(out.getArrayOfWritePointers(), juce::jmin(out.getNumChannels(), 2), num);
    const bool mono = out.getNumChannels() == 1;

    for (int s = 0; s < kInputs; ++s) {
        auto& p = params[static_cast<size_t>(s)];
        auto& b = buses[static_cast<size_t>(s)];
        const bool muted = p.mute.load();
        const bool dry = !muted && (!solo || p.solo.load());
        const bool sendOn = !muted && (!solo || p.solo.load() || roomSoloOnly);
        // Process with unity fader for the send path when the dry path is silenced by solo.
        processStrip(s, b, num, dry || sendOn);
        const float send = sendOn ? dbToGain(p.send.load()) : 0.0f;
        auto& d = dsp[static_cast<size_t>(s)];
        const float ds = (send - d.sendGain) / static_cast<float>(num);
        float sg = d.sendGain;
        for (int i = 0; i < num; ++i) {
            sg += ds;
            roomBus.addSample(0, i, b.getSample(0, i) * sg);
            roomBus.addSample(1, i, b.getSample(1, i) * sg);
        }
        d.sendGain = send;
        if (dry) {
            if (mono) { master.addFrom(0, 0, b, 0, 0, num, 0.5f); master.addFrom(0, 0, b, 1, 0, num, 0.5f); }
            else for (int c = 0; c < 2; ++c) master.addFrom(c, 0, b, c, 0, num);
        } else {
            meters[static_cast<size_t>(s)].peakL = 0;
            meters[static_cast<size_t>(s)].peakR = 0;
        }
    }

    // Room return: reverb (wet only), then the strip's HPF/EQ and fader.
    {
        auto& p = params[Room];
        const float size = juce::jlimit(0.0f, 1.0f, p.send.load()), damp = juce::jlimit(0.0f, 1.0f, p.damp.load());
        if (changed(size, lastSize) || changed(damp, lastDamp)) {
            lastSize = size; lastDamp = damp;
            juce::Reverb::Parameters rp;
            rp.roomSize = size;
            rp.damping = damp;
            rp.wetLevel = 1.0f;
            rp.dryLevel = 0.0f;
            rp.width = 0.9f;
            reverb.setParameters(rp);
        }
        reverb.processStereo(roomBus.getWritePointer(0), roomBus.getWritePointer(1), num);
        const bool audible = !p.mute.load() && (!solo || p.solo.load() || inputSolo);
        processStrip(Room, roomBus, num, audible);
        if (mono) { master.addFrom(0, 0, roomBus, 0, 0, num, 0.5f); master.addFrom(0, 0, roomBus, 1, 0, num, 0.5f); }
        else for (int c = 0; c < 2; ++c) master.addFrom(c, 0, roomBus, c, 0, num);
    }

    // Master: glue compressor (stereo-linked), then the master fader.
    auto& mp = params[Master];
    const float amount = juce::jlimit(0.0f, 1.0f, mp.comp.load());
    float maxGr = 0;
    const int chans = master.getNumChannels();
    if (amount > 0.001f) {
        const float thr = -20.0f * amount, ratio = 2.5f;
        const float makeup = std::pow(10.0f, (-thr * (1.0f - 1.0f / ratio) * 0.5f) / 20.0f);
        const float att = coeff(sr, 10), rel = coeff(sr, 150);
        for (int i = 0; i < num; ++i) {
            float x = 0;
            for (int c = 0; c < chans; ++c) x = std::max(x, std::abs(master.getSample(c, i)));
            masterDyn.env += (x - masterDyn.env) * (x > masterDyn.env ? att : rel);
            const float over = toDb(masterDyn.env) - thr;
            const float gr = over > 0 ? over * (1.0f - 1.0f / ratio) : 0.0f;
            maxGr = std::max(maxGr, gr);
            const float g = std::pow(10.0f, -gr / 20.0f) * makeup;
            for (int c = 0; c < chans; ++c) master.setSample(c, i, master.getSample(c, i) * g);
        }
    }
    auto& md = dsp[Master];
    const float target = mp.mute.load() ? 0.0f : dbToGain(mp.fader.load());
    const float step = (target - md.gl) / static_cast<float>(num);
    float pkL = 0, pkR = 0;
    for (int i = 0; i < num; ++i) {
        md.gl += step;
        for (int c = 0; c < chans; ++c) master.setSample(c, i, master.getSample(c, i) * md.gl);
        pkL = std::max(pkL, std::abs(master.getSample(0, i)));
        pkR = std::max(pkR, std::abs(master.getSample(chans > 1 ? 1 : 0, i)));
    }
    md.gl = target;
    meters[Master].peakL = std::max(meters[Master].peakL.load(), pkL);
    meters[Master].peakR = std::max(meters[Master].peakR.load(), pkR);
    meters[Master].gr = maxGr;
}

void DrumMixer::resetToDefaults() {
    for (int s = 0; s < kStrips; ++s) {
        auto& p = params[static_cast<size_t>(s)];
        p.fader = 0; p.pan = 0; p.hpf = 20; p.low = 0; p.mid = 0; p.midFreq = 1000; p.high = 0;
        p.gate = -80; p.comp = 0; p.send = 0; p.damp = 0.5f;
        p.mute = false; p.solo = false; p.phase = false;
    }
    // Room return: the built-in kit's classic small room.
    params[Room].send = 0.32f;
    params[Room].damp = 0.55f;
    params[Room].fader = -15.0f;
}

void DrumMixer::loadMetalPreset() {
    resetToDefaults();
    struct P { int s; float hpf, gate, low, mid, midF, high, comp, send, fader, pan; };
    const P presets[] = {
        {Kick, 30, -40, 3, -5, 400, 5, 0.45f, -20, 0, 0},
        {Snare, 80, -45, 2, -3, 500, 3, 0.5f, -8, 0, 0},
        {HiHat, 300, -80, 0, -2, 1000, 2, 0.2f, -18, -3, 0},
        {Tom1, 60, -45, 1, -4, 400, 3, 0.4f, -10, 0, 0},
        {Tom2, 60, -45, 1, -4, 380, 3, 0.4f, -10, 0, 0},
        {Tom3, 55, -45, 1, -4, 350, 3, 0.4f, -10, 0, 0},
        {Floor1, 45, -45, 2, -4, 320, 3, 0.4f, -10, 0, 0},
        {Floor2, 40, -45, 2, -4, 300, 3, 0.4f, -10, 0, 0},
        {Ride, 250, -80, 0, -1, 2000, 1, 0, -14, -2, 0},
        {Crash, 250, -80, 0, -2, 3000, 1, 0, -12, -3, 0},
        {China, 300, -80, 0, -3, 2500, 0, 0, -12, -4, 0},
    };
    for (const auto& x : presets) {
        auto& p = params[static_cast<size_t>(x.s)];
        p.hpf = x.hpf; p.gate = x.gate; p.low = x.low; p.mid = x.mid; p.midFreq = x.midF; p.high = x.high;
        p.comp = x.comp; p.send = x.send; p.fader = x.fader; p.pan = x.pan;
    }
    params[Room].send = 0.6f;
    params[Room].damp = 0.5f;
    params[Room].hpf = 150;
    params[Room].fader = -6;
    params[Master].comp = 0.35f;
    params[Master].fader = -4.0f;  // leaves headroom for the hotter channels
}

Json DrumMixer::toJson() const {
    Json j = Json::object();
    for (int s = 0; s < kStrips; ++s) {
        const auto& p = params[static_cast<size_t>(s)];
        Json o = Json::object();
        o["fader"] = static_cast<double>(p.fader.load());
        o["pan"] = static_cast<double>(p.pan.load());
        o["hpf"] = static_cast<double>(p.hpf.load());
        o["low"] = static_cast<double>(p.low.load());
        o["mid"] = static_cast<double>(p.mid.load());
        o["midFreq"] = static_cast<double>(p.midFreq.load());
        o["high"] = static_cast<double>(p.high.load());
        o["gate"] = static_cast<double>(p.gate.load());
        o["comp"] = static_cast<double>(p.comp.load());
        o["send"] = static_cast<double>(p.send.load());
        o["damp"] = static_cast<double>(p.damp.load());
        o["mute"] = p.mute.load();
        o["solo"] = p.solo.load();
        o["phase"] = p.phase.load();
        j[kIds[s]] = o;
    }
    return j;
}

void DrumMixer::fromJson(const Json& j) {
    resetToDefaults();
    if (!j.isObject()) return;
    for (int s = 0; s < kStrips; ++s) {
        const auto& o = j[kIds[s]];
        if (!o.isObject()) continue;
        auto& p = params[static_cast<size_t>(s)];
        auto num = [&](const char* k, std::atomic<float>& v, float lo, float hi) { v = juce::jlimit(lo, hi, static_cast<float>(o[k].number(v.load()))); };
        num("fader", p.fader, -60, 12);
        num("pan", p.pan, -1, 1);
        num("hpf", p.hpf, 20, 1000);
        num("low", p.low, -15, 15);
        num("mid", p.mid, -15, 15);
        num("midFreq", p.midFreq, 100, 10000);
        num("high", p.high, -15, 15);
        num("gate", p.gate, -80, 0);
        num("comp", p.comp, 0, 1);
        num("send", p.send, s == Room ? 0.0f : -60.0f, s == Room ? 1.0f : 6.0f);
        num("damp", p.damp, 0, 1);
        p.mute = o["mute"].boolean(false);
        p.solo = o["solo"].boolean(false);
        p.phase = o["phase"].boolean(false);
    }
}

}  // namespace mix
