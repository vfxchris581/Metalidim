#include <algorithm>

#include "TestFramework.h"
#include "metalidim/Editing.h"
#include "metalidim/Song.h"

using namespace mdm;

TEST("editing: add replaces same-slot note, remove, move, velocity, articulation") {
    std::vector<Hit> hits;
    size_t a = edit::addNote(hits, 0, Articulation::Kick, 100);
    size_t b = edit::addNote(hits, kPPQ, Articulation::SnareCenter, 110);
    CHECK_EQ(hits.size(), static_cast<size_t>(2));
    CHECK(hits[a].limb == Limb::RightFoot);
    CHECK(hits[b].limb == Limb::LeftHand);
    CHECK(hits[a].flags & kFlagUser);
    edit::addNote(hits, 0, Articulation::Kick, 50);  // same slot → replaced
    CHECK_EQ(hits.size(), static_cast<size_t>(2));
    CHECK_EQ(static_cast<int>(hits[0].velocity), 50);
    edit::moveNotes(hits, {0}, kEighth, 4 * kPPQ);
    CHECK_EQ(hits[0].gridTick, static_cast<Tick>(kEighth));
    edit::moveNotes(hits, {0}, -100000, 4 * kPPQ);
    CHECK_EQ(hits[0].gridTick, static_cast<Tick>(0));
    edit::setVelocity(hits, {0, 1}, 200);
    CHECK_EQ(static_cast<int>(hits[0].velocity), 127);
    edit::scaleVelocity(hits, {0}, 0.5);
    CHECK_EQ(static_cast<int>(hits[0].velocity), 64);
    edit::setArticulation(hits, {1}, Articulation::Tom1);
    CHECK(hits[1].art == Articulation::Tom1);
    edit::removeNotes(hits, {1, 1, 0});
    CHECK(hits.empty());
}

TEST("editing: quantize full and partial strength") {
    std::vector<Hit> hits;
    edit::addNote(hits, 0, Articulation::Kick, 100);
    hits[0].tick = hits[0].gridTick = 250;  // just late of a 16th
    edit::quantize(hits, {0}, kSixteenth, 0.5);
    CHECK_EQ(hits[0].tick, static_cast<Tick>(245));
    CHECK_EQ(hits[0].gridTick, static_cast<Tick>(kSixteenth));
    edit::quantize(hits, {0}, kSixteenth, 1.0);
    CHECK_EQ(hits[0].tick, static_cast<Tick>(kSixteenth));
    // Two notes quantized onto the same slot merge.
    edit::addNote(hits, 250, Articulation::Kick, 90);
    hits[1].tick = 250;
    edit::quantize(hits, {0, 1}, kSixteenth, 1.0);
    CHECK_EQ(hits.size(), static_cast<size_t>(1));
}

TEST("editing: copy/paste keeps relative timing and selection; humanize selection only") {
    std::vector<Hit> hits;
    for (int i = 0; i < 8; ++i) edit::addNote(hits, i * kEighth, Articulation::RideBow, 100);
    auto clip = edit::copy(hits, {2, 3});
    CHECK_EQ(clip.size(), static_cast<size_t>(2));
    CHECK_EQ(clip[0].gridTick, static_cast<Tick>(0));
    CHECK_EQ(clip[1].gridTick, static_cast<Tick>(kEighth));
    auto sel = edit::paste(hits, clip, 8 * kEighth, 16 * kEighth);
    CHECK_EQ(sel.size(), static_cast<size_t>(2));
    CHECK_EQ(hits[sel[0]].gridTick, static_cast<Tick>(8 * kEighth));
    CHECK_EQ(hits.size(), static_cast<size_t>(10));
    auto none = edit::paste(hits, clip, 100 * kPPQ, 16 * kEighth);  // outside the section
    CHECK(none.empty());
    HumanizeContext hc;
    hc.settings.tightness = 0;
    hc.settings.amount = 1;
    hc.bpm = 120;
    auto before = hits;
    edit::humanize(hits, {0, 1, 2}, hc);
    for (size_t i = 3; i < hits.size(); ++i) { CHECK(hits[i].tick == before[i].tick); CHECK(hits[i].velocity == before[i].velocity); }
    bool changed = false;
    for (size_t i = 0; i < 3; ++i) changed |= hits[i].tick != before[i].tick || hits[i].velocity != before[i].velocity;
    CHECK(changed);
}
