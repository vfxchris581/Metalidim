#include "metalidim/Genre.h"

#include <algorithm>

namespace mdm {

namespace {
using G = std::array<double, kGrooveStyleCount>;
using B = std::array<double, kBlastStyleCount>;
using K = std::array<double, kKickPatternCount>;
using F = std::array<double, kFillStyleCount>;
using C = std::array<double, 8>;
using S = SectionType;

//                 Auto Str  Half Dbl  Skank DBt  DBass Gal  Blast Brk  Djnt Poly Doom Tom
std::vector<GenreProfile> buildProfiles() {
    std::vector<GenreProfile> p;
    auto add = [&](Genre g, double lo, double hi, double def, TimeSignature ts, G gw, B bw, K kw, F fw, C cw,
                   double ghost, double kickCons, double snareLB, double cymPush, double tomBias,
                   std::vector<SectionTemplate> form) {
        GenreProfile x{g, lo, hi, def, ts, gw, bw, kw, fw, cw, ghost, kickCons, snareLB, cymPush, tomBias, std::move(form)};
        p.push_back(std::move(x));
    };
    const std::vector<SectionTemplate> classic = {{S::Intro, 4}, {S::Verse, 16}, {S::PreChorus, 8}, {S::Chorus, 16},
                                                  {S::Verse, 16}, {S::PreChorus, 8}, {S::Chorus, 16}, {S::Solo, 16},
                                                  {S::Bridge, 8}, {S::Chorus, 16}, {S::Outro, 8}, {S::Ending, 1}};
    const std::vector<SectionTemplate> extreme = {{S::Intro, 4}, {S::Verse, 16}, {S::Chorus, 8}, {S::Verse, 16},
                                                  {S::Bridge, 8}, {S::Breakdown, 8}, {S::Solo, 16}, {S::Chorus, 8},
                                                  {S::Outro, 8}, {S::Ending, 1}};
    const std::vector<SectionTemplate> core = {{S::Intro, 4}, {S::Verse, 16}, {S::PreChorus, 4}, {S::Chorus, 16},
                                               {S::Verse, 16}, {S::Chorus, 16}, {S::Breakdown, 16}, {S::Bridge, 8},
                                               {S::Chorus, 16}, {S::Ending, 1}};
    const std::vector<SectionTemplate> prog = {{S::Intro, 8}, {S::Verse, 16}, {S::PreChorus, 8}, {S::Chorus, 16},
                                               {S::Interlude, 8}, {S::Verse, 16}, {S::Chorus, 16}, {S::Solo, 16},
                                               {S::Bridge, 16}, {S::Chorus, 16}, {S::Outro, 8}, {S::Ending, 1}};
    const std::vector<SectionTemplate> doom = {{S::Intro, 8}, {S::Verse, 16}, {S::Chorus, 8}, {S::Verse, 16},
                                               {S::Chorus, 8}, {S::Bridge, 8}, {S::Solo, 8}, {S::Outro, 8},
                                               {S::Ending, 1}};
    const std::vector<SectionTemplate> grind = {{S::Intro, 2}, {S::Verse, 8}, {S::Breakdown, 4}, {S::Verse, 8},
                                                {S::Chorus, 4}, {S::Ending, 1}};
    const TimeSignature t44{4, 4};

    add(Genre::HeavyMetal, 100, 180, 140, t44,
        G{0, 6, 2, 1, 1, 0, 2, 2, 0, 0, 0, 0, 0, 1},
        B{0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0},
        K{0, 3, 4, 0, 0.5, 0, 3, 1, 1, 1, 1, 1, 0.5},
        F{0, 3, 6, 1, 1, 4, 0.5, 2, 0.5, 0, 2, 0, 2, 0},
        C{0, 5, 3, 4, 1, 0.5, 2, 0}, 0.5, 0.55, 4, 1, 0.7, classic);
    add(Genre::Thrash, 160, 250, 200, t44,
        G{0, 3, 1, 3, 8, 1, 4, 3, 1, 1, 0, 0, 0, 0},
        B{0, 2, 0, 0, 0, 0, 1, 0, 0, 1, 0},
        K{0, 2, 5, 0, 0.5, 0, 3, 1, 1, 2, 2, 1, 1},
        F{0, 2, 4, 2, 2, 5, 1, 1, 1, 0, 3, 0, 2, 0},
        C{0, 4, 2, 4, 1, 3, 4, 0}, 0.25, 0.75, 1, 3, 0.6, classic);
    add(Genre::Death, 140, 260, 200, t44,
        G{0, 1, 2, 2, 3, 1, 6, 2, 7, 2, 0, 0, 0, 0.5},
        B{0, 5, 2, 4, 2, 1, 2, 1, 1, 2, 1},
        K{0, 1, 6, 2, 2, 0.5, 2, 1, 1, 3, 2, 2, 2},
        F{0, 2, 4, 2, 3, 4, 3, 2, 2, 3, 2, 0, 2, 0},
        C{0, 2, 1, 5, 2, 4, 4, 1}, 0.15, 0.9, 0, 2, 0.65, extreme);
    add(Genre::TechDeath, 160, 280, 220, t44,
        G{0, 1, 2, 3, 2, 0, 6, 2, 7, 2, 2, 2, 0, 0.5},
        B{0, 4, 2, 3, 4, 3, 2, 2, 2, 2, 4},
        K{0, 1, 5, 4, 3, 1, 2, 2, 1, 4, 3, 2, 4},
        F{0, 1, 3, 3, 3, 3, 4, 3, 6, 3, 2, 3, 4, 0},
        C{0, 2, 1, 5, 3, 4, 3, 2}, 0.2, 0.92, 0, 1, 0.65, extreme);
    add(Genre::Progressive, 90, 190, 130, t44,
        G{0, 4, 3, 2, 1, 0, 3, 2, 1, 1, 3, 4, 0, 1.5},
        B{0, 2, 1, 1, 1, 0, 1, 1, 1, 0, 2},
        K{0, 3, 3, 2, 3, 1, 2, 2, 1, 3, 4, 2, 3},
        F{0, 2, 4, 3, 2, 3, 3, 4, 5, 0, 2, 6, 4, 0},
        C{0, 4, 2, 5, 4, 3, 2, 2}, 0.7, 0.6, 3, 1, 0.75, prog);
    add(Genre::Metalcore, 120, 200, 160, t44,
        G{0, 4, 4, 4, 2, 2, 4, 2, 1, 5, 1, 0, 0, 0.5},
        B{0, 2, 1, 1, 0, 0, 0, 0, 1, 1, 0},
        K{0, 3, 4, 1, 1, 0, 2, 1, 1, 2, 4, 2, 1},
        F{0, 2, 4, 3, 2, 4, 2, 2, 2, 1, 4, 1, 3, 0},
        C{0, 3, 3, 3, 3, 5, 4, 3}, 0.35, 0.85, 2, 2, 0.6, core);
    add(Genre::Deathcore, 100, 240, 150, t44,
        G{0, 1, 5, 2, 1, 0, 4, 1, 5, 8, 2, 1, 0, 0.5},
        B{0, 3, 1, 3, 2, 1, 1, 1, 2, 2, 1},
        K{0, 2, 4, 2, 2, 1, 1, 1, 1, 3, 5, 3, 2},
        F{0, 1, 3, 3, 3, 3, 3, 3, 3, 3, 3, 1, 4, 0},
        C{0, 1, 1, 2, 3, 6, 4, 4}, 0.15, 0.93, 3, 1, 0.65, core);
    add(Genre::Black, 140, 260, 200, t44,
        G{0, 2, 2, 1, 4, 1, 4, 1, 9, 0, 0, 0, 1, 0},
        B{0, 7, 3, 3, 1, 1, 2, 1, 2, 1, 0},
        K{0, 1, 6, 2, 3, 0, 1, 0, 1, 2, 1, 1, 1},
        F{0, 4, 3, 2, 3, 4, 2, 3, 1, 4, 2, 0, 1, 0},
        C{0, 1, 1, 6, 2, 2, 6, 0}, 0.1, 0.85, 0, 2, 0.5, extreme);
    add(Genre::Power, 140, 220, 180, t44,
        G{0, 4, 2, 2, 2, 0, 9, 4, 0, 0, 0, 0, 0, 0.5},
        B{0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0},
        K{0, 1, 8, 1, 1, 0, 4, 2, 1, 1, 0.5, 1, 1},
        F{0, 3, 6, 1, 3, 5, 1, 3, 1, 0, 2, 0, 3, 0},
        C{0, 2, 2, 5, 3, 2, 5, 0}, 0.3, 0.85, 1, 2, 0.7, classic);
    add(Genre::Groove, 90, 160, 120, t44,
        G{0, 6, 5, 2, 0.5, 0, 3, 3, 0, 5, 1, 0, 0, 1},
        B{0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0},
        K{0, 4, 2, 1, 2, 0, 3, 2, 1, 3, 5, 2, 1},
        F{0, 3, 5, 2, 2, 4, 1, 4, 1, 0, 3, 0, 3, 0},
        C{0, 4, 5, 3, 2, 4, 4, 2}, 0.5, 0.75, 6, 0, 0.7, classic);
    add(Genre::Djent, 100, 170, 130, t44,
        G{0, 1, 6, 2, 0, 0, 2, 1, 0, 4, 9, 6, 0, 0.5},
        B{0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1},
        K{0, 2, 2, 2, 1, 1, 0, 0, 0, 3, 9, 3, 1},
        F{0, 1, 2, 3, 2, 2, 3, 3, 5, 0, 3, 6, 4, 0},
        C{0, 2, 2, 3, 3, 5, 2, 5}, 0.5, 0.88, 5, 0, 0.6, prog);
    add(Genre::Industrial, 100, 160, 125, t44,
        G{0, 8, 4, 2, 1, 0, 3, 1, 0, 2, 1, 0, 0, 3},
        B{0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0},
        K{0, 5, 3, 1, 0, 0, 1, 1, 2, 1, 3, 2, 0},
        F{0, 4, 4, 1, 1, 3, 1, 1, 0, 0, 4, 0, 2, 0},
        C{0, 6, 3, 2, 2, 3, 3, 3}, 0.2, 0.97, 1, 0, 0.6, classic);
    add(Genre::Doom, 50, 95, 70, t44,
        G{0, 3, 5, 0, 0, 0, 1, 0, 0, 2, 0, 0, 9, 2},
        B{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
        K{0, 6, 1, 0.5, 2, 0, 1, 0, 0, 2, 1, 2, 0.5},
        F{0, 3, 7, 0, 1, 2, 0.5, 4, 0, 0, 3, 0, 4, 0},
        C{0, 2, 4, 5, 2, 2, 6, 0}, 0.4, 0.5, 10, -1, 0.9, doom);
    add(Genre::MeloDeath, 140, 230, 180, t44,
        G{0, 3, 2, 3, 4, 1, 7, 3, 4, 2, 0, 0, 0, 0.5},
        B{0, 5, 2, 3, 0.5, 0, 2, 1, 1, 1, 0.5},
        K{0, 2, 7, 1, 1, 0, 3, 1, 1, 2, 2, 1, 1},
        F{0, 2, 5, 2, 3, 5, 2, 2, 1, 2, 3, 0, 3, 0},
        C{0, 2, 2, 5, 2, 3, 5, 0}, 0.2, 0.88, 1, 2, 0.65, extreme);
    add(Genre::Grindcore, 160, 290, 230, t44,
        G{0, 1, 1, 2, 3, 6, 2, 0, 9, 2, 0, 0, 0, 0},
        B{0, 5, 4, 2, 2, 4, 4, 2, 1, 5, 0},
        K{0, 3, 4, 1, 0, 0, 0, 0, 1, 1, 1, 1, 0},
        F{0, 4, 3, 2, 1, 4, 2, 1, 0, 5, 3, 0, 0, 0},
        C{0, 2, 2, 3, 1, 4, 5, 2}, 0.05, 0.85, 0, 2, 0.4, grind);
    add(Genre::Hardcore, 120, 220, 170, t44,
        G{0, 4, 4, 4, 3, 7, 1, 1, 0.5, 5, 0, 0, 0, 0.5},
        B{0, 1, 0, 0, 0, 0, 1, 0, 0, 1, 0},
        K{0, 4, 1, 0, 0, 0, 1, 1, 2, 0.5, 3, 3, 0},
        F{0, 4, 4, 3, 0.5, 4, 0, 1, 0, 0, 4, 0, 1, 0},
        C{0, 4, 4, 2, 1, 5, 5, 2}, 0.2, 0.8, 2, 2, 0.5, core);
    return p;
}
}  // namespace

const GenreProfile& genreProfile(Genre g) {
    static const std::vector<GenreProfile> profiles = buildProfiles();
    return profiles[static_cast<size_t>(g)];
}

std::array<double, kGrooveStyleCount> sectionGrooveWeights(Genre g, SectionType t, const PerformanceControls& c) {
    auto w = genreProfile(g).grooveWeights;
    auto mul = [&](GrooveStyle s, double m) { w[static_cast<size_t>(s)] *= m; };
    using GS = GrooveStyle;
    switch (t) {
        case S::Intro: mul(GS::Blast, 0.4); mul(GS::TomGroove, 3); mul(GS::HalfTime, 2); mul(GS::Doom, 1.5); break;
        case S::Verse: break;
        case S::PreChorus: mul(GS::HalfTime, 1.5); mul(GS::Gallop, 1.5); mul(GS::DoubleBass, 1.3); break;
        case S::Chorus: mul(GS::DoubleBass, 1.6); mul(GS::StraightBeat, 1.3); mul(GS::Blast, 1.2); mul(GS::TomGroove, 0.3); break;
        case S::Bridge: mul(GS::HalfTime, 2); mul(GS::Polyrhythm, 2); mul(GS::TomGroove, 2); break;
        case S::Breakdown:
            for (auto& x : w) x *= 0.15;
            mul(GS::Breakdown, 40); mul(GS::HalfTime, 10); mul(GS::Djent, 6); break;
        case S::Solo: mul(GS::DoubleBass, 2); mul(GS::ThrashSkank, 1.5); mul(GS::Breakdown, 0.2); break;
        case S::Interlude: mul(GS::HalfTime, 2); mul(GS::TomGroove, 2); mul(GS::Blast, 0.3); mul(GS::Polyrhythm, 2); break;
        case S::Outro: mul(GS::HalfTime, 2); mul(GS::Doom, 2); mul(GS::Breakdown, 2); break;
        case S::Ending: break;
        default: break;
    }
    // Performance controls steer the vocabulary.
    mul(GS::DoubleBass, 0.4 + 1.6 * c.doubleBass);
    mul(GS::Gallop, 0.6 + 0.8 * c.doubleBass);
    mul(GS::Blast, 0.2 + 1.8 * c.blast);
    mul(GS::Polyrhythm, 0.3 + 1.4 * c.grooveComplexity);
    mul(GS::Djent, 0.5 + c.grooveComplexity);
    mul(GS::TomGroove, 0.4 + 1.6 * c.tomActivity);
    mul(GS::StraightBeat, 1.4 - 0.8 * c.intensity);
    w[0] = 0;
    return w;
}

}  // namespace mdm
