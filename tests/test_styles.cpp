// Style signature tests: each groove, blast, kick pattern and fill does what a drummer would expect.
#include <map>

#include "TestHelpers.h"

using namespace mdm;
using th::validateSection;

namespace {
struct Part {
    Song song;
    const Section& sec() const { return song.sections[0]; }
    std::vector<Hit> bar(int b) const {
        std::vector<Hit> out;
        const Tick bt = song.timeSigOf(0).ticksPerBar();
        for (auto& h : sec().hits) if (h.gridTick >= bt * b && h.gridTick < bt * (b + 1) && !(h.flags & kFlagGrace)) out.push_back(h);
        return out;
    }
};

Part make(Genre g, double bpm, SkillLevel sk, SectionParams p, int bars = 4, uint64_t seed = 1) {
    GenerationSettings s;
    s.genre = g;
    s.bpm = bpm;
    s.skill = sk;
    s.seed = seed;
    s.humanize.ghostNotes = false;
    p.fillAtEnd = false;
    s.controls.fillFrequency = 0.0;
    Part part{Generator::singlePart(s, SectionType::Verse, bars, p)};
    Generator::generateAll(part.song);
    validateSection(part.song, 0);
    return part;
}

std::set<Tick> ticksOf(const std::vector<Hit>& hits, std::initializer_list<Articulation> arts, Tick barStart = 0) {
    std::set<Tick> t;
    for (auto& h : hits) for (auto a : arts) if (h.art == a) t.insert(h.gridTick - barStart);
    return t;
}
const auto kSnares = {Articulation::SnareCenter, Articulation::SnareRimshot};
}  // namespace

TEST("styles: every groove × skill × tempo combination is playable") {
    for (int g = 1; g < kGrooveStyleCount; ++g)
        for (int sk = 0; sk < 4; ++sk)
            for (double bpm : {90.0, 160.0, 240.0}) {
                SectionParams p;
                p.groove = static_cast<GrooveStyle>(g);
                p.fillAtEnd = true;
                GenerationSettings s;
                s.genre = Genre::Death;
                s.bpm = bpm;
                s.skill = static_cast<SkillLevel>(sk);
                s.controls.fillFrequency = 0.8;
                Song song = Generator::singlePart(s, SectionType::Verse, 8, p);
                Generator::generateAll(song);
                validateSection(song, 0);
            }
}

TEST("styles: every blast × kick pattern × fill style is playable") {
    for (int b = 1; b < kBlastStyleCount; ++b)
        for (int sk = 0; sk < 4; ++sk) {
            SectionParams p;
            p.groove = GrooveStyle::Blast;
            p.blast = static_cast<BlastStyle>(b);
            make(Genre::Death, 230, static_cast<SkillLevel>(sk), p, 4, 2);
            make(Genre::Death, 140, static_cast<SkillLevel>(sk), p, 4, 3);
        }
    for (int k = 1; k < kKickPatternCount; ++k)
        for (int sk = 0; sk < 4; ++sk) {
            SectionParams p;
            p.groove = GrooveStyle::DoubleBass;
            p.kick = static_cast<KickPattern>(k);
            make(Genre::Death, 200, static_cast<SkillLevel>(sk), p);
        }
    for (int f = 1; f < kFillStyleCount; ++f)
        for (double bpm : {80.0, 180.0, 260.0}) {
            SectionParams p;
            p.fill = static_cast<FillStyle>(f);
            p.fillPulses = 4;
            GenerationSettings s;
            s.genre = Genre::TechDeath;
            s.bpm = bpm;
            Song song = Generator::singlePart(s, SectionType::Verse, 2, p);
            Song two = song;
            two.addSection(SectionType::Chorus, 2);
            Generator::generateAll(two);
            validateSection(two, 0);
            int fillNotes = 0;
            for (auto& h : two.sections[0].hits) if (h.gridTick >= two.timeSigOf(0).ticksPerBar() && (h.flags & kFlagFill)) ++fillNotes;
            CHECK_MSG(fillNotes >= 3, fillStyleId(static_cast<FillStyle>(f)) << " @" << bpm << ": fill too small (" << fillNotes << ")");
        }
}

TEST("styles: traditional blast alternates kick+cymbal with snare") {
    SectionParams p;
    p.groove = GrooveStyle::Blast;
    p.blast = BlastStyle::Traditional;
    p.cymbal = CymbalVoice::Ride;
    Part part = make(Genre::Black, 200, SkillLevel::Professional, p);
    auto bar = part.bar(1);
    const Tick b1 = part.song.timeSigOf(0).ticksPerBar();
    auto kicks = ticksOf(bar, {Articulation::Kick}, b1);
    auto snares = ticksOf(bar, kSnares, b1);
    auto rides = ticksOf(bar, {Articulation::RideBow, Articulation::Crash1, Articulation::Crash2}, b1);
    CHECK_EQ(kicks.size(), static_cast<size_t>(8));
    CHECK_EQ(snares.size(), static_cast<size_t>(8));
    for (Tick t : kicks) { CHECK(t % kEighth == 0); CHECK(rides.count(t)); CHECK(!snares.count(t)); }
    for (Tick t : snares) CHECK(t % kEighth == kSixteenth);
}

TEST("styles: hammer blast is kick + snare + cymbal in unison") {
    SectionParams p;
    p.groove = GrooveStyle::Blast;
    p.blast = BlastStyle::Hammer;
    p.cymbal = CymbalVoice::China;
    Part part = make(Genre::Deathcore, 200, SkillLevel::Professional, p);
    const Tick b1 = part.song.timeSigOf(0).ticksPerBar();
    auto bar = part.bar(1);
    auto k = ticksOf(bar, {Articulation::Kick}, b1), s = ticksOf(bar, kSnares, b1);
    CHECK(k == s);
    CHECK(k.size() >= 4);
}

TEST("styles: gravity blast uses a one-handed snare roll above single-stroke speed") {
    SectionParams p;
    p.groove = GrooveStyle::Blast;
    p.blast = BlastStyle::Gravity;
    Part part = make(Genre::TechDeath, 150, SkillLevel::Professional, p);
    int gravity = 0;
    for (auto& h : part.bar(1)) if (h.flags & kFlagGravity) { ++gravity; CHECK(h.limb == Limb::LeftHand); }
    CHECK(gravity >= 16);
    // Gravity rate is above the pro single-stroke limit for one hand, which is the point of the technique.
    CHECK(gravity * 1.0 / ticksToSeconds(part.song.timeSigOf(0).ticksPerBar(), 150) > limitsFor(SkillLevel::Professional).handSinglesPerSec);
}

TEST("styles: continuous 16th double bass alternates feet with no gaps") {
    SectionParams p;
    p.groove = GrooveStyle::DoubleBass;
    p.kick = KickPattern::Straight16;
    Part part = make(Genre::Power, 180, SkillLevel::Professional, p);
    const Tick b1 = part.song.timeSigOf(0).ticksPerBar();
    auto bar = part.bar(1);
    std::vector<Hit> kicks;
    for (auto& h : bar) if (h.art == Articulation::Kick) kicks.push_back(h);
    CHECK_EQ(kicks.size(), static_cast<size_t>(16));
    for (size_t i = 0; i < kicks.size(); ++i) {
        CHECK_EQ(kicks[i].gridTick - b1, static_cast<Tick>(i) * kSixteenth);
        if (i) CHECK(kicks[i].limb != kicks[i - 1].limb);
    }
    // Snare backbeats on 2 and 4.
    auto sn = ticksOf(bar, kSnares, b1);
    CHECK(sn.count(kPPQ) && sn.count(3 * kPPQ));
}

TEST("styles: 32nd-note double bass needs the skill to play it") {
    SectionParams p;
    p.groove = GrooveStyle::DoubleBass;
    p.kick = KickPattern::Straight32;
    Part slow = make(Genre::TechDeath, 120, SkillLevel::Professional, p);
    int k32 = 0;
    for (auto& h : slow.bar(1)) if (h.art == Articulation::Kick) ++k32;
    CHECK_EQ(k32, 32);  // 32nds at 120 BPM = 8 strokes/s per foot
    Part fast = make(Genre::TechDeath, 220, SkillLevel::Intermediate, p);
    int kf = 0;
    for (auto& h : fast.bar(1)) if (h.art == Articulation::Kick) ++kf;
    CHECK(kf <= 16);  // downgraded to something an intermediate player can do
}

TEST("styles: gallop kick figure is 8th + two 16ths") {
    SectionParams p;
    p.groove = GrooveStyle::Gallop;
    p.kick = KickPattern::Gallop;
    Part part = make(Genre::HeavyMetal, 150, SkillLevel::Professional, p);
    const Tick b1 = part.song.timeSigOf(0).ticksPerBar();
    auto k = ticksOf(part.bar(1), {Articulation::Kick}, b1);
    for (Tick beat = 0; beat < 4 * kPPQ; beat += kPPQ) {
        CHECK(k.count(beat));
        CHECK(!k.count(beat + kSixteenth));
        CHECK(k.count(beat + 2 * kSixteenth));
        CHECK(k.count(beat + 3 * kSixteenth));
    }
}

TEST("styles: thrash skank beat — kick on downbeat 8ths, snare on upbeat 8ths") {
    SectionParams p;
    p.groove = GrooveStyle::ThrashSkank;
    Part part = make(Genre::Thrash, 200, SkillLevel::Professional, p);
    const Tick b1 = part.song.timeSigOf(0).ticksPerBar();
    auto bar = part.bar(1);
    auto sn = ticksOf(bar, kSnares, b1);
    CHECK_EQ(sn.size(), static_cast<size_t>(4));
    for (Tick t : sn) CHECK(t % kPPQ == kEighth);
    auto k = ticksOf(bar, {Articulation::Kick}, b1);
    for (Tick t = 0; t < 4 * kPPQ; t += kPPQ) CHECK(k.count(t));
}

TEST("styles: half-time and breakdown put the snare on 3") {
    for (GrooveStyle g : {GrooveStyle::HalfTime, GrooveStyle::Breakdown, GrooveStyle::Doom}) {
        SectionParams p;
        p.groove = g;
        Part part = make(g == GrooveStyle::Doom ? Genre::Doom : Genre::Deathcore, g == GrooveStyle::Doom ? 70 : 120,
                         SkillLevel::Professional, p);
        const Tick b1 = part.song.timeSigOf(0).ticksPerBar();
        auto sn = ticksOf(part.bar(1), kSnares, b1);
        CHECK_MSG(sn.size() == 1 && sn.count(2 * kPPQ), grooveStyleId(g) << ": snare not on 3");
    }
}

TEST("styles: djent kick motif cycles across the barline (polymeter)") {
    SectionParams p;
    p.groove = GrooveStyle::Djent;
    Part part = make(Genre::Djent, 120, SkillLevel::Professional, p, 4, 11);
    std::vector<std::set<Tick>> bars;
    for (int b = 0; b < 4; ++b) bars.push_back(ticksOf(part.bar(b), {Articulation::Kick}, part.song.timeSigOf(0).ticksPerBar() * b));
    // With an odd motif length, consecutive bars are not identical.
    bool differs = bars[1] != bars[2] || bars[2] != bars[3];
    CHECK(differs);
}

TEST("styles: polyrhythm accents every N sixteenths against the bar") {
    SectionParams p;
    p.groove = GrooveStyle::Polyrhythm;
    p.cymbal = CymbalVoice::China;
    Part part = make(Genre::Progressive, 120, SkillLevel::Professional, p);
    auto c = ticksOf(part.bar(0), {Articulation::China});
    std::vector<Tick> v(c.begin(), c.end());
    CHECK(v.size() >= 3);
    const Tick gap = v[2] - v[1];
    CHECK(gap == 3 * kSixteenth || gap == 5 * kSixteenth || gap == 7 * kSixteenth);
}

TEST("styles: fills use real stickings — hands alternate, toms move in order") {
    SectionParams p;
    p.groove = GrooveStyle::StraightBeat;
    p.fill = FillStyle::TomRun;
    p.fillPulses = 4;
    GenerationSettings s;
    s.genre = Genre::HeavyMetal;
    s.bpm = 140;
    s.humanize.flams = false;
    Song song = Generator::singlePart(s, SectionType::Verse, 1, p);
    song.addSection(SectionType::Chorus, 1);
    Generator::generateAll(song);
    validateSection(song, 0);
    std::vector<Hit> hands;
    for (auto& h : song.sections[0].hits) if ((h.flags & kFlagFill) && isHand(h.limb)) hands.push_back(h);
    CHECK(hands.size() >= 12);
    int alternations = 0;
    for (size_t i = 1; i < hands.size(); ++i) alternations += hands[i].limb != hands[i - 1].limb;
    CHECK(alternations >= static_cast<int>(hands.size()) / 2);
    // Left hand never ends up to the right of the right hand within a pair (no arm crossing).
    for (size_t i = 1; i < hands.size(); ++i) {
        if (hands[i].limb == Limb::LeftHand && hands[i - 1].limb == Limb::RightHand) {
            double l = PhysicalModel::piecePosition(pieceOf(hands[i].art));
            double r = PhysicalModel::piecePosition(pieceOf(hands[i - 1].art));
            CHECK(l <= r + 0.6);
        }
    }
}

TEST("styles: ghost notes are quiet and only off the beat") {
    GenerationSettings s;
    s.genre = Genre::Progressive;
    s.bpm = 100;
    s.controls.snareComplexity = 1.0;
    SectionParams p;
    p.groove = GrooveStyle::StraightBeat;
    Song song = Generator::singlePart(s, SectionType::Verse, 8, p);
    Generator::generateAll(song);
    int ghosts = 0;
    for (auto& h : song.sections[0].hits)
        if (h.art == Articulation::SnareGhost) { ++ghosts; CHECK(h.velocity < 60); CHECK(h.gridTick % kEighth != 0); }
    CHECK(ghosts > 0);
}
