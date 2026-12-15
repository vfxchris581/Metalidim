#include "Playback.h"

#include <algorithm>

using namespace mdm;

double PlaybackData::tickToSeconds(Tick t) const {
    double s = 0;
    for (size_t i = 0; i < tempo.size(); ++i) {
        const Tick start = tempo[i].first;
        const Tick end = i + 1 < tempo.size() ? tempo[i + 1].first : std::max(t, start);
        if (t <= end || i + 1 == tempo.size()) return s + mdm::ticksToSeconds(t - start, tempo[i].second);
        s += mdm::ticksToSeconds(end - start, tempo[i].second);
    }
    return mdm::ticksToSeconds(t, 120);
}

double PlaybackData::ticksForSeconds(Tick from, double seconds) const {
    double bpm = tempo.empty() ? 120 : tempo.front().second;
    for (const auto& tp : tempo) if (tp.first <= from) bpm = tp.second;
    return seconds * bpm / 60.0 * kPPQ;
}

size_t PlaybackData::firstEventAtOrAfter(Tick t) const {
    return static_cast<size_t>(std::lower_bound(events.begin(), events.end(), t, [](const PlayEvent& e, Tick x) { return e.tick < x; }) -
                               events.begin());
}

std::shared_ptr<const PlaybackData> buildPlayback(const Song& song, const DrumMap& map,
                                                  const std::array<bool, kArticulationCount>& audible, int loopSection) {
    auto d = std::make_shared<PlaybackData>();
    d->channel = map.channel;
    for (int i = 0; i < kArticulationCount; ++i) d->noteOf[static_cast<size_t>(i)] = map.noteFor(static_cast<Articulation>(i));
    for (int n = 0; n < 128; ++n) {
        Articulation a;
        d->articulationOf[static_cast<size_t>(n)] = map.articulationForNote(n, a) ? static_cast<int>(a) : -1;
    }
    d->length = song.totalLength();
    for (size_t i = 0; i < song.sections.size(); ++i) d->tempo.emplace_back(song.sectionStart(i), song.bpmOf(i));
    if (d->tempo.empty()) d->tempo.emplace_back(0, song.settings.bpm);
    for (const Hit& h : Generator::flatten(song)) {
        if (!audible[static_cast<size_t>(h.art)]) continue;
        const int note = map.noteFor(h.art);
        if (note < 0) continue;
        const Tick on = std::max<Tick>(0, h.tick);
        d->events.push_back({on, note, std::clamp<int>(h.velocity, 1, 127), h.art});
        d->events.push_back({on + std::max(1, h.length), note, 0, h.art});
    }
    std::stable_sort(d->events.begin(), d->events.end(), [](const PlayEvent& a, const PlayEvent& b) {
        if (a.tick != b.tick) return a.tick < b.tick;
        return (a.velocity == 0) > (b.velocity == 0);
    });
    if (loopSection >= 0 && loopSection < static_cast<int>(song.sections.size())) {
        d->loopStart = song.sectionStart(static_cast<size_t>(loopSection));
        d->loopEnd = d->loopStart + song.sectionLength(static_cast<size_t>(loopSection));
    }
    return d;
}
