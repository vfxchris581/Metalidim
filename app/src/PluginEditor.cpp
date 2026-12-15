#include "PluginEditor.h"

#include "BinaryData.h"
#include "KitEditor.h"
#include "MapMenu.h"
#include "MappingEditor.h"
#include "metalidim/Analysis.h"
#include "metalidim/Midi.h"

using namespace mdm;

MetalidimEditor::MetalidimEditor(MetalidimProcessor& p)
    : AudioProcessorEditor(p), proc(p), controls(p.state), timeline(p.state), grid(p.state), inspector(p.state), exportBar(p.state), mixerView(p) {
    background = juce::ImageCache::getFromMemory(MetalidimArt::background_jpg, MetalidimArt::background_jpgSize);
    setLookAndFeel(&sharedLnf->lnf);
    for (juce::Component* c : std::initializer_list<juce::Component*>{&controls, &timeline, &grid, &inspector, &exportBar, &projectBtn, &playBtn,
                                                                     &stopBtn, &undoBtn, &redoBtn, &mapBtn, &loopBtn, &hostBtn, &kitBtn,
                                                                     &midiBtn, &mapBox, &kitVolume, &hostInfo, &titleLabel, &kitBox, &kitEditBtn, &mapLabel, &mixerBtn})
        addAndMakeVisible(c);
    titleLabel.setText("METALIDIM", juce::dontSendNotification);
    titleLabel.setFont(juce::FontOptions(20.0f, juce::Font::bold));
    titleLabel.setColour(juce::Label::textColourId, theme::accent);
    hostInfo.setFont(juce::FontOptions(12.0f));
    hostInfo.setColour(juce::Label::textColourId, theme::textDim);
    hostInfo.setJustificationType(juce::Justification::centredRight);

    playBtn.setColour(juce::TextButton::buttonColourId, theme::accentDark);
    playBtn.onClick = [this] {
        Tick from = 0;
        if (proc.loopSelection.load() && proc.state.hasSection()) from = proc.state.song.sectionStart(static_cast<size_t>(proc.state.selectedSection));
        proc.play(from);
    };
    stopBtn.onClick = [this] { proc.stop(); };
    undoBtn.onClick = [this] { proc.state.undo.undo(); };
    redoBtn.onClick = [this] { proc.state.undo.redo(); };
    projectBtn.onClick = [this] { showProjectMenu(); };
    mapBtn.onClick = [this] { openMappingEditor(); };
    loopBtn.setToggleState(proc.loopSelection.load(), juce::dontSendNotification);
    loopBtn.onClick = [this] { proc.loopSelection = loopBtn.getToggleState(); };
    hostBtn.setToggleState(proc.followHost.load(), juce::dontSendNotification);
    hostBtn.onClick = [this] { proc.followHost = hostBtn.getToggleState(); proc.syncTempoFromHost = hostBtn.getToggleState(); };
    hostBtn.setTooltip("Play the part in sync with the DAW transport and follow its tempo and time signature");
    hostBtn.setVisible(!proc.isStandalone());
    kitBtn.setToggleState(proc.previewKit.load(), juce::dontSendNotification);
    kitBtn.onClick = [this] { proc.previewKit = kitBtn.getToggleState(); };
    kitBtn.setButtonText("Sound");
    kitBtn.setTooltip("Play drums through Metalidim's audio output (built-in kit or your sample kit). Use MIDI out to drive a drum library.");
    kitBox.setTooltip("Which drums Metalidim plays: the built-in kit or one of your sample kits");
    kitBox.onChange = [this] {
        const int id = kitBox.getSelectedId();
        if (id == 1) { proc.useSampleKit = false; }
        else if (id == 2) { proc.useSampleKit = proc.hasSampleKit(); }
        else if (id >= 100 && id - 100 < kitFiles.size()) {
            juce::String err;
            if (!KitEditor::openKitFile(proc, kitFiles[id - 100], err))
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Open kit", err);
        } else if (id == 3) {
            chooser = std::make_unique<juce::FileChooser>("Choose a folder of drum samples", juce::File());
            chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [this](const juce::FileChooser& fc) {
                if (fc.getResult() == juce::File()) { refreshKitBox(); return; }
                juce::String rep;
                const bool ok = KitEditor::importFolder(proc, fc.getResult(), rep);
                juce::AlertWindow::showMessageBoxAsync(ok ? juce::MessageBoxIconType::InfoIcon : juce::MessageBoxIconType::WarningIcon,
                                                       "Import samples", rep + (ok ? "\n\nOpen Kit... to adjust, test and save the kit." : ""));
                refreshKitBox();
            });
            return;
        } else if (id == 4) {
            openKitEditor();
        }
        refreshKitBox();
    };
    kitEditBtn.setTooltip("Sample kit editor: assign samples, velocity layers, gain/pan/tune/decay");
    kitEditBtn.onClick = [this] { openKitEditor(); };
    addChildComponent(mixerView);
    mixerBtn.setClickingTogglesState(true);
    mixerBtn.setTooltip("Mixing console for the preview kit: EQ, gate, compressor, room, pan and faders per drum");
    mixerBtn.onClick = [this] {
        mixerView.syncFromParams();
        mixerView.setVisible(mixerBtn.getToggleState());
        if (mixerView.isVisible()) mixerView.toFront(false);
    };
    proc.onKitLoaded = [this] { refreshKitBox(); };
    mapLabel.setColour(juce::Label::textColourId, theme::textDim);
    mapLabel.setFont(juce::FontOptions(12.0f));
    midiBtn.setToggleState(proc.midiOut.load(), juce::dontSendNotification);
    midiBtn.onClick = [this] { proc.midiOut = midiBtn.getToggleState(); };
    kitVolume.setSliderStyle(juce::Slider::LinearHorizontal);
    kitVolume.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    kitVolume.setTooltip("Preview kit volume");
    kitVolumeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc.params, "previewVolume", kitVolume);
    mapBox.onChange = [this] {
        const int i = mapBox.getSelectedId() - 1;
        if (i >= 0 && i < static_cast<int>(maps.size()) && maps[static_cast<size_t>(i)].id != proc.state.map.id) proc.state.setMap(maps[static_cast<size_t>(i)]);
    };
    grid.onAudition = [this](int art, int vel) { proc.audition(static_cast<Articulation>(art), vel); };
    timeline.onSeek = [this](Tick t) { proc.play(t); };

    refreshMapBox();
    refreshKitBox();
    proc.state.addChangeListener(this);
    setResizable(true, true);
    setResizeLimits(1100, 680, 3000, 2000);
    setSize(1440, 860);
    startTimerHz(30);
}

MetalidimEditor::~MetalidimEditor() {
    proc.onKitLoaded = nullptr;
    proc.state.removeChangeListener(this);
    if (mapWindow) delete mapWindow.getComponent();
    if (kitWindow) delete kitWindow.getComponent();
    setLookAndFeel(nullptr);
}

void MetalidimEditor::refreshMapBox() {
    // Rebuild only when the map or the set of user maps changed (this runs on every state change).
    const auto userCount = proc.state.mapsDir().getNumberOfChildFiles(juce::File::findFiles, "*.mdmap");
    const auto key = proc.state.map.id + "|" + proc.state.map.name + "|" + std::to_string(userCount);
    if (key == mapBoxKey) return;
    mapBoxKey = key;
    maps = proc.state.availableMaps();
    bool found = false;
    for (const auto& m : maps) if (m.id == proc.state.map.id) found = true;
    if (!found) maps.push_back(proc.state.map);  // a map that came with the project
    fillMapCombo(mapBox, maps, proc.state.map.id);
    mapBox.setTooltip(juce::String(proc.state.map.name) + " - MIDI notes for your drum library (MIDI out, drag and export)");
}

void MetalidimEditor::refreshKitBox() {
    kitFiles = KitEditor::userKits();
    kitBox.clear(juce::dontSendNotification);
    kitBox.addItem("Built-in kit", 1);
    if (proc.hasSampleKit()) kitBox.addItem("Sample kit: " + juce::String(proc.sampleKitDef().name), 2);
    if (!kitFiles.isEmpty()) {
        kitBox.addSeparator();
        kitBox.addSectionHeading("My kits");
        for (int i = 0; i < kitFiles.size(); ++i) kitBox.addItem(kitFiles[i].getFileNameWithoutExtension(), 100 + i);
    }
    kitBox.addSeparator();
    kitBox.addItem("Import sample folder...", 3);
    kitBox.addItem("Open kit editor...", 4);
    kitBox.setSelectedId(proc.useSampleKit.load() && proc.hasSampleKit() ? 2 : 1, juce::dontSendNotification);
    kitBox.setTooltip(proc.sampleKitStatus());
}

void MetalidimEditor::openKitEditor() {
    if (kitWindow) { kitWindow->toFront(true); return; }
    juce::DialogWindow::LaunchOptions o;
    o.dialogTitle = "Sample Kit";
    o.content.setOwned(new KitEditor(proc));
    o.componentToCentreAround = this;
    o.dialogBackgroundColour = theme::panel;
    o.escapeKeyTriggersCloseButton = true;
    o.useNativeTitleBar = true;
    o.resizable = true;
    kitWindow = o.launchAsync();
}

void MetalidimEditor::changeListenerCallback(juce::ChangeBroadcaster*) {
    refreshMapBox();
    undoBtn.setEnabled(proc.state.undo.canUndo());
    redoBtn.setEnabled(proc.state.undo.canRedo());
    if (mixerView.isVisible()) mixerView.syncFromParams();
    repaint(0, 0, getWidth(), 44);
}

void MetalidimEditor::timerCallback() {
    const Tick t = proc.playheadTick.load();
    const bool playing = proc.internalPlaying.load() || (proc.hostPlaying.load() && proc.followHost.load() && !proc.isStandalone());
    timeline.setPlayhead(playing ? t : -1);
    grid.setPlayhead(playing ? t : -1);
    playBtn.setToggleState(proc.internalPlaying.load(), juce::dontSendNotification);
    juce::String info;
    const auto& s = proc.state.song;
    info << juce::String(s.settings.bpm, 1) << " BPM  " << s.settings.timeSig.num << "/" << s.settings.timeSig.den;
    if (!proc.isStandalone()) {
        const double hb = proc.hostBpm.load();
        info << (hb > 0 ? "   DAW: " + juce::String(hb, 1) + " BPM " + juce::String(proc.hostNum.load()) + "/" + juce::String(proc.hostDen.load())
                        : juce::String("   DAW: no tempo"));
        if (proc.hostPlaying.load()) info << juce::String::fromUTF8("  \xe2\x96\xb6");
    }
    if (!s.sections.empty()) {
        const int secs = static_cast<int>(s.durationSeconds());
        info << "   " << secs / 60 << ":" << juce::String(secs % 60).paddedLeft('0', 2);
    }
    hostInfo.setText(info, juce::dontSendNotification);
}

void MetalidimEditor::paint(juce::Graphics& g) {
    g.fillAll(theme::bg);
    if (background.isValid()) {
        // Artwork fitted to the window height and centred (over the drum grid), darkened for legibility.
        const auto area = getLocalBounds().toFloat();
        const float side = area.getHeight();
        const juce::Rectangle<float> art((area.getWidth() - side) * 0.5f, 0.0f, side, side);
        g.setOpacity(1.0f);
        g.drawImage(background, art, juce::RectanglePlacement::stretchToFit);
        // Fade the square edges into the window colour.
        const float fade = side * 0.12f;
        g.setGradientFill(juce::ColourGradient(theme::bg, art.getX(), 0, theme::bg.withAlpha(0.0f), art.getX() + fade, 0, false));
        g.fillRect(art.withWidth(fade));
        g.setGradientFill(juce::ColourGradient(theme::bg.withAlpha(0.0f), art.getRight() - fade, 0, theme::bg, art.getRight(), 0, false));
        g.fillRect(art.withLeft(art.getRight() - fade));
        g.setColour(juce::Colours::black.withAlpha(0.40f));
        g.fillAll();
    }
    g.setColour(theme::panel.darker(0.2f).withAlpha(0.88f));
    g.fillRect(0, 0, getWidth(), 44);
    g.setColour(theme::outline);
    g.fillRect(0, 44, getWidth(), 1);
    g.setColour(theme::glassPanel);
    g.fillRect(0, getHeight() - 42, 330, 42);
    g.setColour(theme::outline);
    g.fillRect(0, getHeight() - 42, 330, 1);
    auto& st = proc.state;
    juce::String t = st.projectFile.existsAsFile() ? st.projectFile.getFileNameWithoutExtension() : juce::String(st.song.title);
    if (st.dirty) t << " *";
    g.setColour(theme::textDim);
    g.setFont(juce::FontOptions(12.0f));
    g.drawText(t, 146, 0, 145, 44, juce::Justification::centredLeft, true);
}

void MetalidimEditor::resized() {
    auto r = getLocalBounds();
    auto top = r.removeFromTop(44).reduced(10, 8);
    titleLabel.setBounds(top.removeFromLeft(130));
    top.removeFromLeft(150);
    auto place = [&](juce::Component& c, int w) { c.setBounds(top.removeFromLeft(w)); top.removeFromLeft(6); };
    place(projectBtn, 74);
    place(undoBtn, 52);
    place(redoBtn, 52);
    top.removeFromLeft(10);
    place(playBtn, 56);
    place(stopBtn, 56);
    place(loopBtn, 96);
    if (hostBtn.isVisible()) place(hostBtn, 100);
    place(kitBtn, 72);
    place(kitBox, 140);
    place(kitEditBtn, 50);
    place(kitVolume, 60);
    place(midiBtn, 76);
    place(mixerBtn, 62);
    hostInfo.setBounds(top);

    // Bottom bar: MIDI map (affects MIDI out, drag and export) + export controls.
    auto bottom = r.removeFromBottom(42);
    auto mapArea = bottom.removeFromLeft(330).reduced(8, 7);
    mapLabel.setBounds(mapArea.removeFromLeft(62));
    mapBtn.setBounds(mapArea.removeFromRight(74));
    mapArea.removeFromRight(6);
    mapBox.setBounds(mapArea);
    exportBar.setBounds(bottom);
    controls.setBounds(r.removeFromLeft(300));
    inspector.setBounds(r.removeFromRight(290));
    timeline.setBounds(r.removeFromTop(96));
    grid.setBounds(r);
    mixerView.setBounds(r.withRight(inspector.getRight()));
}

bool MetalidimEditor::keyPressed(const juce::KeyPress& k) {
    if (k == juce::KeyPress::spaceKey) {
        if (proc.internalPlaying.load()) proc.stop();
        else playBtn.onClick();
        return true;
    }
    if (k.getModifiers().isCommandDown() && k.getKeyCode() == 'S') {
        if (proc.state.projectFile.existsAsFile()) proc.state.saveProject(proc.state.projectFile);
        else showProjectMenu();
        return true;
    }
    return false;
}

void MetalidimEditor::showProjectMenu() {
    juce::PopupMenu m;
    auto& st = proc.state;
    m.addItem("New Project", [this] { proc.stop(); proc.state.newProject(); });
    m.addItem("Open Project...", [this] {
        chooser = std::make_unique<juce::FileChooser>("Open Metalidim project", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), "*.mdm");
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this](const juce::FileChooser& fc) {
            if (fc.getResult() == juce::File()) return;
            proc.stop();
            if (!proc.state.loadProject(fc.getResult()))
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Open project", proc.state.lastError);
        });
    });
    m.addItem("Save Project", st.projectFile.existsAsFile(), false, [this] { proc.state.saveProject(proc.state.projectFile); });
    m.addItem("Save Project As...", [this] {
        chooser = std::make_unique<juce::FileChooser>("Save Metalidim project",
                                                      juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile(juce::String(proc.state.song.title) + ".mdm"), "*.mdm");
        chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [this](const juce::FileChooser& fc) {
            if (fc.getResult() == juce::File()) return;
            if (!proc.state.saveProject(fc.getResult().withFileExtension("mdm")))
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Save project", proc.state.lastError);
        });
    });
    m.addSeparator();
    m.addItem("Import MIDI into selected section...", st.hasSection(), false, [this] {
        chooser = std::make_unique<juce::FileChooser>("Import MIDI drums (uses the current drum map)", juce::File(), "*.mid;*.midi");
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this](const juce::FileChooser& fc) {
            if (fc.getResult() == juce::File()) return;
            try {
                auto info = readMidi(readFileBytes(fc.getResult().getFullPathName().toStdString()));
                auto hits = hitsFromMidi(info, proc.state.map);
                const int i = proc.state.selectedSection;
                proc.state.perform("Import MIDI", [i, hits](Song& s) {
                    auto& sec = s.sections[static_cast<size_t>(i)];
                    const Tick len = s.sectionLength(static_cast<size_t>(i));
                    sec.hits.clear();
                    for (auto h : hits) if (h.gridTick < len) sec.hits.push_back(h);
                    assignDefaultLimbs(sec.hits, s.settings.leadRightFoot);
                    sortHits(sec.hits);
                });
            } catch (const std::exception& e) {
                juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Import MIDI", e.what());
            }
        });
    });
    m.addItem("Check playability of selected section", st.hasSection(), false, [this] {
        const auto& s = proc.state.song;
        const size_t i = static_cast<size_t>(proc.state.selectedSection);
        auto a = analyzeHits(s.sections[i].hits, s.bpmOf(i), s.settings.skill, s.settings.kit);
        juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::InfoIcon, "Performance analysis", juce::String(a.text()));
    });
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&projectBtn));
}

void MetalidimEditor::openMappingEditor() {
    if (mapWindow) { mapWindow->toFront(true); return; }
    juce::DialogWindow::LaunchOptions o;
    o.dialogTitle = "Drum Mapping";
    o.content.setOwned(new MappingEditor(proc.state, [this](Articulation a, int v) { proc.audition(a, v); }));
    o.componentToCentreAround = this;
    o.dialogBackgroundColour = theme::panel;
    o.escapeKeyTriggersCloseButton = true;
    o.useNativeTitleBar = true;
    o.resizable = true;
    mapWindow = o.launchAsync();
}
