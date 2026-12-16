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
    kWinMixer = 80, kWinNotes, kWinGenerator, kWinTuner, kWinMetronome, kInspector, kPrint,
    kRecentBase = 100, kMidiOutBase = 200
};

// Menu commands that are the same as a key command (labels show the Studio One shortcut).
struct KeyCommand { int id; const char* label; juce::KeyPress key; };
const std::vector<KeyCommand>& editCommands() {
    using KP = juce::KeyPress;
    const auto cmd = juce::ModifierKeys::commandModifier, shift = juce::ModifierKeys::shiftModifier, alt = juce::ModifierKeys::altModifier;
    static const std::vector<KeyCommand> list = {
        {300, "Cut\tCtrl+X", KP('x', cmd, 0)},
        {301, "Copy\tCtrl+C", KP('c', cmd, 0)},
        {302, "Paste\tCtrl+V", KP('v', cmd, 0)},
        {303, "Paste at Original Position\tCtrl+Shift+V", KP('v', cmd | shift, 0)},
        {304, "Duplicate\tD", KP('d')},
        {305, "Delete\tDel", KP(KP::deleteKey)},
        {0, nullptr, {}},
        {306, "Select All\tCtrl+A", KP('a', cmd, 0)},
        {307, "Deselect All\tCtrl+D", KP('d', cmd, 0)},
        {308, "Invert Selection\tCtrl+I", KP('i', cmd, 0)},
        {309, "Select All in the Loop\tAlt+L", KP('l', alt, 0)},
        {0, nullptr, {}},
        {310, "Split at Cursor\tAlt+X", KP('x', alt, 0)},
        {311, "Split Range\tCtrl+Alt+X", KP('x', cmd | alt, 0)},
        {312, "Split Loop\tCtrl+Shift+X", KP('x', cmd | shift, 0)},
        {313, "Delete Time\tCtrl+Alt+D", KP('d', cmd | alt, 0)},
        {314, "Merge Events\tG", KP('g')},
        {315, "Toggle Mute\tShift+M", KP('m', shift, 0)},
        {316, "Quantize\tQ", KP('q')},
        {317, "Quantize 50%\tAlt+Q", KP('q', alt, 0)},
        {318, "Move to Cursor\tCtrl+L", KP('l', cmd, 0)},
        {319, "Nudge Back\tAlt+Left", KP(KP::leftKey, alt, 0)},
        {320, "Nudge Forward\tAlt+Right", KP(KP::rightKey, alt, 0)},
        {321, "Nudge Bar Back\tCtrl+Alt+Left", KP(KP::leftKey, cmd | alt, 0)},
        {322, "Nudge Bar Forward\tCtrl+Alt+Right", KP(KP::rightKey, cmd | alt, 0)},
    };
    return list;
}
const std::vector<KeyCommand>& viewCommands() {
    using KP = juce::KeyPress;
    const auto cmd = juce::ModifierKeys::commandModifier, shift = juce::ModifierKeys::shiftModifier, alt = juce::ModifierKeys::altModifier;
    static const std::vector<KeyCommand> list = {
        {330, "Editor\tF2", KP(KP::F2Key)},
        {331, "Console\tF3", KP(KP::F3Key)},
        {332, "Inspector\tF4", KP(KP::F4Key)},
        {333, "Detached Editor\tCtrl+F2", KP(KP::F2Key, cmd, 0)},
        {334, "Detached Console\tCtrl+F3", KP(KP::F3Key, cmd, 0)},
        {335, "Instrument Editor\tF11", KP(KP::F11Key)},
        {0, nullptr, {}},
        {336, "Zoom In\tE", KP('e')},
        {337, "Zoom Out\tW", KP('w')},
        {338, "Zoom In Vertical\tShift+E", KP('e', shift, 0)},
        {339, "Zoom Out Vertical\tShift+W", KP('w', shift, 0)},
        {340, "Zoom Full\tAlt+Z", KP('z', alt, 0)},
        {341, "Zoom to Loop\tShift+L", KP('l', shift, 0)},
        {342, "Zoom to Selection\tShift+S", KP('s', shift, 0)},
        {343, "Autoscroll\tF", KP('f')},
        {344, "Snap\tN", KP('n')},
    };
    return list;
}
const std::vector<KeyCommand>& transportCommands() {
    using KP = juce::KeyPress;
    static const std::vector<KeyCommand> list = {
        {350, "Start / Stop\tSpace", KP(KP::spaceKey)},
        {351, "Start\tEnter", KP(KP::returnKey)},
        {352, "Stop\tNum 0", KP(KP::numberPad0)},
        {353, "Record\tNum *", KP(KP::numberPadMultiply)},
        {354, "Return to Zero\t,", KP(',')},
        {355, "Loop Active\t/", KP('/')},
        {356, "Loop Selection\tP", KP('p')},
        {357, "Locate Selection\tL", KP('l')},
        {358, "Metronome Click\tC", KP('c')},
    };
    return list;
}
const std::vector<KeyCommand>& trackCommands() {
    using KP = juce::KeyPress;
    const auto shift = juce::ModifierKeys::shiftModifier;
    static const std::vector<KeyCommand> list = {
        {360, "Add Track...\tT", KP('t')},
        {361, "Remove Track\tShift+T", KP('t', shift, 0)},
        {362, "Mute Track\tM", KP('m')},
        {363, "Solo Track\tS", KP('s')},
        {364, "Record Enable Track\tR", KP('r')},
        {365, "Monitor Track\tU", KP('u')},
    };
    return list;
}
// "Label\tShortcut" -> a menu item that shows the shortcut on the right.
void addKeyItem(juce::PopupMenu& m, int id, const juce::String& text, bool enabled = true, bool ticked = false) {
    juce::PopupMenu::Item item(text.upToFirstOccurrenceOf("\t", false, false));
    item.itemID = id;
    item.isEnabled = enabled;
    item.isTicked = ticked;
    item.shortcutKeyDescription = text.fromFirstOccurrenceOf("\t", false, false);
    m.addItem(item);
}
void addCommands(juce::PopupMenu& m, const std::vector<KeyCommand>& list) {
    for (const auto& c : list) {
        if (c.label == nullptr) { m.addSeparator(); continue; }
        addKeyItem(m, c.id, c.label);
    }
}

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

// Studio One style tool button with an icon.
class ToolButton : public juce::Button {
public:
    explicit ToolButton(int t) : juce::Button(ArrangeState::toolName(static_cast<ArrangeState::Tool>(t))), tool(t) {}
    void paintButton(juce::Graphics& g, bool over, bool down) override {
        auto r = getLocalBounds().toFloat().reduced(1.5f);
        const bool on = getToggleState();
        g.setColour(on ? theme::accent : (over ? theme::panelLight : theme::panel));
        g.fillRoundedRectangle(r, 4);
        g.setColour(theme::outline);
        g.drawRoundedRectangle(r, 4, 1);
        auto ic = r.reduced(r.getWidth() * 0.24f, r.getHeight() * 0.22f);
        g.setColour(!isEnabled() ? theme::textDim.withAlpha(0.4f) : (on || down ? juce::Colours::white : theme::text));
        juce::Path p;
        const float x = ic.getX(), y = ic.getY(), w = ic.getWidth(), h = ic.getHeight();
        switch (tool) {
            case 0:  // Arrow
                p.startNewSubPath(x + w * 0.2f, y);
                p.lineTo(x + w * 0.2f, y + h * 0.85f);
                p.lineTo(x + w * 0.42f, y + h * 0.65f);
                p.lineTo(x + w * 0.58f, y + h);
                p.lineTo(x + w * 0.7f, y + h * 0.94f);
                p.lineTo(x + w * 0.55f, y + h * 0.6f);
                p.lineTo(x + w * 0.85f, y + h * 0.6f);
                p.closeSubPath();
                g.fillPath(p);
                break;
            case 1:  // Range: I-beam with selection box
                g.drawRect(ic.reduced(0, h * 0.2f), 1.2f);
                g.fillRect(x + w * 0.45f, y, 1.6f, h);
                g.fillRect(x + w * 0.3f, y, w * 0.33f, 1.6f);
                g.fillRect(x + w * 0.3f, y + h - 1.6f, w * 0.33f, 1.6f);
                break;
            case 2:  // Split: knife line through an event
                g.drawRect(ic.reduced(0, h * 0.25f), 1.2f);
                g.drawLine(x + w * 0.62f, y, x + w * 0.38f, y + h, 2.0f);
                break;
            case 3:  // Eraser
                p.addRoundedRectangle(x, y + h * 0.3f, w, h * 0.42f, 2.0f);
                p.applyTransform(juce::AffineTransform::rotation(-0.6f, ic.getCentreX(), ic.getCentreY()));
                g.fillPath(p);
                break;
            case 4:  // Paint: pencil
                p.startNewSubPath(x + w * 0.1f, y + h);
                p.lineTo(x + w * 0.18f, y + h * 0.7f);
                p.lineTo(x + w * 0.8f, y + h * 0.08f);
                p.lineTo(x + w, y + h * 0.28f);
                p.lineTo(x + w * 0.4f, y + h * 0.9f);
                p.closeSubPath();
                g.fillPath(p);
                break;
            case 5:  // Mute: X
                g.drawLine(x + w * 0.15f, y + h * 0.15f, x + w * 0.85f, y + h * 0.85f, 2.2f);
                g.drawLine(x + w * 0.85f, y + h * 0.15f, x + w * 0.15f, y + h * 0.85f, 2.2f);
                break;
            case 6:  // Bend: curve with a marker
                p.startNewSubPath(x, y + h * 0.8f);
                p.cubicTo(x + w * 0.35f, y + h * 0.8f, x + w * 0.45f, y + h * 0.2f, x + w, y + h * 0.2f);
                g.strokePath(p, juce::PathStrokeType(1.8f));
                g.fillRect(x + w * 0.45f, y, 1.6f, h);
                break;
            default: {  // Listen: speaker
                p.addRectangle(x, y + h * 0.35f, w * 0.22f, h * 0.3f);
                p.startNewSubPath(x + w * 0.22f, y + h * 0.35f);
                p.lineTo(x + w * 0.5f, y + h * 0.1f);
                p.lineTo(x + w * 0.5f, y + h * 0.9f);
                p.lineTo(x + w * 0.22f, y + h * 0.65f);
                p.closeSubPath();
                g.fillPath(p);
                juce::Path wv;
                wv.addCentredArc(x + w * 0.5f, y + h * 0.5f, w * 0.3f, h * 0.3f, 0, 0.6f, 2.5f, true);
                wv.addCentredArc(x + w * 0.5f, y + h * 0.5f, w * 0.48f, h * 0.48f, 0, 0.6f, 2.5f, true);
                g.strokePath(wv, juce::PathStrokeType(1.4f));
                break;
            }
        }
    }
    int tool;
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
    homeBtn.setTooltip("Return to zero  (,)");
    homeBtn.onClick = [this] { session.engine.locate(0); };
    playBtn.setTooltip("Start / stop  (Space)   Start  (Enter)");
    playBtn.onClick = [this] { if (session.engine.isPlaying()) session.engine.stop(); else session.play(); };
    stopBtn.setTooltip("Stop  (Num 0); press again to return to zero");
    stopBtn.onClick = [this] { session.stop(); };
    recBtn.setTooltip("Record  (Num *)");
    recBtn.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xffff2a2a));
    recBtn.onClick = [this] {
        juce::String err;
        if (!session.toggleRecord(err)) message(err);
    };
    loopBtn.setClickingTogglesState(true);
    loopBtn.setTooltip("Loop active  (/ or Num /). Set the loop by dragging in the lower half of the ruler, or P to loop the selection");
    loopBtn.onClick = [this] { session.project.loop = loopBtn.getToggleState(); session.changed(); };
    clickBtn.setClickingTogglesState(true);
    clickBtn.setTooltip("Metronome click  (C)");
    clickBtn.onClick = [this] { session.project.metronome = clickBtn.getToggleState(); session.changed(); };
    rewindBtn.setButtonText(juce::String::fromUTF8("\xe2\x8f\xaa"));
    rewindBtn.setTooltip("Rewind one bar");
    rewindBtn.onClick = [this] { session.engine.locate(std::max(0.0, session.engine.positionBeats() - session.project.beatsPerBar())); };
    ffwdBtn.setButtonText(juce::String::fromUTF8("\xe2\x8f\xa9"));
    ffwdBtn.setTooltip("Forward one bar");
    ffwdBtn.onClick = [this] { session.engine.locate(session.engine.positionBeats() + session.project.beatsPerBar()); };
    precountBtn.setClickingTogglesState(true);
    precountBtn.setTooltip("Precount: one bar of count-in before recording (set bars and options with the arrow next to the click)");
    precountBtn.onClick = [this] {
        session.project.click.countInBars = precountBtn.getToggleState() ? std::max(1, session.project.click.countInBars) : 0;
        if (precountBtn.getToggleState() && session.project.click.countInBars == 0) session.project.click.countInBars = 1;
        session.changed();
    };
    for (auto* b : {&homeBtn, &rewindBtn, &ffwdBtn, &playBtn, &stopBtn, &recBtn, &loopBtn, &clickBtn, &precountBtn}) addAndMakeVisible(*b);

    // Toolbar: tools (1-8), snap (N), grid, snap to events, autoscroll (F), inspector (F4).
    const char* toolTips[] = {"Arrow tool  (1)\nClick: select. Shift/Ctrl-click: add to selection. Drag: move (Shift: no snap, Alt: copy). Edges: resize. Top corners: fades. Top centre: event volume",
                              "Range tool  (2)\nDrag to select a time range across tracks. Delete: remove it. Ctrl+Alt+X: split it. P: loop it. Ctrl+C: copy it",
                              "Split tool  (3)\nClick an event to split it at the grid position. Alt-click: split every track",
                              "Eraser tool  (4)\nClick or drag across events to delete them",
                              "Paint tool  (5)\nDrag on an instrument or drum track to draw a part",
                              "Mute tool  (6)\nClick or drag across events to mute / unmute them",
                              "Bend tool  (7)\nAudio warping: not available yet",
                              "Listen tool  (8)\nHold the mouse on a track to hear it from that point"};
    for (int i = 0; i < 8; ++i) {
        toolBtns[i] = std::make_unique<ToolButton>(i);
        toolBtns[i]->setTooltip(toolTips[i]);
        toolBtns[i]->setWantsKeyboardFocus(false);
        toolBtns[i]->onClick = [this, i] { setTool(static_cast<ArrangeState::Tool>(i)); };
        addAndMakeVisible(*toolBtns[i]);
    }
    toolBtns[6]->setEnabled(false);
    snapBtn.setClickingTogglesState(true);
    snapBtn.setTooltip("Snap  (N). Hold Shift while dragging to move freely");
    snapBtn.onClick = [this] { arrangeState.snapOn = snapBtn.getToggleState(); arrange.repaint(); };
    gridBox.addItemList({"1/32", "1/16", "1/8", "1/4", "1/2", "Bar", "1/8T", "1/16T"}, 1);
    gridBox.setSelectedItemIndex(3, juce::dontSendNotification);
    gridBox.setTooltip("Quantize grid used by snap, the Split tool, the Paint tool and Q");
    gridBox.onChange = [this] { setGrid(gridBox.getSelectedItemIndex()); };
    snapEventsBtn.setClickingTogglesState(true);
    snapEventsBtn.setTooltip("Snap to events: catch the edges of events on all tracks, the cursor and the loop");
    snapEventsBtn.onClick = [this] { arrangeState.snapToClips = snapEventsBtn.getToggleState(); };
    autoscrollBtn.setClickingTogglesState(true);
    autoscrollBtn.setTooltip("Autoscroll  (F): follow the cursor while playing");
    autoscrollBtn.onClick = [this] { arrangeState.autoscroll = autoscrollBtn.getToggleState(); };
    inspectorBtn.setClickingTogglesState(true);
    inspectorBtn.setTooltip("Inspector  (F4): the selected track's instrument, inserts, pan and fader");
    inspectorBtn.onClick = [this] { toggleInspector(); };
    for (auto* b : std::initializer_list<juce::Component*>{&snapBtn, &gridBox, &snapEventsBtn, &autoscrollBtn, &inspectorBtn}) {
        b->setWantsKeyboardFocus(false);
        addAndMakeVisible(b);
    }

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
    const char* pages[] = {"Edit", "Mix", "Drums"};
    const char* pageTips[] = {"Editor  (F2): the selected part's notes. Ctrl+F2 opens it in its own window",
                              "Console  (F3): the mixer, docked at the bottom. Ctrl+F3 opens it in its own window",
                              "Drum generator: song structure, styles and drum grid of the selected drum track"};
    for (int i = 0; i < 3; ++i) {
        pageBtns[i].setButtonText(pages[i]);
        pageBtns[i].setTooltip(pageTips[i]);
        pageBtns[i].setWantsKeyboardFocus(false);
        addAndMakeVisible(pageBtns[i]);
    }
    pageBtns[0].onClick = [this] { toggleEditor(); };
    pageBtns[1].onClick = [this] { toggleConsole(); };
    pageBtns[2].onClick = [this] { showPage(page == 2 ? 0 : 2); };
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

    arrangeState.openClip = [this](int t, int c) { openClip(t, c); };
    arrangeState.openGenerator = [this](int t) { openGenerator(t); };
    arrangeState.chooseInstrument = [this](int t) { chooseInstrument(t); };
    arrangeState.trackMenu = [this](int t) { trackMenu(t); };
    arrangeState.repaintAll = [this] { arrange.refresh(); refreshStrips(false); };
    arrangeState.handleKey = [this](const juce::KeyPress& k) { return handleEditKey(k); };
    arrangeState.duplicate = [this] { handleEditKey(juce::KeyPress('d')); };
    arrangeState.paste = [this](double beat) { pasteAt(beat); };
    arrangeState.toolChanged = [this] { updateToolbar(); };
    addAndMakeVisible(arrange);
    mixer.chooseInstrument = [this](int t) { chooseInstrument(t); };
    mixer.insertClicked = [this](int t, int s) { insertClicked(t, s); };
    mixer.onPopOut = [this] { popOutMixer(); };
    addChildComponent(mixer);  // the console, docked at the bottom (F3)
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
    updateToolbar();
    for (auto* b : {&homeBtn, &rewindBtn, &ffwdBtn, &playBtn, &stopBtn, &recBtn, &loopBtn, &clickBtn, &precountBtn, &clickSetBtn, &tunerBtn, &audioBtn})
        b->setWantsKeyboardFocus(false);  // keys always reach the key commands (Space is never "click the last button")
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
    g.setColour(theme::panel.darker(0.2f).withAlpha(0.95f));
    g.fillRect(0, menuH, getWidth(), 44);  // toolbar
    g.setColour(theme::outline);
    g.fillRect(0, menuH + 44, getWidth(), 1);
    g.setColour(theme::panel.darker(0.3f).withAlpha(0.97f));
    g.fillRect(0, getHeight() - 58, getWidth(), 58);  // transport bar (bottom, as in Studio One)
    g.setColour(theme::outline);
    g.fillRect(0, getHeight() - 58, getWidth(), 1);
}

void MainComponent::resized() {
    auto r = getLocalBounds();
    if (menuBar.isVisible()) menuBar.setBounds(r.removeFromTop(24));
    // Toolbar (top): logo, tools, snap, view buttons.
    auto top = r.removeFromTop(44).reduced(8, 6);
    title.setBounds(top.removeFromLeft(118));
    for (int i = 0; i < 8; ++i) { toolBtns[i]->setBounds(top.removeFromLeft(34)); top.removeFromLeft(i == 7 ? 14 : 1); }
    snapBtn.setBounds(top.removeFromLeft(50));
    top.removeFromLeft(3);
    gridBox.setBounds(top.removeFromLeft(74));
    top.removeFromLeft(3);
    snapEventsBtn.setBounds(top.removeFromLeft(62));
    top.removeFromLeft(10);
    autoscrollBtn.setBounds(top.removeFromLeft(84));
    top.removeFromLeft(6);
    inspectorBtn.setBounds(top.removeFromLeft(78));
    audioBtn.setBounds(top.removeFromRight(72));
    top.removeFromRight(10);
    for (int i = 2; i >= 0; --i) { pageBtns[i].setBounds(top.removeFromRight(i == 2 ? 70 : 56)); top.removeFromRight(3); }
    top.removeFromRight(8);
    tunerBtn.setBounds(top.removeFromRight(58));
    r.removeFromTop(1);
    // Transport bar (bottom).
    auto tr = r.removeFromBottom(58).reduced(10, 9);
    auto left = tr.removeFromLeft(300);
    status.setBounds(left.removeFromBottom(16));
    deviceLabel.setBounds(left.removeFromTop(left.getHeight() / 2).withWidth(300));
    cpuLabel.setBounds(left.withWidth(300));
    deviceLabel.setJustificationType(juce::Justification::centredLeft);
    cpuLabel.setJustificationType(juce::Justification::centredLeft);
    auto right = tr.removeFromRight(420);
    auto placeR = [&](juce::Component& c, int w, int gap = 6) { c.setBounds(right.removeFromLeft(w)); right.removeFromLeft(gap); };
    placeR(loopBtn, 50);
    placeR(clickBtn, 50, 0);
    placeR(clickSetBtn, 20, 6);
    placeR(precountBtn, 72, 12);
    placeR(tempoLabel, 34, 0);
    placeR(tempo, 104);
    placeR(sigBox, 62, 0);
    auto centre = tr.withSizeKeepingCentre(std::min(tr.getWidth(), 560), tr.getHeight());
    positionLabel.setBounds(centre.removeFromLeft(196));
    centre.removeFromLeft(10);
    for (auto* b : {&homeBtn, &rewindBtn, &ffwdBtn}) { b->setBounds(centre.removeFromLeft(38)); centre.removeFromLeft(3); }
    centre.removeFromLeft(6);
    stopBtn.setBounds(centre.removeFromLeft(56));
    centre.removeFromLeft(3);
    playBtn.setBounds(centre.removeFromLeft(62));
    centre.removeFromLeft(3);
    recBtn.setBounds(centre.removeFromLeft(56));
    // Main area: inspector | arrangement, with the editor (F2) or console (F3) docked below.
    auto content = r;
    if (page == 0) {
        if (rollOpen) {
            auto roll = content.removeFromBottom(std::min(360, content.getHeight() / 2));
            if (rollStrip) rollStrip->setBounds(roll.removeFromRight(124).reduced(2, 2));
            pianoRoll.setBounds(roll);
        } else if (consoleOpen) {
            mixer.setBounds(content.removeFromBottom(std::min(430, content.getHeight() * 11 / 20)));
        }
        if (inspectorStrip) inspectorStrip->setBounds(content.removeFromLeft(124).reduced(2, 2));
    }
    arrange.setBounds(content);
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
    page = p == 1 ? 0 : p;  // (the console is docked, F3)
    if (p == 1) consoleOpen = true;
    arrange.setVisible(page == 0);
    pianoRoll.setVisible(page == 0 && rollOpen);
    mixer.setVisible(page == 0 && consoleOpen && !rollOpen);
    generatorPage.setVisible(page == 2);
    updateToolbar();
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
    consoleOpen = false;
    if (page != 0) showPage(0);
    mixer.setVisible(false);
    pianoRoll.setVisible(true);
    updateToolbar();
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
                                             : "Space: start/stop   Num *: record   /: loop   C: click   1-8: tools   Alt+X: split   D: duplicate   F2 editor  F3 console",
                       juce::dontSendNotification);
    }
    if (rollOpen && playing) pianoRoll.repaint();
}

// Key commands follow Studio One's defaults (see docs/STUDIO.md for the full list).
bool MainComponent::keyPressed(const juce::KeyPress& k) {
    const auto cmd = juce::ModifierKeys::commandModifier, shift = juce::ModifierKeys::shiftModifier, alt = juce::ModifierKeys::altModifier;
    const int code = k.getKeyCode();
    // Transport.
    if (k == juce::KeyPress::spaceKey) { playBtn.triggerClick(); return true; }
    if (k == juce::KeyPress::returnKey) { session.play(); return true; }
    if (code == juce::KeyPress::numberPad0) { session.stop(); return true; }
    if (code == juce::KeyPress::numberPadMultiply) { recBtn.triggerClick(); return true; }
    if (code == juce::KeyPress::numberPadDivide || k == juce::KeyPress('/')) { loopBtn.triggerClick(); return true; }
    if (k == juce::KeyPress(',') || k == juce::KeyPress::homeKey) { session.engine.locate(0); return true; }
    if (k == juce::KeyPress('c')) { clickBtn.triggerClick(); return true; }
    // File.
    if (k == juce::KeyPress('n', cmd, 0)) { menuItemSelected(kNew, 0); return true; }
    if (k == juce::KeyPress('o', cmd, 0)) { openDialog(); return true; }
    if (k == juce::KeyPress('s', cmd, 0)) { save(); return true; }
    if (k == juce::KeyPress('s', cmd | alt, 0)) { saveAs(); return true; }
    if (k == juce::KeyPress('e', cmd, 0)) { exportMixdown(); return true; }
    if (k == juce::KeyPress('o', cmd | shift, 0)) { importFiles(false); return true; }
    if (k == juce::KeyPress(',', cmd, 0)) { showAudioSettings(); return true; }
    if (k == juce::KeyPress('z', cmd, 0)) { menuItemSelected(kUndo, 1); return true; }
    if (k == juce::KeyPress('z', cmd | shift, 0) || k == juce::KeyPress('y', cmd, 0)) { menuItemSelected(kRedo, 1); return true; }
    // Views.
    if (k == juce::KeyPress(juce::KeyPress::F2Key)) { toggleEditor(); return true; }
    if (k == juce::KeyPress(juce::KeyPress::F3Key)) { toggleConsole(); return true; }
    if (k == juce::KeyPress(juce::KeyPress::F4Key)) { toggleInspector(); return true; }
    if (k == juce::KeyPress(juce::KeyPress::F2Key, cmd, 0)) { if (!rollOpen && arrangeState.selClip >= 0) openClip(arrangeState.selTrack, arrangeState.selClip); popOutNoteEditor(); return true; }
    if (k == juce::KeyPress(juce::KeyPress::F3Key, cmd, 0)) { popOutMixer(); return true; }
    if (k == juce::KeyPress(juce::KeyPress::F5Key)) { showPluginManager(); return true; }
    if (k == juce::KeyPress(juce::KeyPress::F11Key)) { if (auto* t = session.track(arrangeState.selTrack); t && t->instrument) openEditor(t->instrument); return true; }
    return handleEditKey(k);
}

// ------------------------------------------------------------------------------------ menus

juce::StringArray MainComponent::getMenuBarNames() { return {"File", "Edit", "Track", "Options", "View", "Help"}; }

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
        addKeyItem(m, kUndo, "Undo " + session.undoName() + "\tCtrl+Z", session.canUndo());
        addKeyItem(m, kRedo, "Redo\tCtrl+Y", session.canRedo());
        m.addSeparator();
        addCommands(m, editCommands());
        m.addSeparator();
        juce::PopupMenu tools;
        for (int i = 0; i < 8; ++i)
            addKeyItem(tools, kToolBase + i, juce::String(ArrangeState::toolName(static_cast<ArrangeState::Tool>(i))) + " Tool\t" + juce::String(i + 1), i != 6,
                       static_cast<int>(arrangeState.tool) == i);
        m.addSubMenu("Tools", tools);
        addKeyItem(m, kLoop + 100, "Snap\tN", true, arrangeState.snapOn);
        m.addItem(kLoop + 101, "Snap to Events, Cursor and Loop", true, arrangeState.snapToClips);
    } else if (index == 2) {
        addCommands(m, trackCommands());
        m.addSeparator();
        m.addItem(kAddAudio, "Add Audio Track");
        m.addItem(kAddMidi, "Add Instrument Track");
        m.addItem(kAddDrums, "Add Drum Generator Track");
        m.addSeparator();
        const auto* t = session.track(arrangeState.selTrack);
        m.addItem(kEditGenerator, "Edit Drum Generator", t && t->generator);
        m.addItem(kPrint, "Print Drums to Editable Parts", t && t->generator);
        m.addItem(kConvert, "Copy Generated Drums to a New Instrument Track", t && t->generator);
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
        addCommands(m, viewCommands());
        m.addSeparator();
        juce::PopupMenu tr;
        addCommands(tr, transportCommands());
        m.addSubMenu("Transport", tr);
        m.addSeparator();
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
    for (const auto* list : {&editCommands(), &viewCommands(), &transportCommands(), &trackCommands()})
        for (const auto& c : *list)
            if (c.id == id && c.label != nullptr) { keyPressed(c.key); return; }
    if (id == kPrint) { if (!session.printGenerator(arrangeState.selTrack, err)) message(err); else message("Drums printed to editable parts (GEN off)"); return; }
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
        case kLoop + 100: arrangeState.snapOn = !arrangeState.snapOn; updateToolbar(); break;
        case kLoop + 101: arrangeState.snapToClips = !arrangeState.snapToClips; updateToolbar(); break;
        case kWinMixer: popOutMixer(); break;
        case kWinNotes: popOutNoteEditor(); break;
        case kWinGenerator: popOutGenerator(); break;
        case kWinTuner: showTuner(); break;
        case kWinMetronome: showMetronome(); break;
        case kInspector: toggleInspector(); break;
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
            if (id >= kToolBase && id < kToolBase + 8) { setTool(static_cast<ArrangeState::Tool>(id - kToolBase)); break; }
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
    if (t == ArrangeState::Tool::Bend) { message("The Bend tool (audio warping) is not available yet"); return; }
    arrangeState.tool = t;
    arrangeState.range.active = arrangeState.range.active && t == ArrangeState::Tool::Range;
    updateToolbar();
    message(juce::String(ArrangeState::toolName(t)) + " tool");
    arrange.repaint();
}

void MainComponent::updateToolbar() {
    for (int i = 0; i < 8; ++i) if (toolBtns[i]) toolBtns[i]->setToggleState(static_cast<int>(arrangeState.tool) == i, juce::dontSendNotification);
    snapBtn.setToggleState(arrangeState.snapOn, juce::dontSendNotification);
    snapEventsBtn.setToggleState(arrangeState.snapToClips, juce::dontSendNotification);
    autoscrollBtn.setToggleState(arrangeState.autoscroll, juce::dontSendNotification);
    inspectorBtn.setToggleState(showInspector, juce::dontSendNotification);
    pageBtns[0].setToggleState(rollOpen && page == 0, juce::dontSendNotification);
    pageBtns[1].setToggleState(consoleOpen && page == 0, juce::dontSendNotification);
    pageBtns[2].setToggleState(page == 2, juce::dontSendNotification);
    precountBtn.setToggleState(session.project.click.countInBars > 0, juce::dontSendNotification);
}

void MainComponent::setGrid(int index) {
    static const double v[] = {0.125, 0.25, 0.5, 1, 2, -1, 1.0 / 3, 1.0 / 6};
    const double x = v[juce::jlimit(0, 7, index)];
    arrangeState.snap = x < 0 ? session.project.beatsPerBar() : x;
    gridBox.setSelectedItemIndex(index, juce::dontSendNotification);
    arrange.repaint();
}

void MainComponent::toggleEditor() {
    if (rollOpen) { rollOpen = false; pianoRoll.setVisible(false); }
    else {
        int ti = arrangeState.selTrack, ci = arrangeState.selClip;
        auto* c = session.clipAt(ti, ci);
        if (!c || c->kind != Clip::Kind::Midi) {
            // Open the first part of the selected track.
            ci = -1;
            if (auto* t = session.track(ti))
                for (int i = 0; i < static_cast<int>(t->clips.size()); ++i) if (t->clips[static_cast<size_t>(i)]->kind == Clip::Kind::Midi) { ci = i; break; }
        }
        if (ci < 0) { message("Select an instrument part to edit (double-click a part, or press F2 with a part selected)"); updateToolbar(); return; }
        openClip(ti, ci);
        return;
    }
    refreshStrips(true);
    updateToolbar();
    resized();
}

void MainComponent::toggleConsole() {
    if (mixerWindow) { mixerWindow->toFront(true); return; }
    consoleOpen = !consoleOpen;
    if (consoleOpen) { rollOpen = false; pianoRoll.setVisible(false); }
    if (page != 0) page = 0;
    showPage(0);
    refreshStrips(true);
}

void MainComponent::toggleInspector() {
    showInspector = !showInspector;
    refreshStrips(true);
    updateToolbar();
    resized();
}

void MainComponent::selectTrack(int t) {
    if (!session.track(t)) return;
    arrangeState.selTrack = t;
    session.selectedTrack = t;
    arrange.scrollToTrack(t);
    arrange.refresh();
    refreshStrips(false);
}

void MainComponent::selectAdjacentEvent(int dir) {
    auto* t = session.track(arrangeState.selTrack);
    if (!t || t->clips.empty()) return;
    std::vector<int> order(t->clips.size());
    for (size_t i = 0; i < order.size(); ++i) order[i] = static_cast<int>(i);
    std::sort(order.begin(), order.end(), [&](int a, int b) { return t->clips[static_cast<size_t>(a)]->start < t->clips[static_cast<size_t>(b)]->start; });
    auto it = std::find(order.begin(), order.end(), arrangeState.selClip);
    int next = it == order.end() ? (dir > 0 ? order.front() : order.back())
                                 : order[static_cast<size_t>(juce::jlimit(0, static_cast<int>(order.size()) - 1, static_cast<int>(it - order.begin()) + dir))];
    arrangeState.selClip = next;
    arrangeState.selection = {{arrangeState.selTrack, next}};
    session.engine.locate(t->clips[static_cast<size_t>(next)]->start);
    arrange.repaint();
}

void MainComponent::addTrackMenu() {
    juce::PopupMenu m;
    m.addSectionHeader("Add Track  (T)");
    m.addItem(1, "Audio track");
    m.addItem(2, "Instrument track (MIDI)");
    m.addItem(3, "Drum generator track");
    m.showMenuAsync({}, [this](int r) {
        if (r == 1) selectTrack(session.addTrack(TrackType::Audio));
        if (r == 2) selectTrack(session.addTrack(TrackType::Midi));
        if (r == 3) selectTrack(session.addTrack(TrackType::Drums));
    });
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
    arrangeState.clipboardOrigin = minStart;
    arrangeState.clipboardTrack = minTrack;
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
    if (pasted == 0) message("Nothing pasted: select a track of the same kind (audio or instrument)");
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
    using KP = juce::KeyPress;
    const auto cmd = juce::ModifierKeys::commandModifier, shift = juce::ModifierKeys::shiftModifier, alt = juce::ModifierKeys::altModifier;
    const int code = k.getKeyCode();
    const auto mods = k.getModifiers();
    const bool plain = !mods.isAnyModifierKeyDown();
    auto sel = arrangeState.selection;
    if (sel.empty() && arrangeState.selClip >= 0) sel = {{arrangeState.selTrack, arrangeState.selClip}};
    auto& range = arrangeState.range;
    const double cursor = session.engine.positionBeats();
    auto sortDesc = [](std::vector<std::pair<int, int>> v) {
        std::sort(v.begin(), v.end(), [](const auto& a, const auto& b) { return a.first != b.first ? a.first < b.first : a.second > b.second; });
        return v;
    };
    auto clearSel = [this] { arrangeState.selection.clear(); arrangeState.selClip = -1; };

    // Tools 1-8.
    if (plain && code >= '1' && code <= '8') { setTool(static_cast<ArrangeState::Tool>(code - '1')); return true; }
    // Snap, autoscroll, zoom.
    if (k == KP('n')) { arrangeState.snapOn = !arrangeState.snapOn; updateToolbar(); message(arrangeState.snapOn ? "Snap on" : "Snap off"); return true; }
    if (k == KP('f')) { arrangeState.autoscroll = !arrangeState.autoscroll; updateToolbar(); return true; }
    if (k == KP('e')) { arrange.zoom(1.25); return true; }
    if (k == KP('w')) { arrange.zoom(0.8); return true; }
    if (k == KP('e', shift, 0) || k == KP('E', shift, 0)) { arrangeState.rowH = std::min(240, arrangeState.rowH + 12); arrange.refresh(); return true; }
    if (k == KP('w', shift, 0) || k == KP('W', shift, 0)) { arrangeState.rowH = std::max(36, arrangeState.rowH - 12); arrange.refresh(); return true; }
    if (k == KP('z', alt, 0)) { arrange.zoomFull(); return true; }
    if (k == KP('l', shift, 0) || k == KP('L', shift, 0)) { arrange.zoomToRange(session.project.loopStart, session.project.loopEnd); return true; }
    if (k == KP('s', shift, 0) || k == KP('S', shift, 0)) {  // zoom to selection
        double a = 1e18, b = -1;
        if (range.active) { a = range.start; b = range.end; }
        for (const auto& [t, c] : sel) if (auto* cl = session.clipAt(t, c)) { a = std::min(a, cl->start); b = std::max(b, cl->end()); }
        if (b > a) arrange.zoomToRange(a, b);
        return true;
    }
    // Tracks.
    if (k == KP('t')) { addTrackMenu(); return true; }
    if (k == KP('t', shift, 0) || k == KP('T', shift, 0)) { session.deleteTrack(arrangeState.selTrack); return true; }
    if (auto* t = session.track(arrangeState.selTrack)) {
        if (k == KP('m')) { t->mute = !t->mute; session.changed(); return true; }
        if (k == KP('s')) { t->solo = !t->solo; session.changed(); return true; }
        if (k == KP('r')) { t->arm = !t->arm; session.changed(); return true; }
        if (k == KP('u')) { t->monitor = !t->monitor; session.changed(); return true; }
    }
    if (plain && code == KP::upKey) { selectTrack(std::max(0, arrangeState.selTrack - 1)); return true; }
    if (plain && code == KP::downKey) { selectTrack(std::min(static_cast<int>(session.project.tracks.size()) - 1, arrangeState.selTrack + 1)); return true; }
    if (plain && (code == KP::leftKey || code == KP::rightKey)) { selectAdjacentEvent(code == KP::leftKey ? -1 : 1); return true; }
    // Locate / loop selection.
    if (k == KP('l')) {
        double a = range.active ? range.start : 1e18;
        for (const auto& [t, c] : sel) if (auto* cl = session.clipAt(t, c)) a = std::min(a, cl->start);
        if (a < 1e17) session.engine.locate(a);
        return true;
    }
    if (k == KP('p') || k == KP('p', shift, 0) || k == KP('P', shift, 0)) {
        double a = 1e18, b = -1;
        if (range.active) { a = range.start; b = range.end; }
        for (const auto& [t, c] : sel) if (auto* cl = session.clipAt(t, c)) { a = std::min(a, cl->start); b = std::max(b, cl->end()); }
        if (b > a) {
            if (k == KP('p') && arrangeState.snapOn) { const double g = arrangeState.snap; a = std::floor(a / g) * g; b = std::ceil(b / g) * g; }
            session.project.loopStart = a;
            session.project.loopEnd = b;
            session.project.loop = true;
            session.changed();
        }
        return true;
    }
    // Selection.
    if (k == KP('a', cmd, 0)) {
        clearSel();
        for (int t = 0; t < static_cast<int>(session.project.tracks.size()); ++t)
            for (int c = 0; c < static_cast<int>(session.project.tracks[static_cast<size_t>(t)].clips.size()); ++c) arrangeState.selection.push_back({t, c});
        arrange.repaint();
        return true;
    }
    if (k == KP('d', cmd, 0)) { clearSel(); range.active = false; arrange.repaint(); return true; }  // Deselect All
    if (k == KP('i', cmd, 0)) {  // Invert Selection
        std::vector<std::pair<int, int>> inv;
        for (int t = 0; t < static_cast<int>(session.project.tracks.size()); ++t)
            for (int c = 0; c < static_cast<int>(session.project.tracks[static_cast<size_t>(t)].clips.size()); ++c)
                if (std::find(sel.begin(), sel.end(), std::make_pair(t, c)) == sel.end()) inv.push_back({t, c});
        arrangeState.selection = inv;
        arrangeState.selClip = -1;
        arrange.repaint();
        return true;
    }
    if (k == KP('l', alt, 0)) {  // Select All in the Loop
        clearSel();
        for (int t = 0; t < static_cast<int>(session.project.tracks.size()); ++t)
            for (int c = 0; c < static_cast<int>(session.project.tracks[static_cast<size_t>(t)].clips.size()); ++c) {
                const auto& cl = *session.project.tracks[static_cast<size_t>(t)].clips[static_cast<size_t>(c)];
                if (cl.start < session.project.loopEnd && cl.end() > session.project.loopStart) arrangeState.selection.push_back({t, c});
            }
        arrange.repaint();
        return true;
    }
    // Split.
    if (k == KP('x', alt, 0)) {  // Split at Cursor: selected events, else events on the selected track
        int n = 0;
        if (!sel.empty()) {
            session.checkpoint("Split at cursor");
            for (const auto& [t, c] : sortDesc(sel)) if (session.splitClip(t, c, cursor, false)) ++n;
        } else {
            n = session.splitAll(cursor, true);
        }
        clearSel();
        message(n > 0 ? "Split " + juce::String(n) + " event(s) at the cursor" : juce::String("No event under the cursor"));
        return true;
    }
    if (k == KP('x', cmd | alt, 0)) {  // Split Range
        if (range.active) session.splitRange(range.start, range.end, range.firstTrack, range.lastTrack);
        return true;
    }
    if (k == KP('x', cmd | shift, 0) || k == KP('X', cmd | shift, 0)) {  // Split Loop
        session.splitRange(session.project.loopStart, session.project.loopEnd, 0, static_cast<int>(session.project.tracks.size()) - 1);
        return true;
    }
    if (k == KP('d', cmd | alt, 0)) {  // Delete Time
        if (range.active) { session.deleteTime(range.start, range.end); range.active = false; }
        return true;
    }
    // Clipboard.
    if (k == KP('c', cmd, 0)) {
        if (range.active) {
            arrangeState.clipboard.clear();
            for (int t = range.firstTrack; t <= range.lastTrack; ++t)
                if (auto* tr = session.track(t))
                    for (const auto& c : tr->clips)
                        if (c->start < range.end && c->end() > range.start) {
                            Clip x = Session::trimmed(*c, range.start, range.end, session.project.bpm);
                            x.start -= range.start;
                            arrangeState.clipboard.push_back({t - range.firstTrack, x});
                        }
            arrangeState.clipboardOrigin = range.start;
            arrangeState.clipboardTrack = range.firstTrack;
            message("Range copied");
        } else {
            copySelection(false);
        }
        return true;
    }
    if (k == KP('x', cmd, 0)) {
        if (range.active) {
            handleEditKey(KP('c', cmd, 0));
            session.deleteRange(range.start, range.end, range.firstTrack, range.lastTrack);
            range.active = false;
        } else {
            copySelection(true);
        }
        return true;
    }
    if (k == KP('v', cmd, 0)) { pasteAt(range.active ? range.start : cursor); return true; }
    if (k == KP('v', cmd | shift, 0) || k == KP('V', cmd | shift, 0)) {  // Paste at Original Position
        if (!arrangeState.clipboard.empty() && arrangeState.clipboardOrigin >= 0) { arrangeState.selTrack = arrangeState.clipboardTrack; pasteAt(arrangeState.clipboardOrigin); }
        return true;
    }
    // Events.
    if (k == KP('d') && !sel.empty()) {  // Duplicate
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
    if (code == KP::deleteKey || code == KP::backspaceKey) {
        if (range.active) {
            session.deleteRange(range.start, range.end, range.firstTrack, range.lastTrack);
            range.active = false;
            return true;
        }
        if (sel.empty()) return false;
        session.checkpoint("Delete");
        for (const auto& [t, c] : sortDesc(sel))
            if (auto* tr = session.track(t); tr && c < static_cast<int>(tr->clips.size())) { tr->clips.erase(tr->clips.begin() + c); tr->runtime->needAllOff = true; }
        clearSel();
        session.changed();
        return true;
    }
    if ((k == KP('m', shift, 0) || k == KP('M', shift, 0)) && !sel.empty()) {  // Toggle Mute (events)
        session.checkpoint("Mute events");
        for (const auto& [t, c] : sel)
            if (auto* cl = session.clipAt(t, c)) { Clip x = *cl; x.muted = !x.muted; session.project.tracks[static_cast<size_t>(t)].clips[static_cast<size_t>(c)] = std::make_shared<Clip>(x); }
        session.changed();
        return true;
    }
    if (k == KP('g') && !sel.empty()) {  // Merge Events
        std::vector<int> idx;
        for (const auto& [t, c] : sel) if (t == sel.front().first) idx.push_back(c);
        juce::String err;
        if (!session.glueClips(sel.front().first, idx, err)) message(err);
        clearSel();
        return true;
    }
    if ((k == KP('q') || k == KP('q', alt, 0)) && !sel.empty()) {  // Quantize / Quantize 50%
        session.checkpoint(k == KP('q') ? "Quantize" : "Quantize 50%");
        for (const auto& [t, c] : sel) session.quantize(t, c, arrangeState.snap, k == KP('q') ? 1.0 : 0.5);
        if (rollOpen) pianoRoll.setClip(pianoRoll.track(), pianoRoll.clipIndex());
        return true;
    }
    if (k == KP('l', cmd, 0) && !sel.empty()) {  // Move to Cursor
        double a = 1e18;
        for (const auto& [t, c] : sel) if (auto* cl = session.clipAt(t, c)) a = std::min(a, cl->start);
        nudge(cursor - a);
        return true;
    }
    if ((code == KP::leftKey || code == KP::rightKey) && mods.isAltDown() && !sel.empty()) {  // Nudge (Ctrl+Alt: a bar)
        const double step = mods.isCommandDown() ? session.project.beatsPerBar() : (arrangeState.snapOn ? arrangeState.snap : 0.25);
        nudge(code == KP::leftKey ? -step : step);
        return true;
    }
    if (mods.isAltDown() && (code == '+' || code == '=' || code == '-' || code == KP::numberPadAdd || code == KP::numberPadSubtract) && !sel.empty()) {  // event volume
        const float step = (mods.isShiftDown() ? 0.2f : 1.0f) * ((code == '-' || code == KP::numberPadSubtract) ? -1.0f : 1.0f);
        session.checkpoint("Event volume");
        for (const auto& [t, c] : sel)
            if (auto* cl = session.clipAt(t, c)) { Clip x = *cl; x.gainDb = juce::jlimit(-48.0f, 12.0f, x.gainDb + step); session.project.tracks[static_cast<size_t>(t)].clips[static_cast<size_t>(c)] = std::make_shared<Clip>(x); }
        session.changed();
        return true;
    }
    if (code == KP::escapeKey) { clearSel(); range.active = false; arrange.repaint(); return true; }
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
    consoleOpen = false;
    showPage(0);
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
