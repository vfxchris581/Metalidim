#include "KitEditor.h"

#include "Theme.h"
#include "metalidim/Project.h"

using namespace mdm;

namespace {
juce::String describe(const KitSlot& s) {
    if (s.empty()) return "no samples";
    int files = 0;
    for (const auto& l : s.layers) files += static_cast<int>(l.files.size());
    juce::String d = juce::String(s.layers.size()) + (s.layers.size() == 1 ? " layer, " : " layers, ") + juce::String(files) +
                     (files == 1 ? " sample" : " samples");
    if (s.layers.size() == 1 && s.layers[0].files.size() == 1)
        d = juce::File(juce::String::fromUTF8(s.layers[0].files[0].c_str())).getFileName();
    return d;
}
}  // namespace

// ---------------------------------------------------------------- one row per drum
class KitEditor::Row : public juce::Component, public juce::FileDragAndDropTarget {
public:
    explicit Row(KitEditor& o) : owner(o) {
        auto knob = [this](juce::Slider& s, double lo, double hi, double step, const juce::String& tip) {
            s.setSliderStyle(juce::Slider::LinearHorizontal);
            s.setTextBoxStyle(juce::Slider::TextBoxRight, false, 38, 18);
            s.setRange(lo, hi, step);
            s.setTooltip(tip);
            s.onDragEnd = [this] { commit(); };
            s.onValueChange = [this, &s] { if (!updating && !s.isMouseButtonDown()) commit(); };
            addAndMakeVisible(s);
        };
        knob(gain, -24, 12, 0.5, "Gain (dB)");
        knob(pan, -1, 1, 0.05, "Pan");
        knob(tune, -12, 12, 0.1, "Tune (semitones)");
        knob(decay, 0.05, 1, 0.01, "Decay (1 = natural length)");
        load.onClick = [this] { browse(); };
        clear.onClick = [this] {
            auto d = owner.def;
            d[art()].layers.clear();
            owner.apply(d);
        };
        test.onClick = [this] { owner.proc.audition(art(), 112); };
        testSoft.onClick = [this] { owner.proc.audition(art(), 55); };
        test.setTooltip("Play at velocity 112");
        testSoft.setTooltip("Play at velocity 55");
        for (juce::Component* c : std::initializer_list<juce::Component*>{&name, &info, &load, &clear, &test, &testSoft}) addAndMakeVisible(c);
        info.setColour(juce::Label::textColourId, theme::textDim);
        info.setFont(juce::FontOptions(11.5f));
    }
    void set(int r) {
        row = r;
        updating = true;
        const auto& s = owner.def[art()];
        name.setText(articulationName(art()), juce::dontSendNotification);
        juce::String inf = describe(s);
        if (s.empty()) {
            const auto res = owner.def.resolve(art());
            if (art() == Articulation::Crash1Choke || art() == Articulation::Crash2Choke)
                inf = juce::String("mutes ") + (art() == Articulation::Crash1Choke ? "Crash 1" : "Crash 2") + " (optional choke sample)";
            else if (res != Articulation::Count) inf = "uses " + juce::String(articulationName(res));
            else inf = owner.proc.fillGapsWithSynth.load() ? "built-in sound" : "silent";
        }
        info.setText(inf, juce::dontSendNotification);
        gain.setValue(s.gainDb, juce::dontSendNotification);
        pan.setValue(s.pan, juce::dontSendNotification);
        tune.setValue(s.tune, juce::dontSendNotification);
        decay.setValue(s.decay, juce::dontSendNotification);
        updating = false;
        repaint();
    }
    void paint(juce::Graphics& g) override {
        if (dragOver) { g.setColour(theme::accent.withAlpha(0.25f)); g.fillAll(); }
        g.setColour(theme::forGroup(groupOf(art())));
        g.fillRect(2, 4, 3, getHeight() - 8);
        g.setColour(theme::outline);
        g.fillRect(0, getHeight() - 1, getWidth(), 1);
    }
    void resized() override {
        auto r = getLocalBounds().reduced(8, 3);
        name.setBounds(r.removeFromLeft(130));
        testSoft.setBounds(r.removeFromRight(40));
        r.removeFromRight(3);
        test.setBounds(r.removeFromRight(34));
        r.removeFromRight(6);
        decay.setBounds(r.removeFromRight(100));
        tune.setBounds(r.removeFromRight(100));
        pan.setBounds(r.removeFromRight(90));
        gain.setBounds(r.removeFromRight(100));
        r.removeFromRight(6);
        clear.setBounds(r.removeFromRight(50));
        r.removeFromRight(3);
        load.setBounds(r.removeFromRight(70));
        info.setBounds(r.reduced(4, 0));
    }
    bool isInterestedInFileDrag(const juce::StringArray& files) override {
        for (const auto& f : files) if (isAudioFileName(f.toStdString())) return true;
        return false;
    }
    void fileDragEnter(const juce::StringArray&, int, int) override { dragOver = true; repaint(); }
    void fileDragExit(const juce::StringArray&) override { dragOver = false; repaint(); }
    void filesDropped(const juce::StringArray& files, int, int) override {
        dragOver = false;
        owner.assignFiles(art(), files);
    }

private:
    Articulation art() const { return static_cast<Articulation>(row); }
    void commit() {
        if (updating) return;
        auto d = owner.def;
        auto& s = d[art()];
        s.gainDb = gain.getValue();
        s.pan = pan.getValue();
        s.tune = tune.getValue();
        s.decay = decay.getValue();
        owner.apply(d);
    }
    void browse() {
        owner.chooser = std::make_unique<juce::FileChooser>(juce::String("Samples for ") + articulationName(art()), juce::File(),
                                                            "*.wav;*.aif;*.aiff;*.flac");
        owner.chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles |
                                       juce::FileBrowserComponent::canSelectMultipleItems,
                                   [this](const juce::FileChooser& fc) {
                                       juce::StringArray files;
                                       for (const auto& f : fc.getResults()) files.add(f.getFullPathName());
                                       if (!files.isEmpty()) owner.assignFiles(art(), files);
                                   });
    }
    KitEditor& owner;
    int row = 0;
    bool updating = false, dragOver = false;
    juce::Label name, info;
    juce::Slider gain, pan, tune, decay;
    juce::TextButton load{"Samples..."}, clear{"Clear"}, test{"Hit"}, testSoft{"Soft"};
};

// ---------------------------------------------------------------- helpers
juce::File KitEditor::kitsDir() {
    auto d = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("Metalidim").getChildFile("Kits");
    d.createDirectory();
    return d;
}

juce::Array<juce::File> KitEditor::userKits() {
    auto files = kitsDir().findChildFiles(juce::File::findFiles, false, "*.mdmkit");
    files.sort();
    return files;
}

bool KitEditor::importFolder(MetalidimProcessor& p, const juce::File& folder, juce::String& report) {
    std::vector<std::string> files;
    for (const auto& f : folder.findChildFiles(juce::File::findFiles, true, "*"))
        if (isAudioFileName(f.getFullPathName().toStdString())) files.push_back(f.getFullPathName().toStdString());
    if (files.empty()) { report = "No WAV, AIFF or FLAC files found in " + folder.getFullPathName(); return false; }
    auto r = autoMapSamples(files, folder.getFileName().toStdString());
    if (r.mapped == 0) {
        report = "None of the " + juce::String(files.size()) + " files could be identified from their names. "
                 "Use the Samples... buttons or drag files onto each drum.";
        return false;
    }
    p.loadSampleKit(r.kit);
    p.useSampleKit = true;
    report = "Mapped " + juce::String(r.mapped) + " of " + juce::String(files.size()) + " samples.";
    if (!r.unmatched.empty()) {
        report << " Not recognised: ";
        for (size_t i = 0; i < r.unmatched.size() && i < 4; ++i)
            report << juce::File(juce::String::fromUTF8(r.unmatched[i].c_str())).getFileName() << (i + 1 < r.unmatched.size() ? ", " : "");
        if (r.unmatched.size() > 4) report << " +" << static_cast<int>(r.unmatched.size() - 4) << " more";
    }
    return true;
}

bool KitEditor::openKitFile(MetalidimProcessor& p, const juce::File& f, juce::String& error) {
    try {
        auto def = SampleKitDef::fromJson(Json::parse(loadTextFile(f.getFullPathName().toStdString())),
                                          f.getParentDirectory().getFullPathName().toStdString());
        p.loadSampleKit(def, f);
        p.useSampleKit = true;
        return true;
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    }
}

// ---------------------------------------------------------------- editor
KitEditor::KitEditor(MetalidimProcessor& p) : proc(p), def(p.sampleKitDef()) {
    nameEditor.setText(juce::String(def.name), juce::dontSendNotification);
    nameEditor.onTextChange = [this] { def.name = nameEditor.getText().toStdString(); };
    nameEditor.onReturnKey = [this] { apply(def); };
    importBtn.setColour(juce::TextButton::buttonColourId, theme::accent);
    importBtn.onClick = [this] {
        chooser = std::make_unique<juce::FileChooser>("Choose a folder of drum samples", juce::File());
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                             [this](const juce::FileChooser& fc) {
                                 if (fc.getResult() == juce::File()) return;
                                 juce::String rep;
                                 importFolder(proc, fc.getResult(), rep);
                                 lastStatus = rep;
                                 def = proc.sampleKitDef();
                                 refresh();
                             });
    };
    openBtn.onClick = [this] {
        chooser = std::make_unique<juce::FileChooser>("Open sample kit", kitsDir(), "*.mdmkit");
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this](const juce::FileChooser& fc) {
            if (fc.getResult() == juce::File()) return;
            juce::String err;
            if (!openKitFile(proc, fc.getResult(), err)) lastStatus = err;
            def = proc.sampleKitDef();
            refresh();
        });
    };
    saveBtn.onClick = [this] { saveKit(false); };
    saveAsBtn.onClick = [this] { saveKit(true); };
    newBtn.onClick = [this] {
        SampleKitDef d;
        d.name = "New Kit";
        def = d;
        proc.loadSampleKit(d);
        proc.useSampleKit = true;
        refresh();
    };
    useKit.onClick = [this] { proc.useSampleKit = useKit.getToggleState(); };
    fillGaps.onClick = [this] { proc.fillGapsWithSynth = fillGaps.getToggleState(); list.updateContent(); list.repaint(); };
    room.setSliderStyle(juce::Slider::LinearHorizontal);
    room.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    room.setRange(0, 0.6, 0.01);
    room.setValue(proc.roomAmount.load(), juce::dontSendNotification);
    room.setTooltip("Room ambience of the built-in kit");
    room.onValueChange = [this] { proc.roomAmount = static_cast<float>(room.getValue()); };
    roomLabel.setColour(juce::Label::textColourId, theme::textDim);
    status.setColour(juce::Label::textColourId, theme::accent2);
    status.setFont(juce::FontOptions(12.0f));
    help.setText("Drop audio files onto a drum, or import a folder: names like \"Snare Rim v3 rr2.wav\" or folders like "
                 "\"Toms/Floor\" are mapped automatically (v = velocity layer, rr = round robin).",
                 juce::dontSendNotification);
    help.setColour(juce::Label::textColourId, theme::textDim);
    help.setFont(juce::FontOptions(11.5f));
    list.setModel(this);
    list.setRowHeight(30);
    for (juce::Component* c : std::initializer_list<juce::Component*>{&nameEditor, &importBtn, &openBtn, &saveBtn, &saveAsBtn, &newBtn,
                                                                     &useKit, &fillGaps, &room, &roomLabel, &status, &help, &list})
        addAndMakeVisible(c);
    refresh();
    startTimerHz(4);
    setSize(1000, 720);
}

KitEditor::~KitEditor() { stopTimer(); }

void KitEditor::timerCallback() {
    juce::String s = proc.sampleKitStatus();
    if (lastStatus.isNotEmpty()) s << "   " << lastStatus;
    if (status.getText() != s) status.setText(s, juce::dontSendNotification);
    if (useKit.getToggleState() != proc.useSampleKit.load()) useKit.setToggleState(proc.useSampleKit.load(), juce::dontSendNotification);
}

void KitEditor::refresh() {
    nameEditor.setText(juce::String(def.name), juce::dontSendNotification);
    useKit.setToggleState(proc.useSampleKit.load(), juce::dontSendNotification);
    fillGaps.setToggleState(proc.fillGapsWithSynth.load(), juce::dontSendNotification);
    list.updateContent();
    list.repaint();
}

void KitEditor::apply(const SampleKitDef& d) {
    def = d;
    proc.loadSampleKit(def, proc.sampleKitFile());
    proc.useSampleKit = true;
    refresh();
}

void KitEditor::assignFiles(Articulation a, const juce::StringArray& files) {
    std::vector<std::string> paths;
    for (const auto& f : files) if (isAudioFileName(f.toStdString())) paths.push_back(f.toStdString());
    if (paths.empty()) return;
    // Use velocity/round-robin markers from the names, but force every file onto this drum.
    std::map<int, std::vector<std::pair<int, std::string>>> byVel;
    for (const auto& p : paths) {
        auto g = guessSample(p);
        byVel[g ? g->velocityKey : -1].push_back({g ? g->roundRobin : -1, p});
    }
    if (byVel.size() > 1 && byVel.count(-1)) {
        auto loose = byVel[-1];
        byVel.erase(-1);
        auto& top = byVel.rbegin()->second;
        top.insert(top.end(), loose.begin(), loose.end());
    }
    auto d = def;
    auto& slot = d[a];
    slot.layers.clear();
    const int n = static_cast<int>(byVel.size());
    int k = 0;
    for (auto& [key, list2] : byVel) {
        std::sort(list2.begin(), list2.end());
        SampleLayer layer;
        layer.velLo = 127 * k / n + 1;
        layer.velHi = 127 * (k + 1) / n;
        for (auto& rf : list2) layer.files.push_back(rf.second);
        slot.layers.push_back(layer);
        ++k;
        (void)key;
    }
    lastStatus = juce::String(articulationName(a)) + ": " + juce::String(paths.size()) + " sample(s) in " + juce::String(n) + " layer(s)";
    apply(d);
}

void KitEditor::saveKit(bool askForFile) {
    auto write = [this](const juce::File& f) {
        try {
            saveTextFile(f.getFullPathName().toStdString(), def.toJson(f.getParentDirectory().getFullPathName().toStdString()).dump(2));
            proc.loadSampleKit(def, f);
            lastStatus = "Saved " + f.getFileName();
        } catch (const std::exception& e) {
            lastStatus = e.what();
        }
    };
    const auto current = proc.sampleKitFile();
    if (!askForFile && current != juce::File()) { write(current); return; }
    chooser = std::make_unique<juce::FileChooser>("Save sample kit", kitsDir().getChildFile(juce::File::createLegalFileName(juce::String(def.name)) + ".mdmkit"), "*.mdmkit");
    chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [write](const juce::FileChooser& fc) {
        if (fc.getResult() != juce::File()) write(fc.getResult().withFileExtension("mdmkit"));
    });
}

juce::Component* KitEditor::refreshComponentForRow(int row, bool, juce::Component* existing) {
    if (row < 0 || row >= kArticulationCount) { delete existing; return nullptr; }
    auto* r = dynamic_cast<Row*>(existing);
    if (!r) { delete existing; r = new Row(*this); }
    r->set(row);
    return r;
}

void KitEditor::paint(juce::Graphics& g) {
    g.fillAll(theme::panel);
    g.setColour(theme::textDim);
    g.setFont(juce::FontOptions(11.0f));
    auto hdr = getLocalBounds().reduced(12).withTop(140).withHeight(16);
    hdr.removeFromLeft(8);
    g.drawText("DRUM", hdr.removeFromLeft(130), juce::Justification::left);
    auto right = hdr;
    right.removeFromRight(83);
    g.drawText("DECAY", right.removeFromRight(100), juce::Justification::centredLeft);
    g.drawText("TUNE", right.removeFromRight(100), juce::Justification::centredLeft);
    g.drawText("PAN", right.removeFromRight(90), juce::Justification::centredLeft);
    g.drawText("GAIN dB", right.removeFromRight(100), juce::Justification::centredLeft);
    g.drawText("SAMPLES", right.reduced(4, 0), juce::Justification::left);
}

void KitEditor::resized() {
    auto r = getLocalBounds().reduced(12);
    auto top = r.removeFromTop(28);
    nameEditor.setBounds(top.removeFromLeft(220));
    top.removeFromLeft(8);
    importBtn.setBounds(top.removeFromLeft(120));
    top.removeFromLeft(6);
    openBtn.setBounds(top.removeFromLeft(90));
    top.removeFromLeft(6);
    saveBtn.setBounds(top.removeFromLeft(80));
    top.removeFromLeft(6);
    saveAsBtn.setBounds(top.removeFromLeft(80));
    top.removeFromLeft(6);
    newBtn.setBounds(top.removeFromLeft(110));
    r.removeFromTop(8);
    auto opts = r.removeFromTop(24);
    useKit.setBounds(opts.removeFromLeft(130));
    fillGaps.setBounds(opts.removeFromLeft(300));
    roomLabel.setBounds(opts.removeFromLeft(100));
    room.setBounds(opts.removeFromLeft(160));
    r.removeFromTop(6);
    status.setBounds(r.removeFromTop(20));
    help.setBounds(r.removeFromTop(36));
    r.removeFromTop(26);  // column headers (painted)
    list.setBounds(r);
}
