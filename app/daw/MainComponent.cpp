#include "MainComponent.h"

#include "../src/PluginProcessor.h"
#include "../src/Theme.h"
#include "BinaryData.h"

namespace daw {

namespace {
enum MenuIds {
    kNew = 1, kOpen, kSave, kSaveAs, kImportAudio, kImportMidi, kExport, kQuit,
    kUndo = 20, kRedo, kDeleteClip, kDuplicateClip,
    kAddAudio = 30, kAddMidi, kAddDrums, kDeleteTrack, kConvert, kEditGenerator,
    kAudioSettings = 40, kPluginManager, kMetronome, kLoop,
    kAbout = 50, kDocs,
    kCut = 60, kCopy, kPaste, kSelectAll, kSplit, kSplitAll, kGlue, kMuteClips, kNudgeLeft, kNudgeRight,
    kToolBase = 70,
    kWinMixer = 80, kWinNotes, kWinGenerator, kWinTuner, kWinMetronome, kInspector,
    kRecentBase = 100, kMidiOutBase = 200
};

juce::String formatPosition(double beats, const Project& p) {
    const double bar = p.beatsPerBar();
    const double unit = 4.0 / p.den;
    const int b = static_cast<int>(std::floor(beats / bar));
    const double inBar = beats - b * bar;
    const int beat = static_cast<int>(std::floor(inBar / unit));
    const int ticks = static_cast<int>((inBar - beat * unit) / unit * 960);
    const double sec = beats * 60.0 / p.bpm;
    return juce::String(b + 1) + "." + juce::String(beat + 1) + "." + juce::String(ticks).paddedLeft('0', 3) + "   " +
           juce::String(static_cast<int>(sec) / 60) + ":" + juce::String(std::fmod(sec, 60.0), 2).paddedLeft('0', 5);
}
}  // namespace

// A floating window showing a plugin's editor.
struct MainComponent::PluginWindow : juce::DocumentWindow {
    PluginWindow(std::shared_ptr<Device> d, std::function<void(PluginWindow*)> onClose)
        : DocumentWindow(d->name, theme::panel, DocumentWindow::closeButton), device(std::move(d)), closed(std::move(onClose)) {
        setUsingNativeTitleBar(true);
        juce::AudioProcessorEditor* ed = device->processor->createEditorIfNeeded();
        if (ed == nullptr) ed = new juce::GenericAudioProcessorEditor(*device->processor);
        setContentOwned(ed, true);
        setResizable(ed->isResizable(), false);
        centreWithSize(getWidth(), getHeight());
        setVisible(true);
    }
    ~PluginWindow() override { clearContentComponent(); }
    void closeButtonPressed() override { closed(this); }
    std::shared_ptr<Device> device;
    std::function<void(PluginWindow*)> closed;
};

// A floating window for the mixer, note editor, drum generator, tuner or metronome settings.
struct MainComponent::ToolWindow : juce::DocumentWindow {
    ToolWindow(const juce::String& name, juce::Component* content, std::function<void()> onClose, int w, int h)
        : DocumentWindow(name, theme::bg, DocumentWindow::allButtons), closed(std::move(onClose)) {
        setUsingNativeTitleBar(true);
        setContentOwned(content, false);
        setResizable(true, false);
        setResizeLimits(300, 200, 10000, 10000);
        if (juce::Desktop::getInstance().getDisplays().getPrimaryDisplay() != nullptr) centreWithSize(w, h);
        else setBounds(60, 60, w, h);
        setVisible(true);
    }
    void closeButtonPressed() override { juce::MessageManager::callAsync([fn = closed] { fn(); }); }
    std::function<void()> closed;
};

namespace {
// Editor + channel strip side by side (note editor and drum generator windows).
struct EditorWithStrip : juce::Component, juce::Timer {
    EditorWithStrip(std::unique_ptr<juce::Component> e, std::unique_ptr<ChannelStrip> s, bool scroll)
        : editor(std::move(e)), strip(std::move(s)) {
        if (scroll) { viewport.setViewedComponent(editor.get(), false); addAndMakeVisible(viewport); }
        else addAndMakeVisible(*editor);
        if (strip) addAndMakeVisible(*strip);
        scrolling = scroll;
        startTimerHz(20);
    }
    ~EditorWithStrip() override { viewport.setViewedComponent(nullptr, false); }
    void timerCallback() override { if (strip) strip->updateMeter(); }
    void resized() override {
        auto r = getLocalBounds();
        if (strip) strip->setBounds(r.removeFromRight(124).reduced(2, 4));
        if (scrolling) {
            viewport.setBounds(r);
            editor->setSize(std::max(1200, r.getWidth()), std::max(700, r.getHeight()));
        } else {
            editor->setBounds(r);
        }
    }
    void paint(juce::Graphics& g) override { g.fillAll(theme::bg); }
    std::unique_ptr<juce::Component> editor;
    std::unique_ptr<ChannelStrip> strip;
    juce::Viewport viewport;
    bool scrolling = false;
};
}  // namespace

MainComponent::MainComponent(juce::AudioDeviceManager& dm, PluginHost& h)
    : devices(dm), host(h), session(h, &dm), arrange(session, arrangeState), mixer(session), pianoRoll(session) {
    background = juce::ImageCache::getFromMemory(MetalidimArt::background_jpg, MetalidimArt::background_jpgSize);
    devices.addAudioCallback(&session.engine);
    devices.addMidiInputDeviceCallback({}, &session.engine.midiInput());
    session.onMessage = [this](const juce::String& m) { message(m); };
    session.addChangeListener(this);

    menuBar.setModel(this);
#if JUCE_MAC
    juce::MenuBarModel::setMacMainMenu(this);
#else
    addAndMakeVisible(menuBar);
#endif
    title.setFont(juce::FontOptions(20.0f, juce::Font::bold));
    title.setColour(juce::Label::textColourId, theme::accent);
    addAndMakeVisible(title);

    homeBtn.setButtonText(juce::String::fromUTF8("\xe2\x8f\xae"));
    homeBtn.setTooltip("Return to start (Home)");
    homeBtn.onClick = [this] { session.engine.locate(0); };
    playBtn.setTooltip("Play / pause (Space)");
    playBtn.onClick = [this] { if (session.engine.isPlaying()) session.engine.stop(); else session.play(); };
    stopBtn.setTooltip("Stop (press again to return to the start)");
    stopBtn.onClick = [this] { session.stop(); };
    recBtn.setTooltip("Record armed tracks (R)");
    recBtn.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xffff2a2a));
    recBtn.onClick = [this] {
        juce::String err;
        if (!session.toggleRecord(err)) message(err);
    };
    loopBtn.setClickingTogglesState(true);
    loopBtn.setTooltip("Loop the range set on the ruler (drag in the lower half of the ruler) (L)");
    loopBtn.onClick = [this] { session.project.loop = loopBtn.getToggleState(); session.changed(); };
    clickBtn.setClickingTogglesState(true);
    clickBtn.setTooltip("Metronome (C)");
    clickBtn.onClick = [this] { session.project.metronome = clickBtn.getToggleState(); session.changed(); };
    for (auto* b : {&homeBtn, &playBtn, &stopBtn, &recBtn, &loopBtn, &clickBtn}) addAndMakeVisible(*b);

    tempoLabel.setColour(juce::Label::textColourId, theme::textDim);
    addAndMakeVisible(tempoLabel);
    tempo.setSliderStyle(juce::Slider::IncDecButtons);
    tempo.setTextBoxStyle(juce::Slider::TextBoxLeft, false, 56, 26);
    tempo.setRange(30, 300, 0.1);
    tempo.setTooltip("Project tempo (the drum generator follows it)");
    tempo.onValueChange = [this] {
        const double bpm = tempo.getValue();
        if (std::abs(bpm - session.project.bpm) < 1e-6) return;
        session.project.bpm = bpm;
        // Audio keeps its real-time length: update clip lengths in beats.
        for (auto& t : session.project.tracks)
            for (auto& c : t.clips)
                if (c->kind == Clip::Kind::Audio) { auto copy = std::make_shared<Clip>(*c); copy->length = copy->lengthSec * bpm / 60.0; c = copy; }
        session.changed();
    };
    addAndMakeVisible(tempo);
    sigBox.addItemList({"2/4", "3/4", "4/4", "5/4", "6/8", "7/8", "7/4", "9/8", "12/8"}, 1);
    sigBox.setTooltip("Time signature");
    sigBox.onChange = [this] {
        const auto parts = juce::StringArray::fromTokens(sigBox.getText(), "/", "");
        if (parts.size() != 2) return;
        session.checkpoint("Time signature");
        session.project.num = parts[0].getIntValue();
        session.project.den = parts[1].getIntValue();
        session.changed();
    };
    addAndMakeVisible(sigBox);
    positionLabel.setFont(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), 17.0f, juce::Font::bold));
    positionLabel.setColour(juce::Label::textColourId, theme::text);
    positionLabel.setColour(juce::Label::backgroundColourId, juce::Colours::black.withAlpha(0.6f));
    positionLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(positionLabel);
    for (auto* l : {&cpuLabel, &deviceLabel}) {
        l->setFont(juce::FontOptions(11.0f));
        l->setColour(juce::Label::textColourId, theme::textDim);
        l->setJustificationType(juce::Justification::centredRight);
        addAndMakeVisible(*l);
    }
    const char* pages[] = {"Arrange", "Mixer", "Drum Generator"};
    for (int i = 0; i < 3; ++i) {
        pageBtns[i].setButtonText(pages[i]);
        pageBtns[i].setRadioGroupId(77);
        pageBtns[i].setClickingTogglesState(true);
        pageBtns[i].onClick = [this, i] { showPage(i); };
        addAndMakeVisible(pageBtns[i]);
    }
    audioBtn.setTooltip("Audio interface, sample rate, buffer size and MIDI inputs");
    audioBtn.onClick = [this] { showAudioSettings(); };
    addAndMakeVisible(audioBtn);
    clickSetBtn.setButtonText(juce::String::fromUTF8("\xe2\x96\xbe"));
    clickSetBtn.setTooltip("Metronome settings: sound, volume, subdivision, count-in, custom samples");
    clickSetBtn.onClick = [this] { showMetronome(); };
    addAndMakeVisible(clickSetBtn);
    tunerBtn.setTooltip("Guitar and bass tuner");
    tunerBtn.onClick = [this] { showTuner(); };
    addAndMakeVisible(tunerBtn);
    arrangeState.setInspector = [this](bool on) { showInspector = on; refreshStrips(true); resized(); };

    arrangeState.openClip = [this](int t, int c) { openClip(t, c); };
    arrangeState.openGenerator = [this](int t) { openGenerator(t); };
    arrangeState.chooseInstrument = [this](int t) { chooseInstrument(t); };
    arrangeState.trackMenu = [this](int t) { trackMenu(t); };
    arrangeState.repaintAll = [this] { arrange.refresh(); refreshStrips(false); };
    arrangeState.handleKey = [this](const juce::KeyPress& k) { return handleEditKey(k); };
    arrangeState.duplicate = [this] { handleEditKey(juce::KeyPress('d', juce::ModifierKeys::commandModifier, 0)); };
    arrangeState.paste = [this](double beat) { pasteAt(beat); };
    arrangeState.toolChanged = [this] { arrange.updateTools(); };
    addAndMakeVisible(arrange);
    mixer.chooseInstrument = [this](int t) { chooseInstrument(t); };
    mixer.insertClicked = [this](int t, int s) { insertClicked(t, s); };
    mixer.onPopOut = [this] { popOutMixer(); };
    addChildComponent(mixer);
    pianoRoll.onClose = [this] { rollOpen = false; pianoRoll.setVisible(false); refreshStrips(true); resized(); };
    pianoRoll.onExpand = [this] { popOutNoteEditor(); };
    addChildComponent(pianoRoll);
    generatorPage.addAndMakeVisible(generatorViewport);
    generatorHint.setText("Add a drum generator track (Track > Add Drum Generator Track) and select it.", juce::dontSendNotification);
    generatorHint.setJustificationType(juce::Justification::centred);
    generatorHint.setColour(juce::Label::textColourId, theme::textDim);
    generatorPage.addAndMakeVisible(generatorHint);
    genPopBtn.setTooltip("Open the drum generator in its own window");
    genPopBtn.onClick = [this] { popOutGenerator(); };
    generatorPage.addAndMakeVisible(genPopBtn);
    genBackBtn.onClick = [this] { generatorWindow.reset(); generatorPopped = false; openGenerator(generatorTrack >= 0 ? generatorTrack : arrangeState.selTrack); };
    generatorPage.addChildComponent(genBackBtn);
    addChildComponent(generatorPage);
    status.setFont(juce::FontOptions(11.5f));
    status.setColour(juce::Label::textColourId, theme::textDim);
    addAndMakeVisible(status);

    // Start with a ready-to-play template: a drum generator track and a guitar track.
    session.project.bpm = 180;
    session.addTrack(TrackType::Drums, "Drums");
    session.addTrack(TrackType::Audio, "Guitar");
    session.project.loopEnd = 16;
    session.selectedTrack = 0;
    arrangeState.selTrack = 0;
    session.changed(false);
    session.dirty = false;
    showPage(0);
    updateTransport();
    setWantsKeyboardFocus(true);
    setSize(1600, 940);
    startTimerHz(15);
}

MainComponent::~MainComponent() {
#if JUCE_MAC
    juce::MenuBarModel::setMacMainMenu(nullptr);
#endif
    windows.clear();
    mixerWindow.reset();
    rollWindow.reset();
    generatorWindow.reset();
    tunerWindow.reset();
    metronomeWindow.reset();
    inspectorStrip.reset();
    rollStrip.reset();
    genStrip.reset();
    generatorViewport.setViewedComponent(nullptr, false);
    generatorEditor.reset();
    devices.removeMidiInputDeviceCallback({}, &session.engine.midiInput());
    devices.removeAudioCallback(&session.engine);
    session.removeChangeListener(this);
}

void MainComponent::paint(juce::Graphics& g) {
    g.fillAll(theme::bg);
    if (background.isValid()) {
        const auto area = getLocalBounds().toFloat();
        const float side = area.getHeight();
        const juce::Rectangle<float> art((area.getWidth() - side) * 0.5f, 0.0f, side, side);
        g.drawImage(background, art, juce::RectanglePlacement::stretchToFit);
        const float fade = side * 0.15f;
        g.setGradientFill(juce::ColourGradient(theme::bg, art.getX(), 0, theme::bg.withAlpha(0.0f), art.getX() + fade, 0, false));
        g.fillRect(art.withWidth(fade));
        g.setGradientFill(juce::ColourGradient(theme::bg.withAlpha(0.0f), art.getRight() - fade, 0, theme::bg, art.getRight(), 0, false));
        g.fillRect(art.withLeft(art.getRight() - fade));
        g.setColour(juce::Colours::black.withAlpha(0.5f));
        g.fillAll();
    }
    const int menuH = menuBar.isVisible() ? 24 : 0;
    g.setColour(theme::panel.darker(0.2f).withAlpha(0.94f));
    g.fillRect(0, menuH, getWidth(), 52);
    g.setColour(theme::outline);
    g.fillRect(0, menuH + 52, getWidth(), 1);
    g.setColour(theme::panel.withAlpha(0.94f));
    g.fillRect(0, getHeight() - 22, getWidth(), 22);
}

void MainComponent::resized() {
    auto r = getLocalBounds();
    if (menuBar.isVisible()) menuBar.setBounds(r.removeFromTop(24));
    auto top = r.removeFromTop(52).reduced(10, 10);
    title.setBounds(top.removeFromLeft(120));
    auto place = [&](juce::Component& c, int w, int gap = 6) { c.setBounds(top.removeFromLeft(w)); top.removeFromLeft(gap); };
    place(homeBtn, 36);
    place(playBtn, 58);
    place(stopBtn, 58);
    place(recBtn, 52, 14);
    place(loopBtn, 54);
    place(clickBtn, 50, 0);
    place(clickSetBtn, 22, 14);
    place(tempoLabel, 34, 0);
    place(tempo, 110);
    place(sigBox, 64, 10);
    place(positionLabel, 196, 12);
    auto right = top;
    audioBtn.setBounds(right.removeFromRight(76));
    right.removeFromRight(8);
    auto info = right.removeFromRight(140);
    deviceLabel.setBounds(info.removeFromTop(info.getHeight() / 2));
    cpuLabel.setBounds(info);
    right.removeFromRight(10);
    for (int i = 2; i >= 0; --i) { pageBtns[i].setBounds(right.removeFromRight(i == 2 ? 118 : i == 1 ? 68 : 76)); right.removeFromRight(4); }
    right.removeFromRight(8);
    tunerBtn.setBounds(right.removeFromRight(58));
    r.removeFromTop(1);
    status.setBounds(r.removeFromBottom(22).reduced(10, 0));
    auto content = r;
    if (rollOpen && page == 0) {
        auto roll = content.removeFromBottom(std::min(340, content.getHeight() / 2));
        if (rollStrip) rollStrip->setBounds(roll.removeFromRight(124).reduced(2, 2));
        pianoRoll.setBounds(roll);
    }
    if (inspectorStrip && page == 0) inspectorStrip->setBounds(content.removeFromLeft(124).reduced(2, 2));
    arrange.setBounds(content);
    mixer.setBounds(r);
    generatorPage.setBounds(r);
    auto gp = generatorPage.getLocalBounds();
    auto gh = gp.removeFromTop(30).reduced(8, 4);
    genPopBtn.setBounds(gh.removeFromRight(80));
    if (genStrip) genStrip->setBounds(gp.removeFromRight(124).reduced(2, 2));
    generatorViewport.setBounds(gp);
    if (generatorEditor) generatorEditor->setSize(std::max(1200, generatorViewport.getWidth()), std::max(700, generatorViewport.getHeight()));
    generatorHint.setBounds(gp.withTrimmedBottom(gp.getHeight() / 2));
    genBackBtn.setBounds(gp.withSizeKeepingCentre(260, 30));
}

void MainComponent::showPage(int p) {
    page = p;
    for (int i = 0; i < 3; ++i) pageBtns[i].setToggleState(i == p, juce::dontSendNotification);
    arrange.setVisible(p == 0);
    pianoRoll.setVisible(p == 0 && rollOpen);
    mixer.setVisible(p == 1);
    generatorPage.setVisible(p == 2);
    refreshStrips(true);
    if (p == 2) {
        int t = session.selectedTrack = arrangeState.selTrack;
        if (!session.track(t) || !session.track(t)->generator)
            for (int i = 0; i < static_cast<int>(session.project.tracks.size()); ++i)
                if (session.project.tracks[static_cast<size_t>(i)].generator) { t = i; break; }
        openGenerator(t);
    }
    resized();
}

void MainComponent::openGenerator(int ti) {
    auto* t = session.track(ti);
    if (!t || !t->generator) {
        generatorViewport.setViewedComponent(nullptr, false);
        generatorEditor.reset();
        generatorHint.setVisible(true);
        generatorTrack = -1;
        if (page != 2) showPage(2);
        return;
    }
    if (generatorPopped) {
        // Already in its own window: switch that window to this track.
        generatorTrack = ti;
        popOutGenerator();
        return;
    }
    if (generatorTrack != ti || !generatorEditor) {
        generatorViewport.setViewedComponent(nullptr, false);
        generatorEditor.reset(t->generator->createEditor());
        generatorEditor->setSize(std::max(1200, generatorViewport.getWidth()), std::max(700, generatorViewport.getHeight()));
        generatorViewport.setViewedComponent(generatorEditor.get(), false);
        generatorTrack = ti;
    }
    generatorHint.setVisible(false);
    genBackBtn.setVisible(false);
    if (page != 2) showPage(2);
    refreshStrips(true);
}

void MainComponent::openClip(int ti, int ci) {
    arrangeState.selTrack = ti;
    arrangeState.selClip = ci;
    pianoRoll.setClip(ti, ci);
    rollOpen = true;
    if (page != 0) showPage(0);
    pianoRoll.setVisible(true);
    resized();
    pianoRoll.setClip(ti, ci);  // again, now that it has its size
    refreshStrips(true);
    resized();
}

void MainComponent::message(const juce::String& text) {
    statusText = text;
    statusUntil = juce::Time::getMillisecondCounterHiRes() + 6000;
    status.setText(text, juce::dontSendNotification);
}

void MainComponent::changeListenerCallback(juce::ChangeBroadcaster*) {
    // Close views whose objects went away (delete track, undo, open project).
    auto exists = [this](const std::shared_ptr<Device>& d) {
        for (const auto& t : session.project.tracks) {
            if (t.instrument == d) return true;
            for (const auto& i : t.inserts) if (i == d) return true;
        }
        for (const auto& i : session.project.masterInserts) if (i == d) return true;
        return false;
    };
    windows.erase(std::remove_if(windows.begin(), windows.end(), [&](const auto& w) { return !exists(w->device); }), windows.end());
    if (generatorPopped) {
        auto* t = session.track(generatorTrack);
        if (!t || !t->generator) { generatorWindow.reset(); generatorPopped = false; generatorTrack = -1; genBackBtn.setVisible(false); generatorHint.setVisible(true); }
    } else if (generatorTrack >= 0) {
        auto* t = session.track(generatorTrack);
        if (!t || !t->generator || !generatorEditor || generatorEditor->getAudioProcessor() != t->generator.get()) {
            generatorViewport.setViewedComponent(nullptr, false);
            generatorEditor.reset();
            generatorTrack = -1;
            generatorHint.setVisible(true);
        }
    }
    if (rollOpen) {
        auto* t = session.track(pianoRoll.track());
        if (!t || arrangeState.selClip < 0 || arrangeState.selClip >= static_cast<int>(t->clips.size())) {
            rollOpen = false;
            pianoRoll.setVisible(false);
            resized();
        }
    }
    if (rollWindow) {
        auto* c = dynamic_cast<EditorWithStrip*>(rollWindow->getContentComponent());
        auto* roll = c ? dynamic_cast<PianoRoll*>(c->editor.get()) : nullptr;
        if (!roll || !session.clipAt(roll->track(), roll->clipIndex())) rollWindow.reset();
    }
    if (arrangeState.selTrack >= static_cast<int>(session.project.tracks.size())) arrangeState.selTrack = static_cast<int>(session.project.tracks.size()) - 1;
    session.selectedTrack = arrangeState.selTrack;
    refreshStrips(stripTrackCount != session.project.tracks.size());
    for (auto* st : {inspectorStrip.get(), rollStrip.get(), genStrip.get()}) if (st) st->update();
    updateTransport();
    menuItemsChanged();
}

void MainComponent::updateTransport() {
    const auto& p = session.project;
    if (std::abs(tempo.getValue() - p.bpm) > 1e-6) tempo.setValue(p.bpm, juce::dontSendNotification);
    sigBox.setText(juce::String(p.num) + "/" + juce::String(p.den), juce::dontSendNotification);
    loopBtn.setToggleState(p.loop, juce::dontSendNotification);
    clickBtn.setToggleState(p.metronome, juce::dontSendNotification);
    if (auto* w = findParentComponentOfClass<juce::DocumentWindow>())
        w->setName("Metalidim - " + p.name + (session.dirty ? " *" : ""));
}

void MainComponent::timerCallback() {
    if (session.engine.isCountingIn()) {
        const int bars = std::max(1, session.project.click.countInBars);
        const int bar = std::min(bars, 1 + static_cast<int>(session.engine.countInProgress() * bars));
        positionLabel.setText("COUNT-IN  " + juce::String(bar) + " / " + juce::String(bars), juce::dontSendNotification);
    } else {
        positionLabel.setText(formatPosition(session.engine.positionBeats(), session.project), juce::dontSendNotification);
    }
    refreshStrips(false);
    for (auto* st : {inspectorStrip.get(), rollStrip.get(), genStrip.get()}) if (st && st->isShowing()) st->updateMeter();
    if (session.isRecording()) arrange.repaint();
    const bool playing = session.engine.isPlaying();
    playBtn.setButtonText(playing ? "Pause" : "Play");
    playBtn.setColour(juce::TextButton::buttonColourId, playing ? theme::accent : theme::accentDark);
    recBtn.setToggleState(session.isRecording(), juce::dontSendNotification);
    if (auto* d = devices.getCurrentAudioDevice())
        deviceLabel.setText(d->getName() + "  " + juce::String(d->getCurrentSampleRate() / 1000.0, 1) + " kHz / " + juce::String(d->getCurrentBufferSizeSamples()), juce::dontSendNotification);
    else
        deviceLabel.setText("No audio device", juce::dontSendNotification);
    cpuLabel.setText("DSP " + juce::String(juce::roundToInt(devices.getCpuUsage() * 100)) + "%", juce::dontSendNotification);
    if (statusText.isNotEmpty() && juce::Time::getMillisecondCounterHiRes() > statusUntil) { statusText.clear(); status.setText({}, juce::dontSendNotification); }
    if (statusText.isEmpty()) {
        int armed = 0;
        for (const auto& t : session.project.tracks) armed += t.arm ? 1 : 0;
        status.setText(session.isRecording() ? juce::String("Recording ") + juce::String(armed) + " track(s)..."
                                             : "Space: play/pause   R: record   L: loop   C: click   Ctrl/Cmd+Z: undo   Drop audio or MIDI files onto the arrangement",
                       juce::dontSendNotification);
    }
    if (rollOpen && playing) pianoRoll.repaint();
}

bool MainComponent::keyPressed(const juce::KeyPress& k) {
    const auto cmd = juce::ModifierKeys::commandModifier;
    if (k == juce::KeyPress::spaceKey) { playBtn.triggerClick(); return true; }
    if (k == juce::KeyPress('r', 0, 0)) { recBtn.triggerClick(); return true; }
    if (k == juce::KeyPress('l', 0, 0)) { loopBtn.triggerClick(); return true; }
    if (k == juce::KeyPress('c', 0, 0)) { clickBtn.triggerClick(); return true; }
    if (k == juce::KeyPress::homeKey) { session.engine.locate(0); return true; }
    if (k == juce::KeyPress('z', cmd, 0)) { menuItemSelected(kUndo, 1); return true; }
    if (k == juce::KeyPress('z', cmd | juce::ModifierKeys::shiftModifier, 0) || k == juce::KeyPress('y', cmd, 0)) { menuItemSelected(kRedo, 1); return true; }
    if (k == juce::KeyPress('s', cmd, 0)) { save(); return true; }
    if (k == juce::KeyPress('o', cmd, 0)) { openDialog(); return true; }
    if (k == juce::KeyPress('n', cmd, 0)) { menuItemSelected(kNew, 0); return true; }
    return handleEditKey(k);
}

// ------------------------------------------------------------------------------------ menus

juce::StringArray MainComponent::getMenuBarNames() { return {"File", "Edit", "Track", "Options", "Window", "Help"}; }

juce::PopupMenu MainComponent::getMenuForIndex(int index, const juce::String&) {
    juce::PopupMenu m;
    if (index == 0) {
        m.addItem(kNew, "New Project");
        m.addItem(kOpen, "Open Project...");
        juce::PopupMenu recent;
        const auto list = juce::StringArray::fromLines(host.settings->getValue("recent"));
        for (int i = 0; i < list.size(); ++i) if (list[i].isNotEmpty()) recent.addItem(kRecentBase + i, list[i]);
        m.addSubMenu("Open Recent", recent, recent.getNumItems() > 0);
        m.addSeparator();
        m.addItem(kSave, "Save");
        m.addItem(kSaveAs, "Save As...");
        m.addSeparator();
        m.addItem(kImportAudio, "Import Audio...");
        m.addItem(kImportMidi, "Import MIDI...");
        m.addItem(kExport, "Export Mixdown (WAV)...");
#if !JUCE_MAC
        m.addSeparator();
        m.addItem(kQuit, "Quit");
#endif
    } else if (index == 1) {
        m.addItem(kUndo, "Undo " + session.undoName(), session.canUndo());
        m.addItem(kRedo, "Redo", session.canRedo());
        m.addSeparator();
        const bool any = arrangeState.selClip >= 0 || !arrangeState.selection.empty();
        m.addItem(kCut, "Cut  (Ctrl/Cmd+X)", any);
        m.addItem(kCopy, "Copy  (Ctrl/Cmd+C)", any);
        m.addItem(kPaste, "Paste at Playhead  (Ctrl/Cmd+V)", !arrangeState.clipboard.empty());
        m.addItem(kDuplicateClip, "Duplicate  (Ctrl/Cmd+D)", any);
        m.addItem(kDeleteClip, "Delete  (Del)", any);
        m.addItem(kSelectAll, "Select All Clips  (Ctrl/Cmd+A)");
        m.addSeparator();
        m.addItem(kSplit, "Split at Playhead  (S)");
        m.addItem(kSplitAll, "Split All Tracks at Playhead  (Shift+S)");
        m.addItem(kGlue, "Glue  (G)", any);
        m.addItem(kMuteClips, "Mute / Unmute Clips  (M)", any);
        m.addItem(kNudgeLeft, "Nudge Left  (Left arrow)", any);
        m.addItem(kNudgeRight, "Nudge Right  (Right arrow)", any);
        m.addSeparator();
        juce::PopupMenu tools;
        const char* names[] = {"Select  (1)", "Razor  (2)", "Pencil  (3)", "Eraser  (4)", "Mute  (5)", "Glue  (6)"};
        for (int i = 0; i < 6; ++i) tools.addItem(kToolBase + i, names[i], true, static_cast<int>(arrangeState.tool) == i);
        m.addSubMenu("Tools", tools);
        m.addItem(kLoop + 100, "Snap to Grid", true, arrangeState.snapOn);
        m.addItem(kLoop + 101, "Snap to Clips, Playhead and Loop", true, arrangeState.snapToClips);
    } else if (index == 2) {
        m.addItem(kAddAudio, "Add Audio Track");
        m.addItem(kAddMidi, "Add MIDI Instrument Track");
        m.addItem(kAddDrums, "Add Drum Generator Track");
        m.addSeparator();
        const auto* t = session.track(arrangeState.selTrack);
        m.addItem(kEditGenerator, "Edit Drum Generator", t && t->generator);
        m.addItem(kConvert, "Convert Generated Drums to MIDI Track", t && t->generator);
        m.addSeparator();
        m.addItem(kDeleteTrack, "Delete Selected Track", t != nullptr);
    } else if (index == 3) {
        m.addItem(kAudioSettings, "Audio / MIDI Settings...");
        m.addItem(kPluginManager, "Plugin Manager (scan VST3)...");
        juce::PopupMenu outs;
        outs.addItem(kMidiOutBase, "None", true, session.midiOutputId().isEmpty());
        const auto list = juce::MidiOutput::getAvailableDevices();
        for (int i = 0; i < list.size(); ++i) outs.addItem(kMidiOutBase + 1 + i, list[i].name, true, list[i].identifier == session.midiOutputId());
        m.addSubMenu("MIDI Output", outs);
        m.addSeparator();
        m.addItem(kMetronome, "Metronome", true, session.project.metronome);
        m.addItem(kWinMetronome, "Metronome Settings...");
        m.addItem(kLoop, "Loop", true, session.project.loop);
    } else if (index == 4) {
        m.addItem(kWinMixer, "Mixer Window");
        m.addItem(kWinNotes, "Note Editor Window", rollOpen);
        m.addItem(kWinGenerator, "Drum Generator Window");
        m.addItem(kWinTuner, "Tuner");
        m.addItem(kWinMetronome, "Metronome Settings");
        m.addSeparator();
        m.addItem(kInspector, "Track Inspector", true, showInspector);
    } else {
        m.addItem(kDocs, "Documentation (GitHub)");
        m.addItem(kAbout, "About Metalidim");
    }
    return m;
}

void MainComponent::menuItemSelected(int id, int) {
    juce::String err;
    switch (id) {
        case kNew:
            confirmClose([this](bool ok) {
                if (!ok) return;
                windows.clear();
                session.newProject();
                session.project.bpm = 180;
                session.addTrack(TrackType::Drums, "Drums");
                session.addTrack(TrackType::Audio, "Guitar");
                session.dirty = false;
                arrangeState.selTrack = 0;
                arrangeState.selClip = -1;
                showPage(0);
            });
            break;
        case kOpen: openDialog(); break;
        case kSave: save(); break;
        case kSaveAs: saveAs(); break;
        case kImportAudio: importFiles(false); break;
        case kImportMidi: importFiles(true); break;
        case kExport: exportMixdown(); break;
        case kQuit: juce::JUCEApplication::getInstance()->systemRequestedQuit(); break;
        case kUndo: session.undo(); if (rollOpen) pianoRoll.setClip(pianoRoll.track(), arrangeState.selClip); break;
        case kRedo: session.redo(); if (rollOpen) pianoRoll.setClip(pianoRoll.track(), arrangeState.selClip); break;
        case kDeleteClip: handleEditKey(juce::KeyPress(juce::KeyPress::deleteKey)); break;
        case kDuplicateClip: handleEditKey(juce::KeyPress('d', juce::ModifierKeys::commandModifier, 0)); break;
        case kCut: copySelection(true); break;
        case kCopy: copySelection(false); break;
        case kPaste: pasteAt(session.engine.positionBeats()); break;
        case kSelectAll: handleEditKey(juce::KeyPress('a', juce::ModifierKeys::commandModifier, 0)); break;
        case kSplit: handleEditKey(juce::KeyPress('s')); break;
        case kSplitAll: handleEditKey(juce::KeyPress('s', juce::ModifierKeys::shiftModifier, 0)); break;
        case kGlue: handleEditKey(juce::KeyPress('g')); break;
        case kMuteClips: handleEditKey(juce::KeyPress('m')); break;
        case kNudgeLeft: handleEditKey(juce::KeyPress(juce::KeyPress::leftKey)); break;
        case kNudgeRight: handleEditKey(juce::KeyPress(juce::KeyPress::rightKey)); break;
        case kLoop + 100: arrangeState.snapOn = !arrangeState.snapOn; arrange.updateTools(); break;
        case kLoop + 101: arrangeState.snapToClips = !arrangeState.snapToClips; arrange.updateTools(); break;
        case kWinMixer: popOutMixer(); break;
        case kWinNotes: popOutNoteEditor(); break;
        case kWinGenerator: popOutGenerator(); break;
        case kWinTuner: showTuner(); break;
        case kWinMetronome: showMetronome(); break;
        case kInspector:
            arrangeState.inspectorOn = !arrangeState.inspectorOn;
            arrangeState.setInspector(arrangeState.inspectorOn);
            arrange.updateTools();
            break;
        case kAddAudio: arrangeState.selTrack = session.addTrack(TrackType::Audio); break;
        case kAddMidi: arrangeState.selTrack = session.addTrack(TrackType::Midi); break;
        case kAddDrums: arrangeState.selTrack = session.addTrack(TrackType::Drums); break;
        case kDeleteTrack: session.deleteTrack(arrangeState.selTrack); break;
        case kEditGenerator: openGenerator(arrangeState.selTrack); break;
        case kConvert: {
            const int t = session.convertGeneratorToMidi(arrangeState.selTrack, err);
            if (t < 0) message(err);
            else { arrangeState.selTrack = t; message("Generated drums copied to an editable MIDI track; the drum generator track was muted"); }
            break;
        }
        case kAudioSettings: showAudioSettings(); break;
        case kPluginManager: showPluginManager(); break;
        case kMetronome: session.project.metronome = !session.project.metronome; session.changed(); break;
        case kLoop: session.project.loop = !session.project.loop; session.changed(); break;
        case kDocs: juce::URL("https://github.com/vfxchris581/Metalidim/blob/main/docs/STUDIO.md").launchInDefaultBrowser(); break;
        case kAbout:
            juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::InfoIcon, "Metalidim " METALIDIM_VERSION,
                "Metal drum generator and studio.\n\nBuilt with JUCE. VST is a trademark of Steinberg Media Technologies GmbH. "
                "ASIO is a trademark and software of Steinberg Media Technologies GmbH.");
            break;
        default:
            if (id >= kToolBase && id < kToolBase + 6) { setTool(static_cast<ArrangeState::Tool>(id - kToolBase)); break; }
            if (id >= kMidiOutBase) {
                const auto list = juce::MidiOutput::getAvailableDevices();
                const int i = id - kMidiOutBase - 1;
                const auto ident = i >= 0 && i < list.size() ? list[i].identifier : juce::String();
                if (!session.setMidiOutput(ident)) message("Could not open the MIDI output");
                else host.settings->setValue("midiOut", ident);
            } else if (id >= kRecentBase) {
                const auto list = juce::StringArray::fromLines(host.settings->getValue("recent"));
                const auto f = juce::File(list[id - kRecentBase]);
                confirmClose([this, f](bool ok) { if (ok) openProject(f); });
            }
            break;
    }
}

// ------------------------------------------------------------------------- devices & slots

void MainComponent::openEditor(std::shared_ptr<Device> d) {
    if (!d || !d->processor) { if (d) message(d->name + " is not loaded: " + d->missing); return; }
    for (auto& w : windows) if (w->device == d) { w->toFront(true); return; }
    if (d->builtinId.isNotEmpty()) { message(d->name + " has no settings window"); return; }
    windows.push_back(std::make_unique<PluginWindow>(d, [this](PluginWindow* w) {
        juce::MessageManager::callAsync([this, w] {
            windows.erase(std::remove_if(windows.begin(), windows.end(), [w](const auto& p) { return p.get() == w; }), windows.end());
        });
    }));
}

void MainComponent::chooseInstrument(int ti) {
    auto* t = session.track(ti);
    if (!t || t->type == TrackType::Audio) return;
    juce::PopupMenu m;
    if (t->instrument) {
        m.addItem(2, "Open " + t->instrument->name);
        m.addItem(3, t->type == TrackType::Drums ? "Remove (use the Metalidim kit)" : "Remove instrument");
        m.addSeparator();
    }
    juce::PopupMenu choose;
    host.fillMenu(choose, true);
    m.addSubMenu(t->instrument ? "Replace with" : "Choose instrument", choose);
    m.showMenuAsync({}, [this, ti](int r) {
        auto* tr = session.track(ti);
        if (!tr || r == 0) return;
        if (r == 2) { openEditor(tr->instrument); return; }
        if (r == 3) { session.clearInstrument(ti); return; }
        juce::String builtin, err;
        juce::PluginDescription desc;
        if (!host.resolveMenuResult(r, true, builtin, desc)) return;
        if (!session.setInstrument(ti, builtin, desc, err)) message(err);
        else if (builtin.isEmpty()) openEditor(session.track(ti)->instrument);
    });
}

void MainComponent::insertClicked(int ti, int slot) {
    auto* list = session.insertsOf(ti);
    if (!list) return;
    juce::PopupMenu effects;
    host.fillMenu(effects, false);
    if (slot < static_cast<int>(list->size())) {
        auto d = (*list)[static_cast<size_t>(slot)];
        juce::PopupMenu m;
        m.addItem(1, "Open editor", d->processor != nullptr);
        m.addItem(2, d->bypass ? "Enable" : "Bypass");
        m.addSubMenu("Replace with", effects);
        m.addItem(3, "Remove");
        m.showMenuAsync({}, [this, ti, slot, d](int r) {
            if (r == 1) openEditor(d);
            else if (r == 2) session.setBypass(ti, slot, !d->bypass);
            else if (r == 3) session.removeInsert(ti, slot);
            else if (r >= 1000) {
                juce::String builtin, err;
                juce::PluginDescription desc;
                if (host.resolveMenuResult(r, false, builtin, desc) && !session.setInsert(ti, slot, builtin, desc, err)) message(err);
            }
        });
    } else {
        effects.showMenuAsync({}, [this, ti, slot](int r) {
            juce::String builtin, err;
            juce::PluginDescription desc;
            if (r <= 0 || !host.resolveMenuResult(r, false, builtin, desc)) return;
            if (!session.setInsert(ti, slot, builtin, desc, err)) message(err);
            else if (auto* l = session.insertsOf(ti); l && !l->empty()) openEditor(l->back());
        });
    }
}

void MainComponent::trackMenu(int ti) {
    auto* t = session.track(ti);
    if (!t) return;
    arrangeState.selTrack = ti;
    juce::PopupMenu m;
    if (t->generator) {
        m.addItem(1, "Edit drum generator");
        m.addItem(2, "Convert generated drums to MIDI track");
        m.addSeparator();
    }
    if (t->type == TrackType::Audio) {
        juce::PopupMenu in;
        int numIn = 2;
        if (auto* d = devices.getCurrentAudioDevice()) numIn = std::max(1, d->getActiveInputChannels().countNumberOfSetBits());
        for (int c = 0; c < numIn; ++c) in.addItem(100 + c, "Input " + juce::String(c + 1) + " (mono)", true, !t->inputStereo && t->input == c);
        for (int c = 0; c + 1 < numIn; c += 2) in.addItem(200 + c, "Inputs " + juce::String(c + 1) + "+" + juce::String(c + 2) + " (stereo)", true, t->inputStereo && t->input == c);
        m.addSubMenu("Record input", in);
    } else {
        m.addItem(3, "Send MIDI to the MIDI output", true, t->sendMidiOut);
        m.addItem(4, "Instrument...");
    }
    m.addSeparator();
    m.addItem(5, "Move up", ti > 0);
    m.addItem(6, "Move down", ti + 1 < static_cast<int>(session.project.tracks.size()));
    m.addItem(7, "Delete track");
    m.showMenuAsync({}, [this, ti](int r) {
        auto* tr = session.track(ti);
        if (!tr) return;
        juce::String err;
        if (r == 1) openGenerator(ti);
        else if (r == 2) { const int n = session.convertGeneratorToMidi(ti, err); if (n < 0) message(err); }
        else if (r == 3) { tr->sendMidiOut = !tr->sendMidiOut; session.changed(); if (session.midiOutputId().isEmpty()) message("Choose a device in Options > MIDI Output"); }
        else if (r == 4) chooseInstrument(ti);
        else if (r == 5) session.moveTrack(ti, ti - 1);
        else if (r == 6) session.moveTrack(ti, ti + 1);
        else if (r == 7) session.deleteTrack(ti);
        else if (r >= 200) { tr->input = r - 200; tr->inputStereo = true; session.changed(); }
        else if (r >= 100) { tr->input = r - 100; tr->inputStereo = false; session.changed(); }
    });
}

void MainComponent::showAudioSettings() {
    auto* sel = new juce::AudioDeviceSelectorComponent(devices, 0, 32, 0, 32, true, false, true, false);
    sel->setSize(560, 520);
    juce::DialogWindow::LaunchOptions o;
    o.content.setOwned(sel);
    o.dialogTitle = "Audio / MIDI Settings";
    o.dialogBackgroundColour = theme::panel;
    o.useNativeTitleBar = true;
    o.resizable = true;
    o.launchAsync();
}

void MainComponent::showPluginManager() {
    auto c = host.createScanner();
    c->setSize(760, 560);
    juce::DialogWindow::LaunchOptions o;
    o.content.setOwned(c.release());
    o.dialogTitle = "Plugin Manager: Options > Scan for new or updated VST3 plug-ins";
    o.dialogBackgroundColour = theme::panel;
    o.useNativeTitleBar = true;
    o.resizable = true;
    o.launchAsync();
}

// ------------------------------------------------------------------------------------ files

void MainComponent::addRecent(const juce::File& f) {
    auto list = juce::StringArray::fromLines(host.settings->getValue("recent"));
    list.removeString(f.getFullPathName());
    list.insert(0, f.getFullPathName());
    list.removeEmptyStrings();
    while (list.size() > 10) list.remove(10);
    host.settings->setValue("recent", list.joinIntoString("\n"));
}

bool MainComponent::openProject(const juce::File& f) {
    windows.clear();
    generatorViewport.setViewedComponent(nullptr, false);
    generatorEditor.reset();
    generatorTrack = -1;
    juce::String err;
    const bool ok = session.open(f, err);
    if (!ok) { juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Open project", err); return false; }
    if (err.isNotEmpty()) juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Open project", err);
    addRecent(session.projectFile());
    arrangeState.selTrack = session.project.tracks.empty() ? -1 : 0;
    arrangeState.selClip = -1;
    rollOpen = false;
    showPage(0);
    message("Opened " + session.project.name);
    return true;
}

void MainComponent::openDialog() {
    chooser = std::make_unique<juce::FileChooser>("Open Metalidim project", Session::defaultProjectsDir(), "*.mdaw");
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this](const juce::FileChooser& fc) {
        const auto f = fc.getResult();
        if (f == juce::File()) return;
        confirmClose([this, f](bool ok) { if (ok) openProject(f); });
    });
}

void MainComponent::saveAs(std::function<void(bool)> after) {
    chooser = std::make_unique<juce::FileChooser>("Save project as (a folder is created)", Session::defaultProjectsDir().getChildFile(session.project.name), "");
    chooser->launchAsync(juce::FileBrowserComponent::saveMode, [this, after](const juce::FileChooser& fc) {
        auto f = fc.getResult();
        if (f == juce::File()) { if (after) after(false); return; }
        if (f.hasFileExtension("mdaw")) f = f.withFileExtension("");
        juce::String err;
        const bool ok = session.saveAs(f, err);
        if (!ok) juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Save", err);
        else { addRecent(session.projectFile()); message("Saved " + session.projectFile().getFullPathName()); }
        updateTransport();
        if (after) after(ok);
    });
}

void MainComponent::save(std::function<void(bool)> after) {
    if (!session.projectFile().existsAsFile()) { saveAs(after); return; }
    juce::String err;
    const bool ok = session.save(err);
    if (!ok) juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Save", err);
    else { addRecent(session.projectFile()); message("Saved"); }
    updateTransport();
    if (after) after(ok);
}

void MainComponent::confirmClose(std::function<void(bool)> done) {
    if (!session.dirty) { done(true); return; }
    auto opts = juce::MessageBoxOptions::makeOptionsYesNoCancel(juce::MessageBoxIconType::QuestionIcon, "Save changes?",
                                                                "Save the changes to " + session.project.name + "?", "Save", "Don't Save", "Cancel");
    juce::AlertWindow::showAsync(opts, [this, done](int r) {
        if (r == 1) save([done](bool ok) { done(ok); });
        else if (r == 2) done(true);
        else done(false);
    });
}

void MainComponent::importFiles(bool midi) {
    chooser = std::make_unique<juce::FileChooser>(midi ? "Import MIDI" : "Import audio", juce::File::getSpecialLocation(juce::File::userMusicDirectory),
                                                  midi ? "*.mid;*.midi" : "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems,
                         [this, midi](const juce::FileChooser& fc) {
        const double beat = session.engine.positionBeats();
        for (const auto& f : fc.getResults()) {
            int ti = arrangeState.selTrack;
            auto* t = session.track(ti);
            if (!t || (midi ? t->type == TrackType::Audio : t->type != TrackType::Audio)) ti = session.addTrack(midi ? TrackType::Midi : TrackType::Audio, f.getFileNameWithoutExtension());
            juce::String err;
            if (!(midi ? session.importMidi(ti, f, beat, err) : session.importAudio(ti, f, beat, err))) message(err);
        }
    });
}

void MainComponent::exportMixdown() {
    chooser = std::make_unique<juce::FileChooser>("Export mixdown", Session::defaultProjectsDir().getChildFile(session.project.name + ".wav"), "*.wav");
    chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [this](const juce::FileChooser& fc) {
        const auto f = fc.getResult().withFileExtension("wav");
        if (fc.getResult() == juce::File()) return;
        struct Job : juce::ThreadWithProgressWindow {
            Job(Session& s, juce::File file) : ThreadWithProgressWindow("Exporting " + file.getFileName(), true, true), session(s), out(std::move(file)) {}
            void run() override {
                ok = session.exportMixdown(out, error, [this](double p) { setProgress(p); return !threadShouldExit(); });
            }
            Session& session;
            juce::File out;
            juce::String error;
            bool ok = false;
        };
        Job job(session, f);
        job.runThread();
        if (job.ok) { message("Exported " + f.getFullPathName()); f.revealToUser(); }
        else juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Export", job.error);
    });
}

// ------------------------------------------------------------------------------- editing

void MainComponent::setTool(ArrangeState::Tool t) {
    arrangeState.tool = t;
    arrange.updateTools();
    static const char* names[] = {"Select", "Razor", "Pencil", "Eraser", "Mute", "Glue"};
    message(juce::String(names[static_cast<int>(t)]) + " tool");
}

void MainComponent::copySelection(bool cut) {
    auto sel = arrangeState.selection;
    if (sel.empty() && arrangeState.selClip >= 0) sel = {{arrangeState.selTrack, arrangeState.selClip}};
    if (sel.empty()) return;
    int minTrack = 1 << 30;
    double minStart = 1e18;
    for (const auto& [t, c] : sel)
        if (auto* cl = session.clipAt(t, c)) { minTrack = std::min(minTrack, t); minStart = std::min(minStart, cl->start); }
    arrangeState.clipboard.clear();
    for (const auto& [t, c] : sel)
        if (auto* cl = session.clipAt(t, c)) {
            Clip x = *cl;
            x.start -= minStart;
            arrangeState.clipboard.push_back({t - minTrack, x});
        }
    if (cut) {
        session.checkpoint("Cut");
        std::sort(sel.begin(), sel.end(), [](const auto& a, const auto& b) { return a.first != b.first ? a.first < b.first : a.second > b.second; });
        for (const auto& [t, c] : sel)
            if (auto* tr = session.track(t); tr && c < static_cast<int>(tr->clips.size())) { tr->clips.erase(tr->clips.begin() + c); tr->runtime->needAllOff = true; }
        arrangeState.selection.clear();
        arrangeState.selClip = -1;
        session.changed();
    }
    message(juce::String(static_cast<int>(arrangeState.clipboard.size())) + " clip(s) " + (cut ? "cut" : "copied"));
}

void MainComponent::pasteAt(double beat) {
    if (arrangeState.clipboard.empty()) return;
    const int base = std::max(0, arrangeState.selTrack);
    session.checkpoint("Paste");
    arrangeState.selection.clear();
    int pasted = 0;
    for (const auto& [off, c] : arrangeState.clipboard) {
        auto* t = session.track(base + off);
        if (!t || (t->type == TrackType::Audio) != (c.kind == Clip::Kind::Audio)) continue;
        Clip x = c;
        x.start = beat + c.start;
        t->clips.push_back(std::make_shared<Clip>(x));
        arrangeState.selection.push_back({base + off, static_cast<int>(t->clips.size()) - 1});
        ++pasted;
    }
    session.changed();
    if (pasted == 0) message("Nothing pasted: select a track of the same kind (audio or MIDI)");
}

void MainComponent::nudge(double beats) {
    auto sel = arrangeState.selection;
    if (sel.empty() && arrangeState.selClip >= 0) sel = {{arrangeState.selTrack, arrangeState.selClip}};
    if (sel.empty()) return;
    session.checkpoint("Nudge");
    for (const auto& [t, c] : sel)
        if (auto* cl = session.clipAt(t, c)) {
            Clip x = *cl;
            x.start = std::max(0.0, x.start + beats);
            session.project.tracks[static_cast<size_t>(t)].clips[static_cast<size_t>(c)] = std::make_shared<Clip>(x);
        }
    session.changed();
}

bool MainComponent::handleEditKey(const juce::KeyPress& k) {
    const auto cmd = juce::ModifierKeys::commandModifier;
    const int code = k.getKeyCode();
    const auto mods = k.getModifiers();
    auto sel = arrangeState.selection;
    if (sel.empty() && arrangeState.selClip >= 0) sel = {{arrangeState.selTrack, arrangeState.selClip}};
    if (!mods.isAnyModifierKeyDown() && code >= '1' && code <= '6') { setTool(static_cast<ArrangeState::Tool>(code - '1')); return true; }
    if (k == juce::KeyPress('s', juce::ModifierKeys::shiftModifier, 0) || k == juce::KeyPress('S', juce::ModifierKeys::shiftModifier, 0)) {
        const int n = session.splitAll(session.engine.positionBeats(), false);
        message("Split " + juce::String(n) + " clip(s) on all tracks");
        return true;
    }
    if (k == juce::KeyPress('s', 0, 0)) {
        const double at = session.engine.positionBeats();
        int n = 0;
        if (!sel.empty()) {
            session.checkpoint("Split");
            std::sort(sel.begin(), sel.end(), [](const auto& a, const auto& b) { return a.first != b.first ? a.first < b.first : a.second > b.second; });
            for (const auto& [t, c] : sel) if (session.splitClip(t, c, at, false)) ++n;
        } else {
            n = session.splitAll(at, true);
        }
        arrangeState.selection.clear();
        arrangeState.selClip = -1;
        message(n > 0 ? "Split " + juce::String(n) + " clip(s) at the playhead" : juce::String("No clip under the playhead to split"));
        return true;
    }
    if (k == juce::KeyPress('m', 0, 0) && !sel.empty()) {
        session.checkpoint("Mute clips");
        for (const auto& [t, c] : sel)
            if (auto* cl = session.clipAt(t, c)) { Clip x = *cl; x.muted = !x.muted; session.project.tracks[static_cast<size_t>(t)].clips[static_cast<size_t>(c)] = std::make_shared<Clip>(x); }
        session.changed();
        return true;
    }
    if (k == juce::KeyPress('g', 0, 0) && !sel.empty()) {
        std::vector<int> idx;
        for (const auto& [t, c] : sel) if (t == sel.front().first) idx.push_back(c);
        juce::String err;
        if (!session.glueClips(sel.front().first, idx, err)) message(err);
        arrangeState.selection.clear();
        arrangeState.selClip = -1;
        return true;
    }
    if (k == juce::KeyPress('c', cmd, 0)) { copySelection(false); return true; }
    if (k == juce::KeyPress('x', cmd, 0)) { copySelection(true); return true; }
    if (k == juce::KeyPress('v', cmd, 0)) { pasteAt(session.engine.positionBeats()); return true; }
    if (k == juce::KeyPress('a', cmd, 0)) {
        arrangeState.selection.clear();
        for (int t = 0; t < static_cast<int>(session.project.tracks.size()); ++t)
            for (int c = 0; c < static_cast<int>(session.project.tracks[static_cast<size_t>(t)].clips.size()); ++c) arrangeState.selection.push_back({t, c});
        arrange.repaint();
        return true;
    }
    if (k == juce::KeyPress('d', cmd, 0) && !sel.empty()) {
        double a = 1e18, b = 0;
        for (const auto& [t, c] : sel) if (auto* cl = session.clipAt(t, c)) { a = std::min(a, cl->start); b = std::max(b, cl->end()); }
        session.checkpoint("Duplicate");
        arrangeState.selection.clear();
        for (const auto& [t, c] : sel)
            if (auto* cl = session.clipAt(t, c)) {
                Clip x = *cl;
                x.start += b - a;
                auto& clips = session.project.tracks[static_cast<size_t>(t)].clips;
                clips.push_back(std::make_shared<Clip>(x));
                arrangeState.selection.push_back({t, static_cast<int>(clips.size()) - 1});
            }
        session.changed();
        return true;
    }
    if ((k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey) && !sel.empty()) {
        session.checkpoint("Delete clips");
        std::sort(sel.begin(), sel.end(), [](const auto& a, const auto& b) { return a.first != b.first ? a.first < b.first : a.second > b.second; });
        for (const auto& [t, c] : sel)
            if (auto* tr = session.track(t); tr && c < static_cast<int>(tr->clips.size())) { tr->clips.erase(tr->clips.begin() + c); tr->runtime->needAllOff = true; }
        arrangeState.selection.clear();
        arrangeState.selClip = -1;
        session.changed();
        return true;
    }
    if ((code == juce::KeyPress::leftKey || code == juce::KeyPress::rightKey) && !sel.empty()) {
        const double step = arrangeState.snapOn ? arrangeState.snap : 0.25;
        nudge(code == juce::KeyPress::leftKey ? -step : step);
        return true;
    }
    return false;
}

// ------------------------------------------------------------------- strips & windows

std::unique_ptr<ChannelStrip> MainComponent::makeStrip(int ti) {
    if (!session.track(ti)) return nullptr;
    return std::make_unique<ChannelStrip>(session, ti, StripActions{[this](int t) { chooseInstrument(t); }, [this](int t, int sl) { insertClicked(t, sl); }});
}

void MainComponent::refreshStrips(bool force) {
    const int sel = arrangeState.selTrack;
    if (!force && sel == stripTrack && stripTrackCount == session.project.tracks.size()) return;
    stripTrack = sel;
    stripTrackCount = session.project.tracks.size();
    inspectorStrip = showInspector && page == 0 ? makeStrip(sel) : nullptr;
    if (inspectorStrip) addAndMakeVisible(*inspectorStrip);
    rollStrip = rollOpen && page == 0 ? makeStrip(pianoRoll.track()) : nullptr;
    if (rollStrip) addAndMakeVisible(*rollStrip);
    genStrip = page == 2 && !generatorPopped ? makeStrip(generatorTrack) : nullptr;
    if (genStrip) generatorPage.addAndMakeVisible(*genStrip);
    resized();
}

void MainComponent::popOutMixer() {
    if (mixerWindow) { mixerWindow->toFront(true); return; }
    auto* m = new MixerPanel(session);
    m->opaque = true;
    m->chooseInstrument = [this](int t) { chooseInstrument(t); };
    m->insertClicked = [this](int t, int s) { insertClicked(t, s); };
    mixerWindow = std::make_unique<ToolWindow>("Metalidim - Mixer", m, [this] { mixerWindow.reset(); }, 1400, 820);
    if (page == 1) showPage(0);
}

void MainComponent::popOutNoteEditor() {
    const int ti = pianoRoll.track(), ci = pianoRoll.clipIndex();
    if (!session.clipAt(ti, ci)) return;
    auto roll = std::make_unique<PianoRoll>(session);
    roll->setExpandable(false);
    auto* rp = roll.get();
    auto* content = new EditorWithStrip(std::move(roll), makeStrip(ti), false);
    rollWindow = std::make_unique<ToolWindow>("Metalidim - " + session.track(ti)->name + " notes", content, [this] { rollWindow.reset(); }, 1500, 860);
    rp->onClose = [this] { juce::MessageManager::callAsync([this] { rollWindow.reset(); }); };
    rp->setClip(ti, ci);
    // The docked editor closes; the window takes over.
    rollOpen = false;
    pianoRoll.setVisible(false);
    refreshStrips(true);
}

void MainComponent::popOutGenerator() {
    const int ti = generatorTrack >= 0 ? generatorTrack : arrangeState.selTrack;
    auto* t = session.track(ti);
    if (!t || !t->generator) { message("Select a drum generator track"); return; }
    generatorViewport.setViewedComponent(nullptr, false);
    generatorEditor.reset();
    generatorWindow.reset();
    std::unique_ptr<juce::Component> ed(t->generator->createEditor());
    auto* content = new EditorWithStrip(std::move(ed), makeStrip(ti), true);
    generatorTrack = ti;
    generatorPopped = true;
    generatorWindow = std::make_unique<ToolWindow>("Metalidim - " + t->name + " drum generator", content, [this] {
        generatorWindow.reset();
        generatorPopped = false;
        if (page == 2) openGenerator(generatorTrack);
    }, 1580, 900);
    generatorHint.setVisible(false);
    genBackBtn.setVisible(true);
    refreshStrips(true);
}

void MainComponent::showTuner() {
    if (tunerWindow) { tunerWindow->toFront(true); return; }
    tunerWindow = std::make_unique<ToolWindow>("Tuner", new TunerComponent(session, &devices), [this] { tunerWindow.reset(); }, 760, 400);
}

void MainComponent::showMetronome() {
    if (metronomeWindow) { metronomeWindow->toFront(true); return; }
    metronomeWindow = std::make_unique<ToolWindow>("Metronome", new MetronomeComponent(session), [this] { metronomeWindow.reset(); updateTransport(); }, 640, 470);
}

void MainComponent::popOutForTest(int which) {
    if (which == 0) popOutMixer();
    else if (which == 1) popOutNoteEditor();
    else if (which == 2) popOutGenerator();
    else if (which == 3) showTuner();
    else showMetronome();
}

juce::Component* MainComponent::toolWindowContent(int which) {
    ToolWindow* w = which == 0 ? mixerWindow.get() : which == 1 ? rollWindow.get() : which == 2 ? generatorWindow.get() : which == 3 ? tunerWindow.get() : metronomeWindow.get();
    return w ? w->getContentComponent() : nullptr;
}

}  // namespace daw
