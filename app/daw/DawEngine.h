#pragma once
// Real-time engine of Metalidim Studio. It is the audio device callback and the play head seen
// by every hosted plugin. The message thread publishes immutable snapshots of the project;
// the audio thread renders tracks (clips, live input, generator, instrument, inserts, fader)
// into the master bus, records armed tracks and plays the metronome.
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_formats/juce_audio_formats.h>

#include "DawTypes.h"

namespace daw {

struct Snapshot {
    struct Slot { std::shared_ptr<juce::AudioProcessor> proc; bool bypass = false; };
    struct T {
        juce::String id;
        TrackType type = TrackType::Audio;
        float gain = 1, pan = 0;
        bool mute = false, solo = false, arm = false, monitor = false, generatorOn = true, sendMidiOut = false;
        int input = 0;
        bool stereo = false;
        std::vector<std::shared_ptr<const Clip>> clips;
        Slot instrument;
        std::vector<Slot> inserts;
        std::shared_ptr<MetalidimProcessor> generator;
        std::shared_ptr<TrackRuntime> rt;
    };
    double bpm = 120;
    int num = 4, den = 4;
    bool loop = false;
    double loopStart = 0, loopEnd = 16;
    bool metronome = false;
    MetronomeSettings click;
    float masterGain = 1;
    bool anySolo = false;
    std::vector<T> tracks;
    std::vector<Slot> master;
    std::shared_ptr<TrackRuntime> masterRt;
};

class DawEngine : public juce::AudioIODeviceCallback, public juce::AudioPlayHead {
public:
    DawEngine();
    ~DawEngine() override;

    // ---- message thread ----
    void publish(std::shared_ptr<const Snapshot> s);      // swaps in a new snapshot
    void collectGarbage();                                // frees snapshots the audio thread no longer uses
    void play();
    void stop();
    void locate(double beat);
    bool isPlaying() const { return playing.load(); }
    double positionBeats() const;
    double sampleRate() const { return sr.load(); }
    int blockSize() const { return block.load(); }
    // Prepares a processor for the current device settings (call before publishing it).
    void prepareProcessor(juce::AudioProcessor& p) const;

    // Recording: audio files are written by a background thread.
    struct AudioTake {
        juce::String trackId;
        juce::File file;
        std::unique_ptr<juce::AudioFormatWriter::ThreadedWriter> writer;
        int input = 0;
        int channels = 1;
        // Live waveform: one peak per kPeakBlock samples, written by the audio thread.
        static constexpr int kPeakBlock = 256;
        std::vector<float> peaks;          // sized before recording starts
        std::atomic<int> numPeaks{0};
        float accum = 0;
        int accumCount = 0;
    };
    bool startRecording(std::vector<std::unique_ptr<AudioTake>> takes, bool recordMidi);
    struct RecordedMidi { double beat; juce::MidiMessage msg; };
    struct RecordResult {
        std::vector<std::unique_ptr<AudioTake>> takes;
        double startBeat = 0;     // where the takes begin on the timeline (latency compensated)
        std::vector<RecordedMidi> midi;
        bool recordedMidi = false;
    };
    RecordResult stopRecording();
    bool isRecording() const { return recording.load(); }
    // Takes being recorded (for live waveforms) and where they start; -1 before the first sample.
    std::shared_ptr<std::vector<std::unique_ptr<AudioTake>>> liveTakes() const { return std::atomic_load(&takes); }
    int64_t recordStartSample() const { return recStart.load(); }
    // Count-in: the metronome counts `samples` before the transport starts rolling.
    void startCountIn(int64_t samples) { countInTotal = samples; countInLeft = samples; }
    bool isCountingIn() const { return countInLeft.load() > 0 && playing.load(); }
    double countInProgress() const { return countInTotal.load() > 0 ? 1.0 - static_cast<double>(countInLeft.load()) / static_cast<double>(countInTotal.load()) : 0.0; }

    // Tuner: the audio thread copies input channel `tunerInput` (-1 = off) into a ring buffer.
    std::atomic<int> tunerInput{-1};
    static constexpr int kTunerSize = 16384;
    void readTuner(float* dest, int num) const;  // most recent `num` samples (num <= kTunerSize)

    juce::MidiMessageCollector& midiInput() { return midiCollector; }
    // Hardware MIDI output for tracks with "MIDI out" enabled (set on the message thread; the
    // output must have its background thread started).
    std::atomic<juce::MidiOutput*> midiOut{nullptr};

    // Offline rendering (device callback must be detached).
    void prepareOffline(double sampleRate, int blockSize);
    void renderOffline(juce::AudioBuffer<float>& out, int numSamples);
    void setNonRealtime(bool offline);

    std::function<void()> onSampleRateChanged;  // called on the message thread
    std::atomic<float> cpu{0};

    // ---- AudioIODeviceCallback ----
    void audioDeviceIOCallbackWithContext(const float* const* in, int numIn, float* const* out, int numOut, int numSamples,
                                          const juce::AudioIODeviceCallbackContext&) override;
    void audioDeviceAboutToStart(juce::AudioIODevice* device) override;
    void audioDeviceStopped() override;

    // ---- AudioPlayHead ----
    juce::Optional<PositionInfo> getPosition() const override;

private:
    void prepareAll(const Snapshot& s);
    void process(const Snapshot& s, const float* const* in, int numIn, float* const* out, int numOut, int n);
    void renderSegment(const Snapshot& s, int64_t timeline, int len, bool rolling, const float* const* in, int numIn, int inOffset,
                       const juce::MidiBuffer& live, juce::AudioBuffer<float>& dest, int destOffset);
    void runProcessor(juce::AudioProcessor& p, juce::AudioBuffer<float>& audio, int len, juce::MidiBuffer& midi, bool clearInput);
    void clipMidi(const Snapshot::T& t, double b0, double b1, double spb, juce::MidiBuffer& midi);
    void clipAudio(const Snapshot::T& t, int64_t timeline, int len, double spb, juce::AudioBuffer<float>& buf);
    void metronome(const Snapshot& s, int64_t timeline, int len, double spb, juce::AudioBuffer<float>& buf, float level);
    void triggerClick(const MetronomeSettings& m, bool accent, bool sub);
    void renderClick(const Snapshot& s, juce::AudioBuffer<float>& buf, int from, int to, float level);
    void processRange(const Snapshot& s, const float* const* in, int numIn, int start, int len);
    void setHeadPosition(const Snapshot& s, int64_t timeline, bool rolling);
    std::vector<std::shared_ptr<juce::AudioProcessor>> allProcessors(const Snapshot& s) const;

    std::shared_ptr<const Snapshot> current;            // atomic access
    std::vector<std::shared_ptr<const Snapshot>> retired;
    std::atomic<double> sr{44100};
    std::atomic<int> block{512};
    std::atomic<bool> playing{false}, recording{false}, offlineMode{false};
    std::atomic<int64_t> pos{0}, locateTo{-1};
    std::atomic<bool> stopRequested{false}, wasRolling{false};
    int latency = 0, outLatency = 0;
    std::atomic<bool> deviceRunning{false};

    // Play head (written by the audio thread, read by plugins on any thread).
    std::atomic<int64_t> headTime{0};
    std::atomic<double> headPpq{0}, headBpm{120}, headBarStart{0}, headLoopStart{0}, headLoopEnd{0};
    std::atomic<int> headNum{4}, headDen{4};
    std::atomic<bool> headPlaying{false}, headRecording{false}, headLooping{false};

    // Scratch (allocated in prepare).
    juce::AudioBuffer<float> trackBuf, genBuf, masterBuf, mixBuf, zeros;
    juce::MidiBuffer trackMidi, genMidi, liveMidi;
    juce::MidiMessageCollector midiCollector;

    // Recording.
    std::shared_ptr<std::vector<std::unique_ptr<AudioTake>>> takes;  // atomic access
    std::atomic<int64_t> recStart{-1};
    std::atomic<bool> recMidi{false};
    juce::AbstractFifo midiFifo{8192};
    std::vector<RecordedMidi> midiRing = std::vector<RecordedMidi>(8192, RecordedMidi{0, juce::MidiMessage()});
    std::atomic<int> blocksDone{0};

    // Metronome.
    struct Click {
        int sound = 0;
        float phase1 = 0, phase2 = 0, inc1 = 0, inc2 = 0, amp = 0, decay = 0, noise = 0, hp = 0;
        const AudioData* sample = nullptr;
        int samplePos = 0;
        float sampleGain = 0;
    } click;
    juce::Random clickRandom;
    std::atomic<int64_t> countInLeft{0}, countInTotal{0};
    std::vector<float> tunerRing = std::vector<float>(kTunerSize, 0.0f);
    std::atomic<int> tunerWrite{0};
    struct RateNotifier;
    std::unique_ptr<RateNotifier> notifier;
};

}  // namespace daw
