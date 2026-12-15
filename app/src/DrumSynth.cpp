#include "DrumSynth.h"

#include <cmath>

using mdm::Articulation;

namespace {
constexpr double kTwoPi = 6.283185307179586;
inline float decayPerSample(double tauSeconds, double sr) { return static_cast<float>(std::exp(-1.0 / (tauSeconds * sr))); }
}  // namespace

// ---------------------------------------------------------------- SVF
void DrumSynth::Svf::set(double sampleRate, double f, double q) {
    f = juce::jlimit(20.0, sampleRate * 0.45, f);
    g = static_cast<float>(std::tan(juce::MathConstants<double>::pi * f / sampleRate));
    k = static_cast<float>(1.0 / q);
}
float DrumSynth::Svf::bp(float x) {
    const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
    const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
    ic1 = 2 * v1 - ic1;
    ic2 = 2 * v2 - ic2;
    return v1;
}
float DrumSynth::Svf::hp(float x) {
    const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
    const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
    ic1 = 2 * v1 - ic1;
    ic2 = 2 * v2 - ic2;
    return x - k * v1 - v2;
}
float DrumSynth::Svf::lp(float x) {
    const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
    const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
    ic1 = 2 * v1 - ic1;
    ic2 = 2 * v2 - ic2;
    return v2;
}

// ---------------------------------------------------------------- setup
void DrumSynth::prepare(double sampleRate, int maxBlock) {
    sr = sampleRate > 0 ? sampleRate : 44100;
    for (auto& v : voices) { v.partials.reserve(40); v.active = false; }
    room.setSampleRate(sr);
    juce::Reverb::Parameters p;
    p.roomSize = 0.32f;
    p.damping = 0.55f;
    p.wetLevel = 1.0f;
    p.dryLevel = 0.0f;
    p.width = 0.9f;
    room.setParameters(p);
    room.reset();
    wet.setSize(2, juce::jmax(1, maxBlock), false, true, false);
}

void DrumSynth::reset() {
    for (auto& v : voices) v.active = false;
    room.reset();
}

void DrumSynth::choke(mdm::KitPiece piece, Articulation except) {
    for (auto& v : voices)
        if (v.active && v.delay == 0 && mdm::pieceOf(v.art) == piece && v.art != except && v.fadeStep <= 0.0f)
            v.fadeStep = 1.0f / static_cast<float>(0.012 * sr);  // 12 ms
}

void DrumSynth::trigger(Articulation a, int velocity, int offset) {
    using A = Articulation;
    if (a == A::Crash1Choke) { choke(mdm::KitPiece::CrashL, A::Count); return; }
    if (a == A::Crash2Choke) { choke(mdm::KitPiece::CrashR, A::Count); return; }
    if (a == A::HiHatClosed || a == A::HiHatTight || a == A::HiHatPedal) choke(mdm::KitPiece::HiHat, a);
    // Voice allocation: free voice, else the oldest one.
    Voice* slot = nullptr;
    for (auto& v : voices) if (!v.active) { slot = &v; break; }
    if (!slot) {
        slot = &voices[0];
        for (auto& v : voices) if (v.age > slot->age) slot = &v;
    }
    Voice& v = *slot;
    v.active = true;
    v.art = a;
    v.delay = juce::jmax(0, offset);
    v.age = 0;
    v.vel = juce::jlimit(0.0f, 1.0f, static_cast<float>(velocity) / 127.0f);
    v.fade = 1;
    v.fadeStep = 0;
    setup(v);
}

namespace {
// Mix balance of the built-in kit (dB), measured per drum at velocity 110: a metal mix with the
// snare close to the kick, toms a touch under, cymbals sitting behind the drums.
float trimFor(Articulation a) {
    using A = Articulation;
    float db = 0;
    switch (a) {
        case A::SnareCenter: case A::SnareGhost: db = 5; break;
        case A::SnareRimshot: db = 4; break;
        case A::SnareSidestick: db = -4; break;
        case A::HiHatClosed: case A::HiHatTight: case A::HiHatOpen: case A::HiHatPedal: case A::HiHatPedalSplash: db = 2; break;
        case A::RideBow: db = 1; break;
        case A::RideBell: db = -3; break;
        case A::Crash1: case A::Crash2: db = -3; break;
        case A::Splash: db = -1; break;
        case A::China: case A::Stack: db = -2; break;
        case A::Tom1: case A::Tom2: case A::Tom3: case A::FloorTom1: case A::FloorTom2: db = -2; break;
        case A::Kick: case A::RideEdge: case A::Crash1Choke: case A::Crash2Choke: case A::Count: break;
    }
    return std::pow(10.0f, db / 20.0f);
}
}  // namespace

void DrumSynth::setup(Voice& v) {
    using A = Articulation;
    v.trim = trimFor(v.art);
    const double s = sr;
    const float vel = v.vel;
    const float loud = std::pow(vel, 1.5f);
    v.partials.clear();
    v.phase = 0;
    v.bodyAmp = v.noiseAmp = v.clickAmp = v.metalAmp = 0;
    v.drive = 0;
    v.noiseFilter.clear(); v.noiseHp.clear(); v.clickFilter.clear(); v.metalBp.clear(); v.metalHp.clear();
    auto partial = [&](double f, float amp, double tau) {
        if (f >= s * 0.45 || v.partials.size() >= v.partials.capacity()) return;
        const double w = kTwoPi * f / s;
        const float r = decayPerSample(tau, s);
        v.partials.push_back({amp, 0.0f, static_cast<float>(r * std::cos(w)), static_cast<float>(r * std::sin(w)), amp});
    };
    auto body = [&](double f0, double fEnd, double sweepPerSec, float amp, double tau) {
        v.f0 = f0; v.fEnd = fEnd;
        v.sweep = std::exp(-sweepPerSec / s);
        v.bodyAmp = amp; v.bodyDecay = decayPerSample(tau, s);
    };
    auto noise = [&](double bpF, double q, double hpF, float amp, double tau) {
        v.noiseFilter.set(s, bpF, q); v.noiseHp.set(s, hpF, 0.7);
        v.noiseAmp = amp; v.noiseDecay = decayPerSample(tau, s);
    };
    auto click = [&](double f, double q, float amp, double tau) {
        v.clickFilter.set(s, f, q);
        v.clickAmp = amp; v.clickDecay = decayPerSample(tau, s);
    };
    auto metal = [&](double scale, double bpF, double hpF, float amp, double tau) {
        static const double ratios[6] = {205.3, 304.4, 369.6, 522.7, 540.0, 800.0};  // classic inharmonic set
        for (int i = 0; i < 6; ++i) {
            const double f = ratios[i] * scale * (1.0 + (rnd.nextDouble() - 0.5) * 0.004);
            v.metalInc[static_cast<size_t>(i)] = f / s;
            v.metalPhase[static_cast<size_t>(i)] = rnd.nextDouble();
        }
        v.metalBp.set(s, bpF, 1.1); v.metalHp.set(s, hpF, 0.7);
        v.metalAmp = amp; v.metalDecay = decayPerSample(tau, s);
    };
    // Dense inharmonic partial cloud for cymbals (slightly different on every hit).
    auto cloud = [&](int n, double lo, double hi, float amp, double tauLo, double tauHi) {
        for (int i = 0; i < n; ++i) {
            const double x = rnd.nextDouble();
            const double f = lo * std::pow(hi / lo, x);
            const float aa = amp * static_cast<float>(0.4 + 0.6 * rnd.nextDouble()) * (0.6f + 0.4f * vel * static_cast<float>(x));
            partial(f, aa, tauLo + (tauHi - tauLo) * (1.0 - x) * rnd.nextDouble());
        }
    };
    const double bright = 0.7 + 0.5 * vel;  // harder hits are brighter
    switch (v.art) {
        case A::Kick:
            body(110 + 70 * vel, 48, 28, 0.95f * loud, 0.38);
            partial(98, 0.10f * loud, 0.12);
            click(3200 * bright, 0.9, 0.55f * loud, 0.0035);
            noise(1500, 0.6, 400, 0.08f * loud, 0.01);
            v.drive = 1.8f;
            v.pan = 0.5f;
            break;
        case A::SnareCenter: case A::SnareGhost: case A::SnareRimshot: {
            const bool rim = v.art == A::SnareRimshot;
            body(245, 188, 34, (rim ? 0.6f : 0.5f) * loud, 0.085);
            partial(335, 0.22f * loud, 0.07);
            partial(527, 0.10f * loud, 0.045);
            if (rim) partial(905, 0.25f * loud, 0.03);
            noise(4800 * bright, 0.55, 1800, (rim ? 0.85f : 0.7f) * loud, v.art == A::SnareGhost ? 0.11 : 0.19);
            click(2600 * bright, 0.8, (rim ? 1.0f : 0.5f) * loud, rim ? 0.004 : 0.006);
            v.drive = rim ? 1.6f : 0.9f;
            v.pan = 0.47f;
            break;
        }
        case A::SnareSidestick:
            partial(520, 0.35f * loud, 0.03);
            partial(1340, 0.2f * loud, 0.018);
            click(1800, 2.0, 0.9f * loud, 0.02);
            v.pan = 0.47f;
            break;
        case A::Tom1: case A::Tom2: case A::Tom3: case A::FloorTom1: case A::FloorTom2: {
            static const double base[] = {215, 168, 136, 102, 82};
            static const double tau[] = {0.38, 0.44, 0.5, 0.62, 0.7};
            static const float pan[] = {0.40f, 0.50f, 0.58f, 0.66f, 0.72f};
            const int i = static_cast<int>(v.art) - static_cast<int>(A::Tom1);
            const double f = base[i];
            body(f * 1.14, f, 11, 0.8f * loud, tau[i]);
            partial(f * 1.50, 0.28f * loud, tau[i] * 0.55);
            partial(f * 1.98, 0.16f * loud, tau[i] * 0.4);
            partial(f * 2.44, 0.10f * loud, tau[i] * 0.3);
            click(2100 * bright, 0.9, 0.35f * loud, 0.007);
            noise(900, 0.8, 200, 0.08f * loud, 0.05);
            v.drive = 0.7f;
            v.pan = pan[i];
            break;
        }
        case A::HiHatClosed: case A::HiHatTight: case A::HiHatOpen: case A::HiHatPedal: case A::HiHatPedalSplash: {
            double t = 0.05;
            float amp = 0.55f;
            if (v.art == A::HiHatTight) t = 0.028;
            if (v.art == A::HiHatOpen) t = 0.5;
            if (v.art == A::HiHatPedal) { t = 0.035; amp = 0.35f; }
            if (v.art == A::HiHatPedalSplash) t = 0.28;
            metal(1.0, 9500 * bright, 7000, amp * loud, t);
            noise(9000 * bright, 0.7, 7000, 0.35f * amp * loud, t * 0.8);
            click(6000, 0.8, 0.25f * loud, 0.002);
            v.pan = 0.34f;
            break;
        }
        case A::RideBow: case A::RideEdge:
            cloud(18, 450, 7500, 0.045f * loud, 1.2, 3.2);
            metal(1.6, 6000, 3500, 0.06f * loud, 1.6);
            noise(7000, 0.6, 5000, (v.art == A::RideEdge ? 0.35f : 0.12f) * loud, v.art == A::RideEdge ? 1.4 : 0.5);
            click(5200, 1.2, 0.45f * loud, 0.008);
            v.pan = 0.66f;
            break;
        case A::RideBell:
            partial(782, 0.30f * loud, 2.2);
            partial(1611, 0.24f * loud, 1.9);
            partial(2347, 0.18f * loud, 1.5);
            partial(3229, 0.12f * loud, 1.2);
            partial(4477, 0.08f * loud, 0.9);
            cloud(8, 900, 6000, 0.03f * loud, 0.8, 2.0);
            click(3500, 1.0, 0.5f * loud, 0.005);
            v.pan = 0.66f;
            break;
        case A::Crash1: case A::Crash2: case A::Splash: {
            const double sc = v.art == A::Crash2 ? 0.88 : (v.art == A::Splash ? 1.5 : 1.0);
            const double t = v.art == A::Splash ? 0.55 : 1.9;
            cloud(28, 320 * sc, 9500, 0.04f * loud, t * 0.5, t);
            metal(1.25 * sc, 7000, 3800, 0.09f * loud, t * 0.7);
            noise(6000 * bright, 0.5, 3500, 0.5f * loud, t * 0.75);
            click(4500, 0.8, 0.4f * loud, 0.006);
            v.pan = v.art == A::Crash1 ? 0.28f : (v.art == A::Splash ? 0.42f : 0.72f);
            break;
        }
        case A::China: case A::Stack: {
            const bool stack = v.art == A::Stack;
            const double t = stack ? 0.22 : 1.15;
            cloud(stack ? 14 : 26, 260, 6500, 0.05f * loud, t * 0.4, t);
            metal(0.85, 4200, 2000, 0.16f * loud, t * 0.6);
            noise(3200, 0.7, 1500, 0.6f * loud, t * 0.8);
            click(3000, 0.9, 0.5f * loud, 0.005);
            v.drive = stack ? 2.6f : 2.0f;
            v.pan = 0.8f;
            break;
        }
        case A::Crash1Choke: case A::Crash2Choke: case A::Count:
            v.active = false;
            break;
    }
}

float DrumSynth::tick(Voice& v) {
    float out = 0;
    // Pitched body with a falling pitch envelope.
    if (v.bodyAmp > 1e-5f) {
        const double f = v.fEnd + (v.f0 - v.fEnd);
        v.f0 = v.fEnd + (v.f0 - v.fEnd) * v.sweep;
        v.phase += f / sr;
        if (v.phase >= 1.0) v.phase -= 1.0;
        out += static_cast<float>(std::sin(v.phase * kTwoPi)) * v.bodyAmp;
        v.bodyAmp *= v.bodyDecay;
    }
    // Damped partials (two multiplies per partial per sample).
    for (auto& p : v.partials) {
        const float re = p.re * p.cr - p.im * p.ci;
        const float im = p.re * p.ci + p.im * p.cr;
        p.re = re;
        p.im = im;
        out += im;
    }
    if (v.noiseAmp > 1e-5f) {
        const float n = rnd.nextFloat() * 2.0f - 1.0f;
        out += v.noiseHp.hp(v.noiseFilter.bp(n)) * v.noiseAmp * 2.0f;
        v.noiseAmp *= v.noiseDecay;
    }
    if (v.clickAmp > 1e-5f) {
        const float n = rnd.nextFloat() * 2.0f - 1.0f;
        out += v.clickFilter.bp(n) * v.clickAmp * 3.0f;
        v.clickAmp *= v.clickDecay;
    }
    if (v.metalAmp > 1e-5f) {
        float m = 0;
        for (size_t i = 0; i < 6; ++i) {
            v.metalPhase[i] += v.metalInc[i];
            if (v.metalPhase[i] >= 1.0) v.metalPhase[i] -= 1.0;
            m += v.metalPhase[i] < 0.5 ? 1.0f : -1.0f;
        }
        out += v.metalHp.hp(v.metalBp.bp(m * 0.25f)) * v.metalAmp * 2.0f;
        v.metalAmp *= v.metalDecay;
    }
    if (v.drive > 0) out = std::tanh(out * v.drive) / std::tanh(v.drive);
    if (v.fadeStep > 0) {
        v.fade -= v.fadeStep;
        if (v.fade <= 0) { v.active = false; return 0; }
        out *= v.fade;
    }
    // End of voice: everything has decayed.
    if ((v.age & 255) == 0) {
        float energy = v.bodyAmp + v.noiseAmp + v.clickAmp + v.metalAmp;
        for (const auto& p : v.partials) energy += std::abs(p.re) + std::abs(p.im);
        if (energy < 2e-4f && v.age > 256) v.active = false;
    }
    ++v.age;
    return out;
}

void DrumSynth::render(juce::AudioBuffer<float>& buffer, int start, int num) {
    const int chans = buffer.getNumChannels();
    if (chans == 0 || num <= 0) return;
    if (wet.getNumSamples() < num) wet.setSize(2, num, false, false, true);  // only if the host exceeds the prepared size
    wet.clear(0, num);
    float* L = wet.getWritePointer(0);
    float* R = wet.getWritePointer(1);
    for (auto& v : voices) {
        if (!v.active) continue;
        const float gl = std::sqrt(1.0f - v.pan), gr = std::sqrt(v.pan);
        for (int i = 0; i < num && v.active; ++i) {
            if (v.delay > 0) { --v.delay; continue; }
            const float x = tick(v) * gain * level * v.trim;
            L[i] += x * gl;
            R[i] += x * gr;
        }
    }
    // Room: add a little ambience on top of the dry kit.
    for (int ch = 0; ch < juce::jmin(chans, 2); ++ch) buffer.addFrom(ch, start, wet, ch, 0, num);
    if (chans == 1) buffer.addFrom(0, start, wet, 1, 0, num);
    if (roomAmount > 0) {
        room.processStereo(L, R, num);
        for (int ch = 0; ch < juce::jmin(chans, 2); ++ch) buffer.addFrom(ch, start, wet, ch, 0, num, roomAmount);
    }
}
