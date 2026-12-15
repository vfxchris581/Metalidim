#include "metalidim/Editing.h"

#include <algorithm>
#include <cmath>

#include "metalidim/Performance.h"

namespace mdm {
namespace edit {

namespace {
constexpr uint16_t kSelMark = 0x2000;  // temporary marker while re-sorting

void dedupe(std::vector<Hit>& hits) {
    // Same articulation at the same grid tick: keep the most recent edit (user flag wins).
    std::stable_sort(hits.begin(), hits.end(), [](const Hit& a, const Hit& b) {
        if (a.gridTick != b.gridTick) return a.gridTick < b.gridTick;
        return static_cast<int>(a.art) < static_cast<int>(b.art);
    });
    std::vector<Hit> out;
    for (const Hit& h : hits) {
        if (!out.empty() && out.back().gridTick == h.gridTick && out.back().art == h.art &&
            !(h.flags & kFlagGrace) && !(out.back().flags & kFlagGrace)) {
            if ((h.flags & kFlagUser) || !(out.back().flags & kFlagUser)) out.back() = h;
            continue;
        }
        out.push_back(h);
    }
    hits.swap(out);
}

Limb defaultLimb(Articulation a) {
    std::vector<Hit> one(1);
    one[0].art = a;
    one[0].limb = Limb::None;
    assignDefaultLimbs(one, true);
    return one[0].limb;
}
}  // namespace

size_t addNote(std::vector<Hit>& hits, Tick tick, Articulation art, int velocity, int length) {
    Hit h;
    h.tick = h.gridTick = std::max<Tick>(0, tick);
    h.art = art;
    h.velocity = h.baseVelocity = static_cast<uint8_t>(std::clamp(velocity, 1, 127));
    h.length = std::max(1, length);
    h.flags = kFlagUser;
    h.limb = defaultLimb(art);
    for (auto it = hits.begin(); it != hits.end(); ++it)
        if (it->gridTick == h.gridTick && it->art == art && !(it->flags & kFlagGrace)) { hits.erase(it); break; }
    h.flags |= kSelMark;
    hits.push_back(h);
    sortHits(hits);
    size_t idx = 0;
    for (size_t i = 0; i < hits.size(); ++i)
        if (hits[i].flags & kSelMark) { hits[i].flags &= static_cast<uint16_t>(~kSelMark); idx = i; }
    return idx;
}

void removeNotes(std::vector<Hit>& hits, std::vector<size_t> idx) {
    std::sort(idx.begin(), idx.end());
    idx.erase(std::unique(idx.begin(), idx.end()), idx.end());
    for (auto it = idx.rbegin(); it != idx.rend(); ++it)
        if (*it < hits.size()) hits.erase(hits.begin() + static_cast<long>(*it));
}

void moveNotes(std::vector<Hit>& hits, const std::vector<size_t>& idx, Tick delta, Tick maxTick) {
    for (size_t i : idx) {
        if (i >= hits.size()) continue;
        Hit& h = hits[i];
        h.gridTick = std::clamp<Tick>(h.gridTick + delta, 0, std::max<Tick>(0, maxTick - 1));
        h.tick = std::clamp<Tick>(h.tick + delta, 0, std::max<Tick>(0, maxTick - 1));
        h.flags |= kFlagUser;
    }
}

void setArticulation(std::vector<Hit>& hits, const std::vector<size_t>& idx, Articulation art) {
    for (size_t i : idx) {
        if (i >= hits.size()) continue;
        hits[i].art = art;
        hits[i].limb = defaultLimb(art);
        hits[i].flags |= kFlagUser;
    }
}

void setVelocity(std::vector<Hit>& hits, const std::vector<size_t>& idx, int v) {
    for (size_t i : idx) if (i < hits.size()) {
        hits[i].velocity = hits[i].baseVelocity = static_cast<uint8_t>(std::clamp(v, 1, 127));
        hits[i].flags |= kFlagUser;
    }
}

void scaleVelocity(std::vector<Hit>& hits, const std::vector<size_t>& idx, double f, int off) {
    for (size_t i : idx) if (i < hits.size()) {
        int v = static_cast<int>(std::lround(hits[i].velocity * f)) + off;
        hits[i].velocity = static_cast<uint8_t>(std::clamp(v, 1, 127));
        hits[i].flags |= kFlagUser;
    }
}

void setLength(std::vector<Hit>& hits, const std::vector<size_t>& idx, int len) {
    for (size_t i : idx) if (i < hits.size()) hits[i].length = std::max(1, len);
}

void quantize(std::vector<Hit>& hits, const std::vector<size_t>& idx, Tick grid, double strength) {
    if (grid <= 0) return;
    strength = std::clamp(strength, 0.0, 1.0);
    for (size_t i : idx) {
        if (i >= hits.size()) continue;
        Hit& h = hits[i];
        if (h.flags & kFlagGrace) continue;
        const Tick snapped = static_cast<Tick>(std::llround(static_cast<double>(h.tick) / static_cast<double>(grid))) * grid;
        h.tick = h.tick + static_cast<Tick>(std::llround(static_cast<double>(snapped - h.tick) * strength));
        if (strength >= 1.0) h.gridTick = snapped;
        else h.gridTick = static_cast<Tick>(std::llround(static_cast<double>(h.gridTick) / static_cast<double>(grid))) * grid;
        h.flags |= kFlagUser;
    }
    dedupe(hits);
}

void humanize(std::vector<Hit>& hits, const std::vector<size_t>& idx, const HumanizeContext& ctx) {
    std::vector<Hit> sel;
    for (size_t i : idx) if (i < hits.size()) sel.push_back(hits[i]);
    sortHits(sel);
    Humanizer(ctx).apply(sel);
    size_t k = 0;
    std::vector<size_t> sorted = idx;
    std::sort(sorted.begin(), sorted.end(), [&](size_t a, size_t b) {
        if (hits[a].gridTick != hits[b].gridTick) return hits[a].gridTick < hits[b].gridTick;
        return static_cast<int>(hits[a].art) < static_cast<int>(hits[b].art);
    });
    for (size_t i : sorted) if (i < hits.size() && k < sel.size()) { hits[i].tick = sel[k].tick; hits[i].velocity = sel[k].velocity; ++k; }
}

std::vector<Hit> copy(const std::vector<Hit>& hits, const std::vector<size_t>& idx) {
    std::vector<Hit> c;
    Tick first = -1;
    for (size_t i : idx) if (i < hits.size() && (first < 0 || hits[i].gridTick < first)) first = hits[i].gridTick;
    for (size_t i : idx) if (i < hits.size()) {
        Hit h = hits[i];
        h.gridTick -= first;
        h.tick -= first;
        c.push_back(h);
    }
    return c;
}

std::vector<size_t> paste(std::vector<Hit>& hits, const std::vector<Hit>& clip, Tick at, Tick maxTick) {
    for (auto& h : hits) h.flags &= static_cast<uint16_t>(~kSelMark);
    for (Hit h : clip) {
        h.gridTick += at;
        h.tick += at;
        if (h.gridTick < 0 || h.gridTick >= maxTick) continue;
        h.flags |= kFlagUser | kSelMark;
        hits.push_back(h);
    }
    dedupe(hits);
    std::vector<size_t> sel;
    for (size_t i = 0; i < hits.size(); ++i)
        if (hits[i].flags & kSelMark) { hits[i].flags &= static_cast<uint16_t>(~kSelMark); sel.push_back(i); }
    return sel;
}

void sortKeepingSelection(std::vector<Hit>& hits, std::vector<size_t>& selection) {
    for (auto& h : hits) h.flags &= static_cast<uint16_t>(~kSelMark);
    for (size_t i : selection) if (i < hits.size()) hits[i].flags |= kSelMark;
    sortHits(hits);
    selection.clear();
    for (size_t i = 0; i < hits.size(); ++i)
        if (hits[i].flags & kSelMark) { hits[i].flags &= static_cast<uint16_t>(~kSelMark); selection.push_back(i); }
}

}  // namespace edit
}  // namespace mdm
