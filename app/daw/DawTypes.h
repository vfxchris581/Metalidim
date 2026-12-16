#pragma once
// Metalidim Studio project model: tracks, clips and plugin slots. Owned and edited on the message
// thread; the audio engine works from immutable snapshots built from it (see DawEngine).
#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>
#include <memory>
#include <vector>

class MetalidimProcessor;

namespace daw {

constexpr int kMaxInserts = 8;
constexpr int kMaxChannels = 16;  // scratch channels per hosted processor

enum class TrackType { Audio, Midi, Drums };
const char* trackTypeName(TrackType t);

struct MidiNote {
    double start = 0;   // beats, relative to the clip start
    double length = 1;  // beats
    int note = 60;
    int velocity = 100;
    int channel = 1;
};

// Decoded audio at the engine sample rate (shared, immutable once built).
struct AudioData {
    juce::AudioBuffer<float> audio;
    double sampleRate = 44100;  // rate the buffer is stored at (= engine rate when loaded)
    double fileSampleRate = 44100;
};

struct Clip {
    enum class Kind { Audio, Midi } kind = Kind::Midi;
    juce::String name;
    double start = 0;    // beats
    double length = 4;   // beats (audio clips: derived from seconds and the tempo)
    juce::Colour colour;
    // Audio clips.
    juce::File file;
    double offsetSec = 0;   // start offset inside the file
    double lengthSec = 0;   // played length
    float gainDb = 0;
    std::shared_ptr<const AudioData> audio;
    double fadeInSec = 0, fadeOutSec = 0;  // linear fades inside the clip
    bool muted = false;                    // muted clips stay in place but are silent
    // MIDI clips.
    std::vector<MidiNote> notes;
    double end() const { return start + length; }
};

// One hosted processor (VST3 plugin or a built-in device) with its saved identity.
struct Device {
    juce::String name;
    juce::String builtinId;           // non-empty for built-in devices
    juce::PluginDescription desc;     // for VST3 plugins
    std::shared_ptr<juce::AudioProcessor> processor;
    bool bypass = false;
    juce::String missing;             // set when the plugin could not be loaded on project open
    juce::MemoryBlock savedState;     // state kept for a missing plugin, written back on save
    bool isPlugin() const { return builtinId.isEmpty(); }
};

// Audio-thread state that must survive snapshot rebuilds (meters, smoothing, held notes).
struct TrackRuntime {
    std::atomic<float> peakL{0}, peakR{0};
    float gainL = 0, gainR = 0;   // smoothed
    std::array<bool, 128> held{}; // notes started by clips
    bool needAllOff = false;
};

struct Track {
    juce::String id;
    juce::String name;
    TrackType type = TrackType::Audio;
    juce::Colour colour;
    float volumeDb = 0;
    float pan = 0;
    bool mute = false, solo = false, arm = false, monitor = false;
    int input = 0;            // audio: first input channel (stereo pair if inputStereo)
    bool inputStereo = false;
    std::vector<std::shared_ptr<const Clip>> clips;
    std::shared_ptr<Device> instrument;            // MIDI and drum tracks
    std::vector<std::shared_ptr<Device>> inserts;  // effects, in order
    std::shared_ptr<MetalidimProcessor> generator; // drum tracks
    bool generatorOn = true;
    bool sendMidiOut = false;  // MIDI/drum tracks: also send the track's MIDI to the hardware MIDI output
    std::shared_ptr<TrackRuntime> runtime = std::make_shared<TrackRuntime>();
};

// Metronome: sound, level, accents, subdivision, when it plays, count-in and custom samples.
struct MetronomeSettings {
    enum Sound { Classic, Woodblock, HiHat, Cowbell, Rimshot, Samples, kNumSounds };
    float gainDb = -6;
    int sound = Classic;
    bool accent = true;        // louder, higher first beat of the bar
    int subdivision = 1;       // clicks per beat (1, 2, 3 or 4)
    bool onPlay = true;        // click while playing
    bool onRecord = true;      // click while recording
    int countInBars = 0;       // bars of count-in before recording (0 = off)
    bool countInOnPlay = false;// also count in when pressing Play
    juce::File accentFile, beatFile;  // Samples sound
    std::shared_ptr<const AudioData> accentSample, beatSample;
};
const char* metronomeSoundName(int sound);

struct Project {
    juce::String name = "Untitled";
    juce::File folder;        // project folder (project.mdaw + Audio/)
    double bpm = 120;
    int num = 4, den = 4;
    bool loop = false;
    double loopStart = 0, loopEnd = 16;  // beats
    bool metronome = false;
    MetronomeSettings click;
    float masterDb = 0;
    std::vector<Track> tracks;
    std::vector<std::shared_ptr<Device>> masterInserts;
    std::shared_ptr<TrackRuntime> masterRuntime = std::make_shared<TrackRuntime>();
    double beatsPerBar() const { return num * 4.0 / den; }
};

inline float dbToGain(float db) { return db <= -59.9f ? 0.0f : std::pow(10.0f, db / 20.0f); }

}  // namespace daw
