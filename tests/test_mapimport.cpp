#include "TestFramework.h"
#include "metalidim/DrumMapImport.h"

using namespace mdm;

namespace {
int noteOf(const ImportedMap& m, Articulation a) { return m.map[a].note; }
}

TEST("map import: Cubase drum map (.drm) uses the output note and the names") {
    const std::string drm = R"(<?xml version="1.0" encoding="utf-8"?>
<DrumMap>
   <string name="Name" value="Eloy Drums" wide="true"/>
   <list name="Map" type="list">
      <item><int name="INote" value="36"/><int name="ONote" value="24"/><int name="Channel" value="-1"/><string name="Name" value="Kick" wide="true"/></item>
      <item><int name="INote" value="35"/><int name="ONote" value="23"/><string name="Name" value="Kick Left" wide="true"/></item>
      <item><int name="INote" value="38"/><int name="ONote" value="26"/><string name="Name" value="Snare Center" wide="true"/></item>
      <item><int name="INote" value="40"/><int name="ONote" value="28"/><string name="Name" value="Snare Rimshot" wide="true"/></item>
      <item><int name="INote" value="27"/><int name="ONote" value="27"/><string name="Name" value="Snare Flam" wide="true"/></item>
      <item><int name="INote" value="42"/><int name="ONote" value="42"/><string name="Name" value="Hi-Hat Closed Tip" wide="true"/></item>
      <item><int name="INote" value="43"/><int name="ONote" value="43"/><string name="Name" value="Hi-Hat Open 1" wide="true"/></item>
      <item><int name="INote" value="44"/><int name="ONote" value="44"/><string name="Name" value="Hi-Hat Open 2" wide="true"/></item>
      <item><int name="INote" value="48"/><int name="ONote" value="48"/><string name="Name" value="Hi-Hat Pedal" wide="true"/></item>
      <item><int name="INote" value="49"/><int name="ONote" value="49"/><string name="Name" value="Hi-Hat Open Pedal" wide="true"/></item>
      <item><int name="INote" value="52"/><int name="ONote" value="52"/><string name="Name" value="Crash 1" wide="true"/></item>
      <item><int name="INote" value="53"/><int name="ONote" value="53"/><string name="Name" value="Crash 1 Mute" wide="true"/></item>
      <item><int name="INote" value="54"/><int name="ONote" value="54"/><string name="Name" value="Crash 2" wide="true"/></item>
      <item><int name="INote" value="61"/><int name="ONote" value="61"/><string name="Name" value="Ride Bell" wide="true"/></item>
      <item><int name="INote" value="62"/><int name="ONote" value="62"/><string name="Name" value="Ride" wide="true"/></item>
      <item><int name="INote" value="65"/><int name="ONote" value="65"/><string name="Name" value="China 1" wide="true"/></item>
      <item><int name="INote" value="33"/><int name="ONote" value="33"/><string name="Name" value="Rack Tom 1" wide="true"/></item>
      <item><int name="INote" value="34"/><int name="ONote" value="34"/><string name="Name" value="Rack Tom 2" wide="true"/></item>
      <item><int name="INote" value="37"/><int name="ONote" value="37"/><string name="Name" value="Floor Tom 1" wide="true"/></item>
      <item><int name="INote" value="56"/><int name="ONote" value="56"/><string name="Name" value="Cowbell" wide="true"/></item>
   </list>
</DrumMap>)";
    auto notes = parseNoteNames(drm, "eloy.drm");
    CHECK_EQ(notes.size(), static_cast<size_t>(20));
    auto m = drumMapFromNames(notes, "Eloy Drums");
    CHECK_EQ(noteOf(m, Articulation::Kick), 24);           // output note, not the input note
    CHECK_EQ(noteOf(m, Articulation::SnareCenter), 26);    // not the flam
    CHECK_EQ(noteOf(m, Articulation::SnareRimshot), 28);
    CHECK_EQ(noteOf(m, Articulation::HiHatClosed), 42);
    CHECK_EQ(noteOf(m, Articulation::HiHatOpen), 44);      // the second opening
    CHECK_EQ(noteOf(m, Articulation::HiHatPedal), 48);
    CHECK_EQ(noteOf(m, Articulation::HiHatPedalSplash), 49);
    CHECK_EQ(noteOf(m, Articulation::Crash1), 52);
    CHECK_EQ(noteOf(m, Articulation::Crash1Choke), 53);
    CHECK_EQ(noteOf(m, Articulation::Crash2), 54);
    CHECK_EQ(noteOf(m, Articulation::RideBow), 62);
    CHECK_EQ(noteOf(m, Articulation::RideBell), 61);
    CHECK_EQ(noteOf(m, Articulation::China), 65);
    CHECK_EQ(noteOf(m, Articulation::Tom1), 33);
    CHECK_EQ(noteOf(m, Articulation::Tom2), 34);
    CHECK_EQ(noteOf(m, Articulation::FloorTom1), 37);
    CHECK(!m.ignored.empty());                             // the cowbell
    CHECK(m.map.validate().empty());
}

TEST("map import: Studio One pitch list, Reaper note names and CSV") {
    const std::string pitchlist = R"(<?xml version="1.0" encoding="UTF-8"?>
<Music.PitchNameList title="MODO Drum">
  <Music.PitchName pitch="36" name="Kick"/>
  <Music.PitchName pitch="38" name="Snare"/>
  <Music.PitchName pitch="42" name="Closed Hi-Hat"/>
  <Music.PitchName pitch="46" name="Open Hi-Hat"/>
  <Music.PitchName pitch="49" name="Crash Cymbal 1"/>
  <Music.PitchName pitch="51" name="Ride Cymbal 1"/>
  <Music.PitchName pitch="48" name="Hi-Mid Tom"/>
</Music.PitchNameList>)";
    auto m = drumMapFromNames(parseNoteNames(pitchlist, "x.pitchlist"), "MODO");
    CHECK_EQ(noteOf(m, Articulation::Kick), 36);
    CHECK_EQ(noteOf(m, Articulation::HiHatOpen), 46);
    CHECK_EQ(noteOf(m, Articulation::Crash1), 49);
    CHECK_EQ(noteOf(m, Articulation::RideBow), 51);
    const std::string reaper = "# MIDI note names\n36 Kick\n38 Snare\n40 Snare Rim\n42 HH Closed\n46 HH Open\n49 Crash L\n57 Crash R\n51 Ride\n48 Tom 1\n45 Tom 2\n41 Floor Tom\n";
    auto r = drumMapFromNames(parseNoteNames(reaper, "names.txt"), "Reaper");
    CHECK_EQ(noteOf(r, Articulation::SnareRimshot), 40);
    CHECK_EQ(noteOf(r, Articulation::Crash2), 57);
    CHECK_EQ(noteOf(r, Articulation::FloorTom1), 41);
    auto c = drumMapFromNames(parseNoteNames("Kick,36\nSnare,38\nRide Bell;53\n", "map.csv"), "CSV");
    CHECK_EQ(noteOf(c, Articulation::RideBell), 53);
    CHECK_THROWS(parseNoteNames("hello world", "nothing.txt"));
    CHECK_THROWS(drumMapFromNames({{60, "Cowbell"}}, "no kit"));
}
