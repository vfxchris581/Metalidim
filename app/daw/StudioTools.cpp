#include "StudioTools.h"

#include "../src/Theme.h"

namespace daw {

double detectPitch(const float* x, int num, double sr, double minHz, double maxHz) {
    const int tauMax = std::min(num / 2, static_cast<int>(sr / minHz));
    const int tauMin = std::max(2, static_cast<int>(sr / maxHz));
    const int w = num - tauMax;
    if (tauMax <= tauMin + 2 || w < 64) return 0;
    std::vector<double> d(static_cast<size_t>(tauMax + 1), 0.0);
    for (int tau = 1; tau <= tauMax; ++tau) {
        double sum = 0;
        for (int j = 0; j < w; ++j) {
            const double diff = static_cast<double>(x[j]) - x[j + tau];
            sum += diff * diff;
        }
        d[static_cast<size_t>(tau)] = sum;
    }
    // Cumulative mean normalised difference.
    double running = 0;
    d[0] = 1;
    for (int tau = 1; tau <= tauMax; ++tau) {
        running += d[static_cast<size_t>(tau)];
        d[static_cast<size_t>(tau)] = running > 0 ? d[static_cast<size_t>(tau)] * tau / running : 1;
    }
    int best = -1;
    for (int tau = tauMin; tau < tauMax; ++tau) {
        if (d[static_cast<size_t>(tau)] < 0.15) {
            while (tau + 1 < tauMax && d[static_cast<size_t>(tau + 1)] < d[static_cast<size_t>(tau)]) ++tau;
            best = tau;
            break;
        }
    }
    if (best < 0) return 0;
    // Parabolic interpolation around the minimum.
    const double a = d[static_cast<size_t>(best - 1)], b = d[static_cast<size_t>(best)], c = d[static_cast<size_t>(best + 1)];
    const double denom = a - 2 * b + c;
    const double shift = std::abs(denom) > 1e-12 ? 0.5 * (a - c) / denom : 0;
    return sr / (best + shift);
}

const std::vector<TunerInstrument>& tunerInstruments() {
    // Standard tunings as MIDI notes (E2 = 40, A1 = 33, B0 = 23).
    static const std::vector<TunerInstrument> list = {
        {"Guitar (6 strings)",
         {{"E standard", {40, 45, 50, 55, 59, 64}},
          {"Drop D", {38, 45, 50, 55, 59, 64}},
          {"Eb standard", {39, 44, 49, 54, 58, 63}},
          {"D standard", {38, 43, 48, 53, 57, 62}},
          {"Drop C#", {37, 44, 49, 54, 58, 63}},
          {"Drop C", {36, 43, 48, 53, 57, 62}},
          {"C standard", {36, 41, 46, 51, 55, 60}},
          {"Drop B", {35, 42, 47, 52, 56, 61}},
          {"B standard", {35, 40, 45, 50, 54, 59}},
          {"Drop A", {33, 40, 45, 50, 54, 59}}}},
        {"Guitar (7 strings)",
         {{"B standard", {35, 40, 45, 50, 55, 59, 64}},
          {"Drop A", {33, 40, 45, 50, 55, 59, 64}},
          {"A standard", {33, 38, 43, 48, 53, 57, 62}},
          {"Drop G", {31, 38, 43, 48, 53, 57, 62}}}},
        {"Guitar (8 strings)",
         {{"F# standard", {30, 35, 40, 45, 50, 55, 59, 64}},
          {"Drop E", {28, 35, 40, 45, 50, 55, 59, 64}}}},
        {"Bass (4 strings)",
         {{"E standard", {28, 33, 38, 43}},
          {"Drop D", {26, 33, 38, 43}},
          {"D standard", {26, 31, 36, 41}},
          {"Drop C", {24, 31, 36, 41}},
          {"C standard", {24, 29, 34, 39}},
          {"B standard", {23, 28, 33, 38}}}},
        {"Bass (5 strings)",
         {{"B standard", {23, 28, 33, 38, 43}},
          {"Drop A", {21, 28, 33, 38, 43}}}},
        {"Chromatic", {{"Any note", {}}}},
    };
    return list;
}

// ---------------------------------------------------------------------------------- tuner

TunerComponent::TunerComponent(Session& s, juce::AudioDeviceManager* dm) : session(s), devices(dm) {
    for (auto* l : {&inputLabel, &refLabel}) {
        l->setColour(juce::Label::textColourId, theme::textDim);
        addAndMakeVisible(*l);
    }
    fillInputs();
    input.onChange = [this] { session.engine.tunerInput = input.getSelectedId() - 1; };
    addAndMakeVisible(input);
    const auto& inst = tunerInstruments();
    for (int i = 0; i < static_cast<int>(inst.size()); ++i) instrument.addItem(inst[static_cast<size_t>(i)].name, i + 1);
    instrument.onChange = [this] {
        tuning.clear(juce::dontSendNotification);
        const auto& t = tunerInstruments()[static_cast<size_t>(std::max(0, instrument.getSelectedItemIndex()))].tunings;
        for (int i = 0; i < static_cast<int>(t.size()); ++i) tuning.addItem(t[static_cast<size_t>(i)].name, i + 1);
        tuning.setSelectedItemIndex(0, juce::dontSendNotification);
        repaint();
    };
    instrument.setSelectedItemIndex(0);
    tuning.onChange = [this] { repaint(); };
    addAndMakeVisible(instrument);
    addAndMakeVisible(tuning);
    reference.setSliderStyle(juce::Slider::IncDecButtons);
    reference.setTextBoxStyle(juce::Slider::TextBoxLeft, false, 52, 24);
    reference.setRange(430, 450, 1);
    reference.setValue(440);
    reference.setTextValueSuffix(" Hz");
    addAndMakeVisible(reference);
    startTimerHz(20);
}

TunerComponent::~TunerComponent() { session.engine.tunerInput = -1; }

void TunerComponent::fillInputs() {
    input.clear(juce::dontSendNotification);
    int n = 2;
    if (devices)
        if (auto* d = devices->getCurrentAudioDevice()) n = std::max(1, d->getActiveInputChannels().countNumberOfSetBits());
    for (int c = 0; c < n; ++c) input.addItem("Input " + juce::String(c + 1), c + 1);
    const int sel = session.selectedTrack >= 0 && session.track(session.selectedTrack) && session.track(session.selectedTrack)->type == TrackType::Audio
                        ? session.track(session.selectedTrack)->input : 0;
    input.setSelectedId(std::min(n, sel + 1), juce::dontSendNotification);
    session.engine.tunerInput = input.getSelectedId() - 1;
}

void TunerComponent::timerCallback() {
    const double sr = session.engine.sampleRate();
    session.engine.readTuner(buffer.data(), static_cast<int>(buffer.size()));
    float rms = 0;
    for (float v : buffer) rms += v * v;
    rms = std::sqrt(rms / static_cast<float>(buffer.size()));
    level = rms;
    double f = 0;
    if (rms > 0.003f) {
        // Analyse the newest 6144 samples, decimated by 2 for low notes (faster, still precise).
        const int n = 6144;
        const float* src = buffer.data() + buffer.size() - n;
        std::vector<float> dec(static_cast<size_t>(n / 2));
        for (int i = 0; i < n / 2; ++i) dec[static_cast<size_t>(i)] = 0.5f * (src[2 * i] + src[2 * i + 1]);
        f = detectPitch(dec.data(), n / 2, sr / 2, 25.0, 1200.0);
    }
    if (f > 0) {
        history.push_back(f);
        if (history.size() > 5) history.erase(history.begin());
        auto sorted = history;
        std::sort(sorted.begin(), sorted.end());
        freq = sorted[sorted.size() / 2];
        const double a4 = reference.getValue();
        const double midi = 69 + 12 * std::log2(freq / a4);
        note = static_cast<int>(std::lround(midi));
        cents = (midi - note) * 100;
        shown = freq;
    } else if (rms < 0.002f) {
        history.clear();
        note = -1;
    }
    repaint();
}

void TunerComponent::resized() {
    auto r = getLocalBounds().reduced(14);
    auto row = r.removeFromTop(28);
    instrument.setBounds(row.removeFromLeft(170));
    row.removeFromLeft(8);
    tuning.setBounds(row.removeFromLeft(130));
    row.removeFromLeft(16);
    inputLabel.setBounds(row.removeFromLeft(44));
    input.setBounds(row.removeFromLeft(100));
    row.removeFromLeft(16);
    refLabel.setBounds(row.removeFromLeft(44));
    reference.setBounds(row.removeFromLeft(120));
}

void TunerComponent::paint(juce::Graphics& g) {
    g.fillAll(theme::bg);
    auto r = getLocalBounds().reduced(14);
    r.removeFromTop(40);
    const bool active = note >= 0;
    const bool inTune = active && std::abs(cents) < 3;
    // Note name.
    auto top = r.removeFromTop(110);
    g.setColour(active ? (inTune ? juce::Colours::white : theme::accent) : theme::textDim);
    g.setFont(juce::FontOptions(84.0f, juce::Font::bold));
    g.drawText(active ? juce::MidiMessage::getMidiNoteName(note, true, false, 4) : juce::String("-"), top.removeFromLeft(top.getWidth() / 2), juce::Justification::centred);
    g.setFont(juce::FontOptions(18.0f));
    g.setColour(theme::text);
    g.drawText(active ? juce::String(shown, 2) + " Hz   " + (cents >= 0 ? "+" : "") + juce::String(cents, 1) + " cents" : juce::String("Play a string"),
               top, juce::Justification::centredLeft);
    // Cents meter.
    auto meter = r.removeFromTop(70).reduced(20, 10);
    g.setColour(theme::panel);
    g.fillRoundedRectangle(meter.toFloat(), 6);
    for (int c = -50; c <= 50; c += 10) {
        const float x = meter.getX() + meter.getWidth() * (c + 50) / 100.0f;
        g.setColour(c == 0 ? juce::Colours::white : theme::textDim);
        g.fillRect(x - 0.5f, static_cast<float>(meter.getY()) + (c == 0 ? 4.0f : 14.0f), c == 0 ? 2.0f : 1.0f, static_cast<float>(meter.getHeight()) - (c == 0 ? 8.0f : 28.0f));
    }
    if (active) {
        const float x = meter.getX() + meter.getWidth() * static_cast<float>(juce::jlimit(-50.0, 50.0, cents) + 50) / 100.0f;
        g.setColour(inTune ? juce::Colours::white : (std::abs(cents) < 10 ? theme::evil : theme::accent));
        g.fillRoundedRectangle(x - 4, static_cast<float>(meter.getY()) + 2, 8, static_cast<float>(meter.getHeight()) - 4, 3);
    }
    g.setColour(theme::textDim);
    g.setFont(juce::FontOptions(11.0f));
    g.drawText("flat", meter.withTrimmedLeft(8), juce::Justification::centredLeft);
    g.drawText("sharp", meter.withTrimmedRight(8), juce::Justification::centredRight);
    // Strings of the chosen tuning, the nearest one highlighted.
    r.removeFromTop(10);
    const auto& inst = tunerInstruments()[static_cast<size_t>(std::max(0, instrument.getSelectedItemIndex()))];
    const auto& tun = inst.tunings[static_cast<size_t>(std::max(0, std::min(static_cast<int>(inst.tunings.size()) - 1, tuning.getSelectedItemIndex())))];
    if (!tun.notes.empty()) {
        int nearest = -1;
        double bestDist = 1e9;
        if (active)
            for (int i = 0; i < static_cast<int>(tun.notes.size()); ++i) {
                const double dist = std::abs((note + cents / 100.0) - tun.notes[static_cast<size_t>(i)]);
                if (dist < bestDist) { bestDist = dist; nearest = i; }
            }
        auto strings = r.removeFromTop(64);
        const int w = std::min(90, strings.getWidth() / static_cast<int>(tun.notes.size()));
        strings = strings.withSizeKeepingCentre(w * static_cast<int>(tun.notes.size()), 64);
        for (int i = 0; i < static_cast<int>(tun.notes.size()); ++i) {
            auto cell = strings.removeFromLeft(w).reduced(4);
            const bool hit = i == nearest && bestDist < 1.0;
            const bool ok = hit && note == tun.notes[static_cast<size_t>(i)] && std::abs(cents) < 3;
            g.setColour(hit ? (ok ? juce::Colours::white : theme::accentDark) : theme::panelLight);
            g.fillRoundedRectangle(cell.toFloat(), 5);
            g.setColour(hit && ok ? juce::Colours::black : theme::text);
            g.setFont(juce::FontOptions(18.0f, juce::Font::bold));
            g.drawText(juce::MidiMessage::getMidiNoteName(tun.notes[static_cast<size_t>(i)], true, true, 4), cell, juce::Justification::centred);
        }
        g.setColour(theme::textDim);
        g.setFont(juce::FontOptions(11.0f));
        g.drawText("Strings, low to high", r.removeFromTop(18), juce::Justification::centred);
    }
    // Input level.
    auto lv = getLocalBounds().reduced(14).removeFromBottom(8);
    g.setColour(theme::panel);
    g.fillRect(lv);
    g.setColour(theme::textDim);
    g.fillRect(lv.withWidth(static_cast<int>(lv.getWidth() * juce::jlimit(0.0f, 1.0f, (20 * std::log10(std::max(level, 1e-5f)) + 60) / 60))));
}

// ------------------------------------------------------------------------------- metronome

MetronomeComponent::MetronomeComponent(Session& s) : session(s) {
    const char* names[] = {"Sound", "Volume", "Subdivision", "Count-in", "Samples"};
    for (int i = 0; i < 5; ++i) {
        labels[i].setText(names[i], juce::dontSendNotification);
        labels[i].setColour(juce::Label::textColourId, theme::textDim);
        addAndMakeVisible(labels[i]);
    }
    for (int i = 0; i < MetronomeSettings::kNumSounds; ++i) sound.addItem(metronomeSoundName(i), i + 1);
    subdivision.addItemList({"Beats", "8th notes", "Triplets", "16th notes"}, 1);
    countIn.addItemList({"Off", "1 bar", "2 bars", "4 bars"}, 1);
    volume.setSliderStyle(juce::Slider::LinearHorizontal);
    volume.setTextBoxStyle(juce::Slider::TextBoxRight, false, 64, 22);
    volume.setRange(-40, 6, 0.5);
    volume.setTextValueSuffix(" dB");
    for (auto* c : std::initializer_list<juce::Component*>{&sound, &subdivision, &countIn, &volume, &enabled, &accent, &onPlay, &onRecord, &countInPlay, &accentBtn, &beatBtn, &clearBtn})
        addAndMakeVisible(c);
    auto changed = [this] { store(); };
    sound.onChange = changed;
    subdivision.onChange = changed;
    countIn.onChange = changed;
    volume.onValueChange = changed;
    for (auto* b : {&enabled, &accent, &onPlay, &onRecord, &countInPlay}) b->onClick = changed;
    accentBtn.onClick = [this] { chooseSample(true); };
    beatBtn.onClick = [this] { chooseSample(false); };
    clearBtn.onClick = [this] {
        juce::String e;
        session.setClickSample(true, {}, e);
        session.setClickSample(false, {}, e);
        load();
    };
    load();
}

void MetronomeComponent::load() {
    const auto& m = session.project.click;
    enabled.setToggleState(session.project.metronome, juce::dontSendNotification);
    sound.setSelectedId(m.sound + 1, juce::dontSendNotification);
    volume.setValue(m.gainDb, juce::dontSendNotification);
    accent.setToggleState(m.accent, juce::dontSendNotification);
    subdivision.setSelectedItemIndex(juce::jlimit(0, 3, m.subdivision - 1), juce::dontSendNotification);
    onPlay.setToggleState(m.onPlay, juce::dontSendNotification);
    onRecord.setToggleState(m.onRecord, juce::dontSendNotification);
    countIn.setSelectedItemIndex(m.countInBars >= 4 ? 3 : m.countInBars, juce::dontSendNotification);
    countInPlay.setToggleState(m.countInOnPlay, juce::dontSendNotification);
    accentBtn.setButtonText("Accent: " + (m.accentFile == juce::File() ? juce::String("load...") : m.accentFile.getFileName()));
    beatBtn.setButtonText("Beat: " + (m.beatFile == juce::File() ? juce::String("load...") : m.beatFile.getFileName()));
}

void MetronomeComponent::store() {
    auto& m = session.project.click;
    session.project.metronome = enabled.getToggleState();
    m.sound = sound.getSelectedId() - 1;
    m.gainDb = static_cast<float>(volume.getValue());
    m.accent = accent.getToggleState();
    m.subdivision = subdivision.getSelectedItemIndex() + 1;
    m.onPlay = onPlay.getToggleState();
    m.onRecord = onRecord.getToggleState();
    const int ci = countIn.getSelectedItemIndex();
    m.countInBars = ci == 3 ? 4 : ci;
    m.countInOnPlay = countInPlay.getToggleState();
    session.changed();
}

void MetronomeComponent::chooseSample(bool isAccent) {
    chooser = std::make_unique<juce::FileChooser>(isAccent ? "Accent click sample" : "Beat click sample", juce::File::getSpecialLocation(juce::File::userMusicDirectory),
                                                  "*.wav;*.aif;*.aiff;*.flac");
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this, isAccent](const juce::FileChooser& fc) {
        if (fc.getResult() == juce::File()) return;
        juce::String err;
        if (!session.setClickSample(isAccent, fc.getResult(), err)) juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Click sample", err);
        else { session.project.click.sound = MetronomeSettings::Samples; session.changed(); }
        load();
    });
}

void MetronomeComponent::paint(juce::Graphics& g) {
    g.fillAll(theme::bg);
    g.setColour(theme::textDim);
    g.setFont(juce::FontOptions(11.0f));
    g.drawText("Custom samples play when Sound is \"Custom samples\". Short WAV/AIFF/FLAC files (under 2 s).", getLocalBounds().reduced(14).removeFromBottom(18),
               juce::Justification::centredLeft);
}

void MetronomeComponent::resized() {
    auto r = getLocalBounds().reduced(14);
    auto line = [&](int h) { auto l = r.removeFromTop(h); r.removeFromTop(6); return l; };
    enabled.setBounds(line(24));
    auto row = [&](int li, juce::Component& c) { auto l = line(26); labels[li].setBounds(l.removeFromLeft(90)); c.setBounds(l.removeFromLeft(260)); };
    row(0, sound);
    row(1, volume);
    row(2, subdivision);
    accent.setBounds(line(24));
    onPlay.setBounds(line(24));
    onRecord.setBounds(line(24));
    row(3, countIn);
    countInPlay.setBounds(line(24));
    auto s = line(26);
    labels[4].setBounds(s.removeFromLeft(90));
    accentBtn.setBounds(s.removeFromLeft(200));
    s.removeFromLeft(6);
    beatBtn.setBounds(s.removeFromLeft(200));
    s.removeFromLeft(6);
    clearBtn.setBounds(s.removeFromLeft(110));
}

}  // namespace daw
