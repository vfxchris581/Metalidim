// Section and song generation: resolves a coherent style per section, renders bars with
// phrase-aware variation and fills, adds transitions, then enforces physical playability
// and applies humanization.
#include <algorithm>
#include <cmath>

#include "Patterns.h"
#include "metalidim/Genre.h"
#include "metalidim/Meter.h"
#include "metalidim/Song.h"

namespace mdm {

using namespace detail;

// ---------------------------------------------------------------- Song helpers
double Song::bpmOf(size_t i) const { return sections[i].hasBpm ? sections[i].bpm : settings.bpm; }
TimeSignature Song::timeSigOf(size_t i) const { return sections[i].hasTimeSig ? sections[i].timeSig : settings.timeSig; }
Tick Song::sectionLength(size_t i) const { return timeSigOf(i).ticksPerBar() * sections[i].bars; }
Tick Song::sectionStart(size_t i) const {
    Tick t = 0;
    for (size_t k = 0; k < i && k < sections.size(); ++k) t += sectionLength(k);
    return t;
}
Tick Song::totalLength() const { return sectionStart(sections.size()); }
double Song::durationSeconds() const {
    double s = 0;
    for (size_t i = 0; i < sections.size(); ++i) s += ticksToSeconds(sectionLength(i), bpmOf(i));
    return s;
}
Section& Song::addSection(SectionType t, int bars) {
    Section s;
    s.id = nextSectionId++;
    s.type = t;
    s.bars = std::max(1, bars);
    s.seed = hashCombine(settings.seed, s.id * 7919ull);
    sections.push_back(s);
    return sections.back();
}

namespace {

PerformanceControls controlsFor(const Song& song, size_t i) {
    const Section& s = song.sections[i];
    return s.params.hasControls ? s.params.controls : song.settings.controls;
}

bool isHeavyGenre(Genre g) {
    return g == Genre::Death || g == Genre::TechDeath || g == Genre::Deathcore || g == Genre::Grindcore ||
           g == Genre::Metalcore || g == Genre::Groove || g == Genre::Thrash || g == Genre::Djent;
}

}  // namespace

// Resolve the style of a section deterministically from its seed (so neighbours can be queried).
SectionStyle detail::resolveSectionStyle(const Song& song, size_t i) {
    const Section& sec = song.sections[i];
    const auto& set = song.settings;
    const GenreProfile& prof = genreProfile(set.genre);
    const PerformanceControls ctl = controlsFor(song, i);
    const double bpm = song.bpmOf(i);
    Meter meter(song.timeSigOf(i));
    Rng rng(hashCombine(sec.seed, 0x5354594Cull));
    SectionStyle st;

    // Groove.
    st.groove = sec.params.groove;
    if (st.groove == GrooveStyle::Auto) {
        auto w = sectionGrooveWeights(set.genre, sec.type, ctl);
        auto mul = [&](GrooveStyle g, double m) { w[static_cast<size_t>(g)] *= m; };
        if (bpm < 140) { mul(GrooveStyle::ThrashSkank, 0.25); mul(GrooveStyle::DBeat, 0.5); }
        if (bpm > 110) mul(GrooveStyle::Doom, 0.1);
        if (bpm < 120) mul(GrooveStyle::Blast, 0.5);
        if (!set.kit.doublePedal) { mul(GrooveStyle::DoubleBass, 0.2); mul(GrooveStyle::Gallop, 0.4); }
        if (song.timeSigOf(i).num % 2 == 1 || song.timeSigOf(i).den == 8) mul(GrooveStyle::DBeat, 0.2);
        st.groove = static_cast<GrooveStyle>(rng.weighted(std::vector<double>(w.begin(), w.end())));
        if (st.groove == GrooveStyle::Auto) st.groove = GrooveStyle::StraightBeat;
    } else {
        rng.next();
    }

    // Blast type.
    st.blast = sec.params.blast;
    {
        auto w = prof.blastWeights;
        w[static_cast<size_t>(BlastStyle::Gravity)] *= 0.3 + 1.4 * ctl.technicalDifficulty;
        w[static_cast<size_t>(BlastStyle::Hyper)] *= 0.2 + 1.6 * ctl.technicalDifficulty;
        w[static_cast<size_t>(BlastStyle::Technical)] *= 0.2 + 1.6 * ctl.technicalDifficulty;
        w[0] = 0;
        BlastStyle pick = static_cast<BlastStyle>(rng.weighted(std::vector<double>(w.begin(), w.end())));
        if (st.blast == BlastStyle::Auto) st.blast = pick == BlastStyle::Auto ? BlastStyle::Traditional : pick;
    }

    // Kick pattern.
    st.kick = sec.params.kick;
    {
        auto w = prof.kickWeights;
        auto mul = [&](KickPattern k, double m) { w[static_cast<size_t>(k)] *= m; };
        mul(KickPattern::Straight32, 0.2 + 1.6 * ctl.technicalDifficulty);
        mul(KickPattern::Triplet32, 0.1 + 1.4 * ctl.technicalDifficulty);
        mul(KickPattern::VariableSpeed, 0.2 + 1.6 * ctl.technicalDifficulty);
        mul(KickPattern::Bursts, 0.4 + 1.2 * ctl.technicalDifficulty);
        mul(KickPattern::Straight16, 0.5 + ctl.doubleBass);
        w[0] = 0;
        KickPattern pick = static_cast<KickPattern>(rng.weighted(std::vector<double>(w.begin(), w.end())));
        if (st.kick == KickPattern::Auto) st.kick = pick == KickPattern::Auto ? KickPattern::Straight16 : pick;
    }

    // Cymbal voice.
    st.cymbal = sec.params.cymbal;
    {
        std::vector<double> w(prof.cymbalWeights.begin(), prof.cymbalWeights.end());
        auto mul = [&](CymbalVoice v, double m) { w[static_cast<size_t>(v)] *= m; };
        using GS = GrooveStyle;
        switch (st.groove) {
            case GS::Breakdown: mul(CymbalVoice::HiHatClosed, 0.05); mul(CymbalVoice::China, 3); mul(CymbalVoice::Crash, 2); mul(CymbalVoice::Stack, 2); mul(CymbalVoice::RideBell, 1.5); break;
            case GS::Blast: mul(CymbalVoice::HiHatClosed, 0.1); mul(CymbalVoice::HiHatOpen, 0.3); mul(CymbalVoice::Ride, 2); break;
            case GS::DoubleBass: case GS::Gallop:
                mul(CymbalVoice::HiHatClosed, set.kit.hiHatClutch ? 1.0 : 0.05); mul(CymbalVoice::Ride, 1.5); break;
            case GS::Doom: mul(CymbalVoice::HiHatClosed, 0.3); mul(CymbalVoice::Crash, 2); mul(CymbalVoice::Ride, 1.5); break;
            case GS::Djent: case GS::Polyrhythm: mul(CymbalVoice::RideBell, 2); mul(CymbalVoice::China, 2); mul(CymbalVoice::Stack, 2); break;
            case GS::ThrashSkank: mul(CymbalVoice::Ride, 1.4); mul(CymbalVoice::Crash, 1.4); break;
            default: break;
        }
        if (sec.type == SectionType::Breakdown) { mul(CymbalVoice::HiHatClosed, 0.1); mul(CymbalVoice::China, 3); mul(CymbalVoice::Crash, 2); mul(CymbalVoice::Stack, 2); }
        if (sec.type == SectionType::Verse || sec.type == SectionType::Intro) { mul(CymbalVoice::HiHatClosed, 1.6); mul(CymbalVoice::Crash, 0.6); }
        if (sec.type == SectionType::Chorus || sec.type == SectionType::Solo) { mul(CymbalVoice::Crash, 1.8); mul(CymbalVoice::Ride, 1.3); mul(CymbalVoice::China, 1.3); }
        mul(CymbalVoice::Crash, 0.5 + ctl.intensity);
        mul(CymbalVoice::China, 0.4 + ctl.intensity);
        if (!set.kit.hasChina) mul(CymbalVoice::China, 0);
        if (!set.kit.hasStack) mul(CymbalVoice::Stack, 0);
        w[0] = 0;
        CymbalVoice pick = static_cast<CymbalVoice>(rng.weighted(w));
        if (st.cymbal == CymbalVoice::Auto) st.cymbal = pick == CymbalVoice::Auto ? CymbalVoice::Ride : pick;
    }
    st.cymbalRate = sec.params.cymbalRate;
    if (st.cymbalRate == 0 && (st.cymbal == CymbalVoice::HiHatClosed) && ctl.cymbalActivity > 0.75 && bpm < 130 &&
        (st.groove == GrooveStyle::StraightBeat || st.groove == GrooveStyle::HalfTime))
        st.cymbalRate = 4;

    st.backbeat = (ctl.intensity > 0.75 && isHeavyGenre(set.genre) && rng.chance(0.5)) ? Articulation::SnareRimshot
                                                                                          : Articulation::SnareCenter;
    if (rng.chance(0.5)) { st.crashA = Articulation::Crash1; st.crashB = Articulation::Crash2; }
    else { st.crashA = Articulation::Crash2; st.crashB = Articulation::Crash1; }
    st.djentHalfTime = rng.chance(0.65);
    {
        std::vector<double> pw = {1.0, 0.7 * ctl.grooveComplexity + 0.2, 0.5 * ctl.grooveComplexity};
        const int groups[] = {3, 5, 7};
        st.polyGroup = groups[rng.weighted(pw)];
    }
    st.motif = makeMotif(st.groove, meter, rng, ctl.grooveComplexity, 0.35 + 0.35 * ctl.intensity + 0.3 * ctl.doubleBass);
    st.ghostDensity = std::clamp(static_cast<int>(std::lround(prof.ghostTendency * (0.4 + ctl.snareComplexity) * 3.0)), 0, 3);
    if (st.groove == GrooveStyle::Blast || st.groove == GrooveStyle::Breakdown) st.ghostDensity = 0;
    st.openHatPickups = st.cymbal == CymbalVoice::HiHatClosed && ctl.grooveComplexity > 0.35;
    st.rideBellAccents = st.cymbal == CymbalVoice::Ride && rng.chance(ctl.cymbalActivity * 0.5);
    st.fill = sec.params.fill;
    return st;
}

namespace {
SectionStyle resolveStyle(const Song& song, size_t i) { return resolveSectionStyle(song, i); }

std::string summarize(const SectionStyle& st, const KickPattern effectiveKick) {
    std::string s = grooveStyleName(st.groove);
    if (st.groove == GrooveStyle::Blast) s += std::string(" · ") + blastStyleName(st.blast);
    if (st.groove == GrooveStyle::DoubleBass || st.groove == GrooveStyle::Gallop)
        s += std::string(" · ") + kickPatternName(effectiveKick);
    static const char* cym[] = {"Auto", "Hi-Hat", "Open Hat", "Ride", "Ride Bell", "China", "Crash", "Stack"};
    s += std::string(" · ") + cym[static_cast<int>(st.cymbal)];
    return s;
}

GrooveFeel feelFor(const GenreProfile& prof, GrooveStyle g) {
    GrooveFeel f;
    double lay = prof.snareLayBackMs;
    if (g == GrooveStyle::HalfTime || g == GrooveStyle::Doom || g == GrooveStyle::Breakdown) lay *= 1.5;
    if (g == GrooveStyle::Blast || g == GrooveStyle::ThrashSkank) lay *= 0.15;
    f.snareMs = lay;
    f.cymbalMs = -prof.cymbalPushMs;
    f.kickMs = 0;
    f.tomMs = -1.5;
    return f;
}

struct FillPlan { Tick length = 0; bool endsSong = false; };

FillPlan planFill(const Song& song, size_t si, int bar, const Meter& meter, const PerformanceControls& ctl, Rng& rng,
                  SectionType nextType, bool hasNext) {
    const Section& sec = song.sections[si];
    FillPlan p;
    const auto& pulses = meter.pulses();
    const int np = static_cast<int>(pulses.size());
    auto lengthOfLastPulses = [&](int k) {
        k = std::clamp(k, 1, np);
        return meter.barTicks() - pulses[static_cast<size_t>(np - k)];
    };
    const bool last = bar == sec.bars - 1;
    if (last && sec.params.fillAtEnd) {
        int k = 1 + static_cast<int>(std::lround(ctl.fillLength * 2.0));
        if (hasNext && (nextType == SectionType::Chorus || nextType == SectionType::Breakdown || nextType == SectionType::Ending)) k += 1;
        if (sec.params.fillPulses > 0) k = sec.params.fillPulses;
        if (hasNext && nextType == SectionType::Ending) p.endsSong = true;
        p.length = lengthOfLastPulses(std::min(k, np));
        return p;
    }
    const double ff = ctl.fillFrequency;
    if (bar % 8 == 7 && rng.chance(0.25 + 0.7 * ff)) {
        p.length = lengthOfLastPulses(1 + (rng.chance(ctl.fillLength) ? 1 : 0));
    } else if (bar % 4 == 3 && rng.chance(0.1 + 0.6 * ff)) {
        p.length = rng.chance(0.5 + 0.5 * ctl.fillLength) ? lengthOfLastPulses(1) : kEighth;
    } else if (bar % 2 == 1 && ff > 0.75 && rng.chance((ff - 0.75) * 1.6)) {
        p.length = kEighth;
    }
    return p;
}

void addCrash(Sink& s, Tick t, Articulation crash, Limb foot, uint16_t flags) {
    bool replaced = false;
    for (auto& h : s.hits()) {
        if (h.gridTick != t || h.limb != Limb::RightHand) continue;
        if (isCymbal(h.art)) { h.art = crash; h.velocity = h.baseVelocity = 122; h.flags |= flags | kFlagAccent; replaced = true; }
    }
    if (!replaced) s.add(t, crash, 122, Limb::RightHand, flags | kFlagAccent);
    bool kick = false;
    for (auto& h : s.hits()) if (h.gridTick == t && h.art == Articulation::Kick) { kick = true; h.flags |= kFlagAccent; }
    if (!kick) s.add(t, Articulation::Kick, 118, foot, flags | kFlagAccent);
}

void renderEnding(const Song& song, size_t si, std::vector<Hit>& out, Rng& rng) {
    const Section& sec = song.sections[si];
    const auto& kit = song.settings.kit;
    Sink s(out);
    const Tick len = song.sectionLength(si);
    // Final unison hit: both crashes (or crash + china), kick, and a floor tom for weight.
    Hit& a = s.add(0, Articulation::Crash1, 125, Limb::RightHand, kFlagEnding | kFlagAccent);
    a.length = static_cast<int>(len);
    Hit& b = s.add(0, kit.hasSecondCrash ? Articulation::Crash2 : (kit.hasChina ? Articulation::China : Articulation::Crash1), 123,
                   Limb::LeftHand, kFlagEnding | kFlagAccent);
    b.length = static_cast<int>(len);
    Hit& k = s.add(0, Articulation::Kick, 124, Limb::RightFoot, kFlagEnding | kFlagAccent);
    k.length = static_cast<int>(len);
    // Optional choke for a tight stop.
    const PerformanceControls ctl = controlsFor(song, si);
    if (ctl.intensity > 0.6 && rng.chance(0.5) && sec.bars >= 1) {
        Tick t = song.timeSigOf(si).ticksPerBar() / 2;
        s.add(t, Articulation::Crash1Choke, 90, Limb::RightHand, kFlagEnding);
        if (kit.hasSecondCrash) s.add(t, Articulation::Crash2Choke, 90, Limb::LeftHand, kFlagEnding);
    }
}

// The left foot cannot hold the hi-hat closed while it plays the second kick pedal (unless the
// kit has a drop clutch). Decide once per section, like a drummer would: play those kicks with
// the right foot if one foot can manage them, otherwise ride the ride cymbal for the whole part.
bool resolveFootConflicts(std::vector<Hit>& hits, const GenerationSettings& set, double bpm) {
    if (set.kit.hiHatClutch) return false;
    bool closedHats = false, lfKicks = false;
    for (const auto& h : hits) {
        if (h.art == Articulation::HiHatClosed || h.art == Articulation::HiHatTight) closedHats = true;
        if (h.art == Articulation::Kick && h.limb == Limb::LeftFoot) lfKicks = true;
    }
    if (!closedHats || !lfKicks) return false;
    std::vector<Tick> kicks;
    for (const auto& h : hits) if (h.art == Articulation::Kick) kicks.push_back(h.gridTick);
    std::sort(kicks.begin(), kicks.end());
    kicks.erase(std::unique(kicks.begin(), kicks.end()), kicks.end());
    const Tick minGap = secondsToTicks(1.0 / limitsFor(set.skill).footPerSec, bpm);
    bool oneFootOk = true;
    for (size_t i = 1; i < kicks.size(); ++i) if (kicks[i] - kicks[i - 1] < minGap) { oneFootOk = false; break; }
    if (oneFootOk) {
        for (auto& h : hits) if (h.art == Articulation::Kick) h.limb = Limb::RightFoot;
        return false;
    }
    for (auto& h : hits)
        if (h.art == Articulation::HiHatClosed || h.art == Articulation::HiHatTight) h.art = Articulation::RideBow;
    return true;
}

}  // namespace

// ---------------------------------------------------------------- Generator
HumanizeContext Generator::humanizeContextFor(const Song& song, size_t index) {
    const Section& sec = song.sections[index];
    const GenreProfile& prof = genreProfile(song.settings.genre);
    HumanizeContext hc;
    hc.settings = song.settings.humanize;
    if (sec.humanizeBoost > 0) {
        hc.settings.amount += sec.humanizeBoost * (1.0 - hc.settings.amount);
        hc.settings.tightness = std::max(0.0, hc.settings.tightness - 0.3 * sec.humanizeBoost);
        hc.settings.velocityVariation += sec.humanizeBoost * (1.0 - hc.settings.velocityVariation) * 0.5;
    }
    hc.skill = song.settings.skill;
    hc.bpm = song.bpmOf(index);
    hc.intensity = controlsFor(song, index).intensity;
    hc.kickConsistency = prof.kickConsistency;
    hc.leadRightFoot = song.settings.leadRightFoot;
    SectionStyle st = resolveStyle(song, index);
    hc.feel = feelFor(prof, st.groove);
    hc.seed = hashCombine(hashCombine(sec.seed, sec.id), 0x48554Dull + sec.humanizeSalt);
    return hc;
}

void Generator::generateSection(Song& song, size_t si) {
    if (si >= song.sections.size()) return;
    Section& sec = song.sections[si];
    const auto& set = song.settings;
    const GenreProfile& prof = genreProfile(set.genre);
    PerformanceControls ctl = controlsFor(song, si);
    const double bpm = song.bpmOf(si);
    const Meter meter(song.timeSigOf(si));
    Rng rng(hashCombine(sec.seed, 0x47454E52ull));
    std::vector<Hit> hits;

    const bool hasNext = si + 1 < song.sections.size();
    const SectionType nextType = hasNext ? song.sections[si + 1].type : SectionType::Ending;
    SectionStyle st = resolveStyle(song, si);
    SectionStyle nextStyle;
    if (hasNext) nextStyle = resolveStyle(song, si + 1);

    if (sec.type == SectionType::Ending) {
        renderEnding(song, si, hits, rng);
        sec.summary = "Ending hit";
    } else {
        if (hasNext && (nextType == SectionType::Chorus || nextType == SectionType::Breakdown))
            ctl.fillIntensity = std::min(1.0, ctl.fillIntensity + 0.2);
        Limb nextFoot = set.leadRightFoot ? Limb::RightFoot : Limb::LeftFoot;
        Sink sink(hits);
        BarContext c;
        c.meter = &meter;
        c.bpm = bpm;
        c.skill = set.skill;
        c.limits = limitsFor(set.skill);
        c.kit = &set.kit;
        c.profile = &prof;
        c.ctl = ctl;
        c.hum = set.humanize;
        c.sectionType = sec.type;
        c.style = &st;
        c.nextFoot = &nextFoot;
        c.leadRight = set.leadRightFoot;
        c.barsInSection = sec.bars;
        const int phraseBars = (st.groove == GrooveStyle::Djent || st.groove == GrooveStyle::Polyrhythm) ? 4 : 1 << 30;
        bool prevBarFilled = false;
        int crashToggle = 0;
        for (int b = 0; b < sec.bars; ++b) {
            c.barIndex = b;
            c.barStart = meter.barTicks() * b;
            c.globalStep0 = (b % phraseBars) * meter.sixteenthsPerBar();
            c.variation = (b % 8 == 7) ? 3 : (b % 4 == 3) ? 2 : (b % 2 == 1) ? 1 : 0;
            Rng barRng = rng.fork(static_cast<uint64_t>(b));
            // Fills draw from an occurrence-specific stream: a repeated chorus keeps its groove
            // but gets fresh fills, like a drummer playing the part again.
            Rng fillRng(hashCombine(hashCombine(sec.seed, sec.id), static_cast<uint64_t>(b) + 0x46494Cull));
            FillPlan fp = planFill(song, si, b, meter, ctl, fillRng, nextType, hasNext);
            const Tick fillStart = c.barEnd() - fp.length;
            renderGroove(c, c.barStart, fillStart, barRng, sink);

            // Small phrase variations on non-fill bars: kick pickup into the next bar.
            if (fp.length == 0 && c.variation >= 2 && st.groove != GrooveStyle::Blast && barRng.chance(0.3 + 0.5 * ctl.grooveComplexity)) {
                Tick t = c.barEnd() - kSixteenth;
                bool busy = false;
                for (const auto& h : hits) if (h.gridTick == t && h.art == Articulation::Kick) busy = true;
                if (!busy) sink.add(t, Articulation::Kick, 100, c.kit->doublePedal ? c.takeFoot() : Limb::RightFoot, kFlagNone);
            }
            if (fp.length > 0) {
                FillStyle fs = st.fill;
                if (fs == FillStyle::Auto && b == sec.bars - 1 && hasNext && nextStyle.groove == GrooveStyle::Blast &&
                    st.groove != GrooveStyle::Blast && fillRng.chance(0.6))
                    fs = FillStyle::BlastTransition;
                renderFill(c, fs, fillStart, c.barEnd(), fillRng, sink, fp.endsSong && b == sec.bars - 1 && fp.length >= kPPQ);
            }
            // Crashes: section entry, after a fill, and at 8-bar phrase starts in busy parts.
            const bool entry = b == 0 && sec.params.crashOnEntry;
            const bool phrase = b > 0 && b % 8 == 0 && ctl.cymbalActivity > 0.45;
            if (entry || prevBarFilled || phrase) {
                Articulation cr = (crashToggle++ % 2 == 0) ? st.crashA : st.crashB;
                cr = substitute(c, cr);
                addCrash(sink, c.barStart, cr, c.leadFoot(), entry ? kFlagTransition : kFlagNone);
            }
            prevBarFilled = fp.length >= kEighth;
        }
        sec.summary = summarize(st, feasibleKick(c, st.kick));
    }

    // Note lengths: short for drums, sustained for the ending.
    for (auto& h : hits) {
        if (!(h.flags & kFlagEnding) || h.length < kSixteenth) h.length = kPPQ / 8;
        h.length = std::max(1, h.length);
    }
    if (resolveFootConflicts(hits, set, bpm)) {
        const auto pos = sec.summary.find("Hi-Hat");
        if (pos != std::string::npos) sec.summary.replace(pos, 6, "Ride");
    }
    PhysicalModel pm(set.skill, set.kit, bpm);
    sec.lastReport = pm.enforce(hits);
    Humanizer hz(humanizeContextFor(song, si));
    hz.apply(hits);
    sec.hits = std::move(hits);
    sec.generated = true;
}

void Generator::generateAll(Song& song, bool includeLocked) {
    for (size_t i = 0; i < song.sections.size(); ++i) {
        if (song.sections[i].locked && song.sections[i].generated && !includeLocked) continue;
        generateSection(song, i);
    }
}

void Generator::rehumanizeSection(Song& song, size_t i) {
    if (i >= song.sections.size()) return;
    Section& sec = song.sections[i];
    sortHits(sec.hits);
    Humanizer hz(humanizeContextFor(song, i));
    hz.apply(sec.hits);
}

Song Generator::singlePart(const GenerationSettings& settings, SectionType type, int bars, const SectionParams& params) {
    Song song;
    song.settings = settings;
    song.title = std::string(genreName(settings.genre)) + " " + sectionTypeName(type);
    Section& s = song.addSection(type, bars);
    s.params = params;
    return song;
}

Song Generator::autoArrange(const GenerationSettings& settings, double targetSeconds) {
    Song song;
    song.settings = settings;
    song.title = std::string(genreName(settings.genre)) + " Song";
    const GenreProfile& prof = genreProfile(settings.genre);
    const double barSec = ticksToSeconds(settings.timeSig.ticksPerBar(), settings.bpm);
    int formBars = 0;
    for (const auto& t : prof.form) formBars += t.bars;
    double scale = 1.0;
    if (targetSeconds > 0) scale = std::clamp(targetSeconds / (formBars * barSec), 0.25, 4.0);
    Rng rng(hashCombine(settings.seed, 0x41525247ull));
    for (const auto& t : prof.form) {
        int bars = t.bars;
        if (t.type != SectionType::Ending) {
            bars = static_cast<int>(std::lround(t.bars * scale / 4.0)) * 4;
            bars = std::max(t.bars >= 4 ? 4 : t.bars, bars);
        }
        Section& s = song.addSection(t.type, bars);
        s.seed = hashCombine(settings.seed, rng.next());
    }
    // Repeated section types share their seed so a returning chorus is the same part.
    for (size_t i = 0; i < song.sections.size(); ++i)
        for (size_t j = 0; j < i; ++j)
            if (song.sections[j].type == song.sections[i].type && song.sections[i].type != SectionType::Ending) {
                song.sections[i].seed = song.sections[j].seed;
                break;
            }
    return song;
}

std::vector<Hit> Generator::flattenRange(const Song& song, size_t a, size_t b) {
    std::vector<Hit> out;
    for (size_t i = a; i <= b && i < song.sections.size(); ++i) {
        const Tick off = song.sectionStart(i) - song.sectionStart(a);
        for (Hit h : song.sections[i].hits) {
            h.tick += off;
            h.gridTick += off;
            out.push_back(h);
        }
    }
    std::stable_sort(out.begin(), out.end(), [](const Hit& x, const Hit& y) { return x.tick < y.tick; });
    return out;
}

std::vector<Hit> Generator::flatten(const Song& song) {
    if (song.sections.empty()) return {};
    return flattenRange(song, 0, song.sections.size() - 1);
}

}  // namespace mdm
