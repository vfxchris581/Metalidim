#include "SectionInspector.h"

#include "Theme.h"

using namespace mdm;

namespace {
const char* kVarNames[] = {"Variation", "Heavier", "Faster", "Technical", "More Double Bass", "More Blasts",
                           "Cymbals", "More Fills", "More Human", "Simplify", "Alternative"};
}

SectionInspector::SectionInspector(AppState& appState) : state(appState) {
    title.setFont(juce::FontOptions(16.0f, juce::Font::bold));
    summary.setFont(juce::FontOptions(12.0f));
    summary.setColour(juce::Label::textColourId, theme::accent.brighter(0.25f));
    report.setFont(juce::FontOptions(11.0f));
    report.setColour(juce::Label::textColourId, theme::textDim);
    for (auto* c : {&title, &summary, &report}) addAndMakeVisible(c);

    auto row = [this](const juce::String& name, juce::Component& c) {
        auto* l = labels.add(new juce::Label(name, name));
        l->setFont(juce::FontOptions(12.0f));
        l->setColour(juce::Label::textColourId, theme::textDim);
        addAndMakeVisible(l);
        addAndMakeVisible(c);
        layoutRows.push_back({l, &c});
    };
    auto slider = [this](juce::Slider& sl, double lo, double hi, double step, std::function<void(double)> apply) {
        sl.setSliderStyle(juce::Slider::LinearHorizontal);
        sl.setTextBoxStyle(juce::Slider::TextBoxRight, false, 44, 20);
        sl.setRange(lo, hi, step);
        auto commit = [this, &sl, apply] { if (!refreshing) apply(sl.getValue()); };
        sl.onDragEnd = commit;
        sl.onValueChange = [this, &sl, commit] { if (!refreshing && !sl.isMouseButtonDown()) commit(); };
    };

    {
        juce::StringArray t;
        for (int i = 0; i < kSectionTypeCount; ++i) t.add(sectionTypeName(static_cast<SectionType>(i)));
        setupCombo(type, t, [this](int i) { edit("Section Type", [i](Section& s) { s.type = static_cast<SectionType>(i); }); });
        row("Type", type);
    }
    slider(bars, 1, 64, 1, [this](double v) { edit("Section Length", [v](Section& s) { s.bars = static_cast<int>(v); }); });
    row("Bars", bars);
    row("", bpmOverride);
    bpmOverride.onClick = [this] {
        if (refreshing) return;
        const bool on = bpmOverride.getToggleState();
        const double cur = state.song.settings.bpm;
        edit("Section Tempo", [on, cur](Section& s) { s.hasBpm = on; if (on && s.bpm <= 0) s.bpm = cur; });
    };
    slider(bpm, 40, 320, 1, [this](double v) { edit("Section Tempo", [v](Section& s) { s.hasBpm = true; s.bpm = v; }); });
    row("Tempo", bpm);
    {
        juce::StringArray g;
        for (int i = 0; i < kGrooveStyleCount; ++i) g.add(grooveStyleName(static_cast<GrooveStyle>(i)));
        setupCombo(groove, g, [this](int i) { edit("Groove", [i](Section& s) { s.params.groove = static_cast<GrooveStyle>(i); }); });
        row("Groove", groove);
        juce::StringArray b;
        for (int i = 0; i < kBlastStyleCount; ++i) b.add(blastStyleName(static_cast<BlastStyle>(i)));
        setupCombo(blast, b, [this](int i) { edit("Blast Style", [i](Section& s) { s.params.blast = static_cast<BlastStyle>(i); }); });
        row("Blast beat", blast);
        juce::StringArray k;
        for (int i = 0; i < kKickPatternCount; ++i) k.add(kickPatternName(static_cast<KickPattern>(i)));
        setupCombo(kick, k, [this](int i) { edit("Kick Pattern", [i](Section& s) { s.params.kick = static_cast<KickPattern>(i); }); });
        row("Double bass", kick);
        setupCombo(cymbal, {"Auto", "Hi-Hat Closed", "Hi-Hat Open", "Ride", "Ride Bell", "China", "Crash", "Stack"},
                   [this](int i) { edit("Cymbal", [i](Section& s) { s.params.cymbal = static_cast<CymbalVoice>(i); }); });
        row("Cymbal", cymbal);
        setupCombo(cymbalRate, {"Auto", "Quarter notes", "8th notes", "16th notes"}, [this](int i) {
            const int r[] = {0, 1, 2, 4};
            edit("Cymbal Rate", [r, i](Section& s) { s.params.cymbalRate = r[i]; });
        });
        row("Cymbal rate", cymbalRate);
        juce::StringArray f;
        for (int i = 0; i < kFillStyleCount; ++i) f.add(fillStyleName(static_cast<FillStyle>(i)));
        setupCombo(fill, f, [this](int i) { edit("Fill Style", [i](Section& s) { s.params.fill = static_cast<FillStyle>(i); }); });
        row("Fill style", fill);
    }
    slider(fillBeats, 0, 8, 1, [this](double v) { edit("Fill Length", [v](Section& s) { s.params.fillPulses = static_cast<int>(v); }); });
    fillBeats.setTooltip("Length of the transition fill in beats (0 = automatic)");
    row("Fill beats", fillBeats);
    for (auto* t : {&fillAtEnd, &crashOnEntry, &locked, &ownControls}) { addAndMakeVisible(t); }
    fillAtEnd.onClick = [this] { if (!refreshing) { bool v = fillAtEnd.getToggleState(); edit("Transition Fill", [v](Section& s) { s.params.fillAtEnd = v; }); } };
    crashOnEntry.onClick = [this] { if (!refreshing) { bool v = crashOnEntry.getToggleState(); edit("Entry Crash", [v](Section& s) { s.params.crashOnEntry = v; }); } };
    locked.onClick = [this] { if (!refreshing) { bool v = locked.getToggleState(); edit("Lock", [v](Section& s) { s.locked = v; }, false); } };
    ownControls.onClick = [this] {
        if (refreshing) return;
        bool v = ownControls.getToggleState();
        auto c = state.song.settings.controls;
        edit("Section Controls", [v, c](Section& s) { s.params.hasControls = v; if (v) s.params.controls = c; });
    };
    slider(intensity, 0, 1, 0.01, [this](double v) { edit("Section Intensity", [v](Section& s) { s.params.hasControls = true; s.params.controls.intensity = v; }); });
    slider(complexity, 0, 1, 0.01, [this](double v) { edit("Section Complexity", [v](Section& s) { s.params.hasControls = true; s.params.controls.grooveComplexity = v; }); });
    slider(doubleBass, 0, 1, 0.01, [this](double v) { edit("Section Double Bass", [v](Section& s) { s.params.hasControls = true; s.params.controls.doubleBass = v; }); });
    slider(blastAmt, 0, 1, 0.01, [this](double v) { edit("Section Blasts", [v](Section& s) { s.params.hasControls = true; s.params.controls.blast = v; }); });
    row("Intensity", intensity);
    row("Complexity", complexity);
    row("Double bass", doubleBass);
    row("Blast beats", blastAmt);

    for (int op = 0; op <= static_cast<int>(VariationOp::Alternative); ++op) {
        auto* b = varButtons.add(new juce::TextButton(kVarNames[op]));
        b->onClick = [this, op] { state.applyVariation(state.selectedSection, static_cast<VariationOp>(op)); };
        addAndMakeVisible(b);
    }
    regenerate.setColour(juce::TextButton::buttonColourId, theme::accent);
    regenerate.onClick = [this] { state.regenerateSection(state.selectedSection); };
    addAndMakeVisible(regenerate);
    state.addChangeListener(this);
    refresh();
}

SectionInspector::~SectionInspector() { state.removeChangeListener(this); }

void SectionInspector::setupCombo(juce::ComboBox& c, const juce::StringArray& items, std::function<void(int)> apply) {
    c.addItemList(items, 1);
    c.onChange = [this, &c, apply] { if (!refreshing && c.getSelectedItemIndex() >= 0) apply(c.getSelectedItemIndex()); };
}

void SectionInspector::edit(const juce::String& name, const std::function<void(Section&)>& fn, bool regen) {
    if (!state.hasSection()) return;
    const int i = state.selectedSection;
    state.perform(name, [i, fn, regen](Song& s) {
        fn(s.sections[static_cast<size_t>(i)]);
        if (regen) {
            Generator::generateSection(s, static_cast<size_t>(i));
            if (i > 0 && !s.sections[static_cast<size_t>(i - 1)].locked) Generator::generateSection(s, static_cast<size_t>(i - 1));
        }
    });
}

void SectionInspector::refresh() {
    refreshing = true;
    const bool has = state.hasSection();
    for (int i = 0; i < getNumChildComponents(); ++i) getChildComponent(i)->setEnabled(has);
    if (has) {
        const auto& sec = state.song.sections[static_cast<size_t>(state.selectedSection)];
        title.setText(juce::String(state.selectedSection + 1) + ". " + sectionTypeName(sec.type), juce::dontSendNotification);
        summary.setText(juce::String(sec.summary), juce::dontSendNotification);
        juce::String rep = juce::String(sec.hits.size()) + " notes";
        if (sec.lastReport.limbsReassigned || sec.lastReport.notesDropped || sec.lastReport.hatsMovedToRide)
            rep << " · physical fixes: " << sec.lastReport.limbsReassigned << " re-stuck, " << sec.lastReport.notesDropped << " dropped";
        report.setText(rep, juce::dontSendNotification);
        type.setSelectedItemIndex(static_cast<int>(sec.type), juce::dontSendNotification);
        bars.setValue(sec.bars, juce::dontSendNotification);
        bpmOverride.setToggleState(sec.hasBpm, juce::dontSendNotification);
        bpm.setValue(sec.hasBpm ? sec.bpm : state.song.settings.bpm, juce::dontSendNotification);
        bpm.setEnabled(sec.hasBpm);
        groove.setSelectedItemIndex(static_cast<int>(sec.params.groove), juce::dontSendNotification);
        blast.setSelectedItemIndex(static_cast<int>(sec.params.blast), juce::dontSendNotification);
        kick.setSelectedItemIndex(static_cast<int>(sec.params.kick), juce::dontSendNotification);
        cymbal.setSelectedItemIndex(static_cast<int>(sec.params.cymbal), juce::dontSendNotification);
        const int rate = sec.params.cymbalRate;
        cymbalRate.setSelectedItemIndex(rate == 0 ? 0 : rate == 1 ? 1 : rate == 2 ? 2 : 3, juce::dontSendNotification);
        fill.setSelectedItemIndex(static_cast<int>(sec.params.fill), juce::dontSendNotification);
        fillBeats.setValue(sec.params.fillPulses, juce::dontSendNotification);
        fillAtEnd.setToggleState(sec.params.fillAtEnd, juce::dontSendNotification);
        crashOnEntry.setToggleState(sec.params.crashOnEntry, juce::dontSendNotification);
        locked.setToggleState(sec.locked, juce::dontSendNotification);
        ownControls.setToggleState(sec.params.hasControls, juce::dontSendNotification);
        const auto& c = sec.params.hasControls ? sec.params.controls : state.song.settings.controls;
        intensity.setValue(c.intensity, juce::dontSendNotification);
        complexity.setValue(c.grooveComplexity, juce::dontSendNotification);
        doubleBass.setValue(c.doubleBass, juce::dontSendNotification);
        blastAmt.setValue(c.blast, juce::dontSendNotification);
        for (auto* s : {&intensity, &complexity, &doubleBass, &blastAmt}) s->setEnabled(sec.params.hasControls);
    } else {
        title.setText("No section", juce::dontSendNotification);
        summary.setText({}, juce::dontSendNotification);
        report.setText({}, juce::dontSendNotification);
    }
    refreshing = false;
}

void SectionInspector::paint(juce::Graphics& g) {
    g.fillAll(theme::glassPanel);
    g.setColour(theme::outline);
    g.fillRect(0, 0, 1, getHeight());
}

void SectionInspector::resized() {
    auto r = getLocalBounds().reduced(12, 8);
    title.setBounds(r.removeFromTop(22));
    summary.setBounds(r.removeFromTop(18));
    report.setBounds(r.removeFromTop(16));
    r.removeFromTop(6);
    auto place = [&](juce::Label* l, juce::Component* c) {
        auto row = r.removeFromTop(26);
        if (l->getText().isEmpty()) { l->setBounds({}); c->setBounds(row.reduced(0, 2)); }
        else { l->setBounds(row.removeFromLeft(84)); c->setBounds(row.reduced(0, 2)); }
        r.removeFromTop(2);
    };
    size_t k = 0;
    // Type, bars, own tempo, tempo, groove, blast, kick, cymbal, rate, fill, fill beats
    for (; k < 11 && k < layoutRows.size(); ++k) place(layoutRows[k].first, layoutRows[k].second);
    auto toggles = r.removeFromTop(24);
    fillAtEnd.setBounds(toggles.removeFromLeft(toggles.getWidth() / 2));
    crashOnEntry.setBounds(toggles);
    toggles = r.removeFromTop(24);
    locked.setBounds(toggles.removeFromLeft(toggles.getWidth() / 2));
    ownControls.setBounds(toggles);
    for (; k < layoutRows.size(); ++k) place(layoutRows[k].first, layoutRows[k].second);
    r.removeFromTop(6);
    regenerate.setBounds(r.removeFromTop(30));
    r.removeFromTop(6);
    const int cols = 2;
    const int bw = (r.getWidth() - 6) / cols;
    for (int i = 0; i < varButtons.size(); ++i) {
        const int rowI = i / cols, col = i % cols;
        varButtons[i]->setBounds(r.getX() + col * (bw + 6), r.getY() + rowI * 30, bw, 26);
    }
}
