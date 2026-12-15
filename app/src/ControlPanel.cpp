#include "ControlPanel.h"

#include "Theme.h"
#include "metalidim/Genre.h"

using namespace mdm;

ControlPanel::ControlPanel(AppState& appState) : state(appState) {
    content.rows = &rows;
    viewport.setViewedComponent(&content, false);
    viewport.setScrollBarsShown(true, false);
    addAndMakeVisible(viewport);

    auto S = [this]() -> GenerationSettings& { return state.song.settings; };

    heading("SONG");
    {
        juce::StringArray genres;
        for (int i = 0; i < kGenreCount; ++i) genres.add(genreName(static_cast<Genre>(i)));
        combo("Genre", genres, [S] { return static_cast<int>(S().genre); }, [this, S](int i) {
            S().genre = static_cast<Genre>(i);
            S().bpm = genreProfile(S().genre).bpmDefault;
            state.settingsChanged();
        });
    }
    slider("Tempo (BPM)", 40, 320, 1, [S] { return S().bpm; }, [S](double v) { S().bpm = v; });
    {
        juce::StringArray nums;
        for (int i = 1; i <= 17; ++i) nums.add(juce::String(i));
        combo("Beats per bar", nums, [S] { return S().timeSig.num - 1; }, [S](int i) { S().timeSig.num = i + 1; });
        combo("Beat unit", {"2", "4", "8", "16"}, [S] {
            switch (S().timeSig.den) { case 2: return 0; case 8: return 2; case 16: return 3; default: return 1; }
        }, [S](int i) { const int d[] = {2, 4, 8, 16}; S().timeSig.den = d[i]; });
    }
    combo("Drummer skill", {"Intermediate", "Advanced", "Professional", "Extreme Technical"},
          [S] { return static_cast<int>(S().skill); }, [S](int i) { S().skill = static_cast<SkillLevel>(i); });
    slider("Song length (s)", 20, 600, 5, [this] { return songLength; }, [this](double v) { songLength = v; });
    slider("Seed", 1, 99999, 1, [S] { return static_cast<double>(S().seed % 100000); }, [S](double v) { S().seed = static_cast<uint64_t>(v); },
           "Same seed + same settings = same performance");
    buttons({{"Generate Song", [this] { state.generateNewSong(songLength); }},
             {"New Take", [this] {
                  state.song.settings.seed = static_cast<uint64_t>(juce::Random::getSystemRandom().nextInt(99999) + 1);
                  state.generateNewSong(songLength);
              }}});
    buttons({{"Regenerate All", [this] { state.regenerateAll(); }},
             {"Single Groove", [this] { state.generateSingleGroove(SectionType::Verse, 4); }}});

    heading("DRUMMER");
    auto C = [S]() -> PerformanceControls& { return S().controls; };
    slider("Intensity", 0, 1, 0.01, [C] { return C().intensity; }, [C](double v) { C().intensity = v; });
    slider("Groove complexity", 0, 1, 0.01, [C] { return C().grooveComplexity; }, [C](double v) { C().grooveComplexity = v; });
    slider("Technical difficulty", 0, 1, 0.01, [C] { return C().technicalDifficulty; }, [C](double v) { C().technicalDifficulty = v; });
    slider("Double bass", 0, 1, 0.01, [C] { return C().doubleBass; }, [C](double v) { C().doubleBass = v; });
    slider("Blast beats", 0, 1, 0.01, [C] { return C().blast; }, [C](double v) { C().blast = v; });
    slider("Snare complexity", 0, 1, 0.01, [C] { return C().snareComplexity; }, [C](double v) { C().snareComplexity = v; });
    slider("Cymbal activity", 0, 1, 0.01, [C] { return C().cymbalActivity; }, [C](double v) { C().cymbalActivity = v; });
    slider("Tom activity", 0, 1, 0.01, [C] { return C().tomActivity; }, [C](double v) { C().tomActivity = v; });

    heading("FILLS");
    slider("Fill frequency", 0, 1, 0.01, [C] { return C().fillFrequency; }, [C](double v) { C().fillFrequency = v; });
    slider("Fill length", 0, 1, 0.01, [C] { return C().fillLength; }, [C](double v) { C().fillLength = v; });
    slider("Fill intensity", 0, 1, 0.01, [C] { return C().fillIntensity; }, [C](double v) { C().fillIntensity = v; });
    slider("Fill complexity", 0, 1, 0.01, [C] { return C().fillComplexity; }, [C](double v) { C().fillComplexity = v; });

    heading("HUMANIZE");
    auto H = [S]() -> HumanizeSettings& { return S().humanize; };
    slider("Humanization", 0, 1, 0.01, [H] { return H().amount; }, [H](double v) { H().amount = v; });
    slider("Tightness", 0, 1, 0.01, [H] { return H().tightness; }, [H](double v) { H().tightness = v; },
           "1 = perfectly quantized, 0 = loose natural performance");
    slider("Velocity variation", 0, 1, 0.01, [H] { return H().velocityVariation; }, [H](double v) { H().velocityVariation = v; });
    slider("Timing variation", 0, 1, 0.01, [H] { return H().timingVariation; }, [H](double v) { H().timingVariation = v; });
    toggle("Ghost notes", [H] { return H().ghostNotes; }, [H](bool b) { H().ghostNotes = b; });
    toggle("Flams and grace notes", [H] { return H().flams; }, [H](bool b) { H().flams = b; });
    buttons({{"Re-humanize Song", [this] {
        state.perform("Re-humanize", [](Song& s) {
            for (size_t i = 0; i < s.sections.size(); ++i) { s.sections[i].humanizeSalt++; Generator::rehumanizeSection(s, i); }
        });
    }}});

    heading("KIT");
    auto K = [S]() -> KitConfig& { return S().kit; };
    slider("Rack toms", 1, 3, 1, [K] { return K().rackToms; }, [K](double v) { K().rackToms = static_cast<int>(v); });
    slider("Floor toms", 0, 2, 1, [K] { return K().floorToms; }, [K](double v) { K().floorToms = static_cast<int>(v); });
    toggle("Double pedal", [K] { return K().doublePedal; }, [K](bool b) { K().doublePedal = b; });
    toggle("China", [K] { return K().hasChina; }, [K](bool b) { K().hasChina = b; });
    toggle("Second crash", [K] { return K().hasSecondCrash; }, [K](bool b) { K().hasSecondCrash = b; });
    toggle("Splash", [K] { return K().hasSplash; }, [K](bool b) { K().hasSplash = b; });
    toggle("Stack", [K] { return K().hasStack; }, [K](bool b) { K().hasStack = b; });
    toggle("Hi-hat drop clutch", [K] { return K().hiHatClutch; }, [K](bool b) { K().hiHatClutch = b; });
    combo("Lead foot", {"Right", "Left"}, [S] { return S().leadRightFoot ? 0 : 1; }, [S](int i) { S().leadRightFoot = i == 0; });

    heading("PRESETS");
    buildPresetRow();

    state.addChangeListener(this);
    refresh();
}

ControlPanel::~ControlPanel() { state.removeChangeListener(this); }

void ControlPanel::heading(const juce::String& text) {
    Row r;
    r.heading = text;
    r.height = 30;
    rows.push_back(std::move(r));
}

juce::Slider& ControlPanel::slider(const juce::String& name, double lo, double hi, double step, std::function<double()> get,
                                   std::function<void(double)> set, const juce::String& tip) {
    Row r;
    r.label = std::make_unique<juce::Label>(name, name);
    r.label->setFont(juce::FontOptions(12.5f));
    r.label->setColour(juce::Label::textColourId, theme::textDim);
    auto sl = std::make_unique<juce::Slider>(juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
    sl->setRange(lo, hi, step);
    sl->setTextBoxStyle(juce::Slider::TextBoxRight, false, 48, 20);
    if (tip.isNotEmpty()) sl->setTooltip(tip);
    auto* raw = sl.get();
    raw->onValueChange = [this, raw, set] {
        if (refreshing) return;
        set(raw->getValue());
        state.settingsChanged();
    };
    r.refresh = [this, raw, get] { raw->setValue(get(), juce::dontSendNotification); };
    content.addAndMakeVisible(*r.label);
    content.addAndMakeVisible(*sl);
    r.comp = std::move(sl);
    rows.push_back(std::move(r));
    return *raw;
}

juce::ToggleButton& ControlPanel::toggle(const juce::String& name, std::function<bool()> get, std::function<void(bool)> set) {
    Row r;
    auto t = std::make_unique<juce::ToggleButton>(name);
    auto* raw = t.get();
    raw->onClick = [this, raw, set] {
        if (refreshing) return;
        set(raw->getToggleState());
        state.settingsChanged();
    };
    r.refresh = [raw, get] { raw->setToggleState(get(), juce::dontSendNotification); };
    content.addAndMakeVisible(*t);
    r.comp = std::move(t);
    r.height = 24;
    rows.push_back(std::move(r));
    return *raw;
}

juce::ComboBox& ControlPanel::combo(const juce::String& name, const juce::StringArray& items, std::function<int()> get,
                                    std::function<void(int)> set) {
    Row r;
    r.label = std::make_unique<juce::Label>(name, name);
    r.label->setFont(juce::FontOptions(12.5f));
    r.label->setColour(juce::Label::textColourId, theme::textDim);
    auto c = std::make_unique<juce::ComboBox>(name);
    c->addItemList(items, 1);
    auto* raw = c.get();
    raw->onChange = [this, raw, set] {
        if (refreshing || raw->getSelectedItemIndex() < 0) return;
        set(raw->getSelectedItemIndex());
        state.settingsChanged();
    };
    r.refresh = [raw, get] { raw->setSelectedItemIndex(get(), juce::dontSendNotification); };
    content.addAndMakeVisible(*r.label);
    content.addAndMakeVisible(*c);
    r.comp = std::move(c);
    rows.push_back(std::move(r));
    return *raw;
}

void ControlPanel::buttons(std::vector<std::pair<juce::String, std::function<void()>>> b) {
    Row r;
    r.height = 32;
    auto a = std::make_unique<juce::TextButton>(b[0].first);
    a->onClick = b[0].second;
    content.addAndMakeVisible(*a);
    r.comp = std::move(a);
    if (b.size() > 1) {
        auto c = std::make_unique<juce::TextButton>(b[1].first);
        c->onClick = b[1].second;
        content.addAndMakeVisible(*c);
        r.comp2 = std::move(c);
    }
    if (b[0].first == "Generate Song") static_cast<juce::TextButton*>(r.comp.get())->setColour(juce::TextButton::buttonColourId, theme::accent);
    rows.push_back(std::move(r));
}

void ControlPanel::buildPresetRow() {
    Row r;
    auto c = std::make_unique<juce::ComboBox>("Presets");
    c->setTextWhenNothingSelected("Load preset...");
    presetBox = c.get();
    presetBox->onChange = [this] {
        if (refreshing || presetBox->getSelectedItemIndex() < 0) return;
        if (!state.loadPreset(presetBox->getText()))
            juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Preset", state.lastError);
    };
    r.refresh = [this] {
        const auto names = state.presetNames();
        const auto cur = presetBox->getText();
        presetBox->clear(juce::dontSendNotification);
        presetBox->addItemList(names, 1);
        const int idx = names.indexOf(cur);
        if (idx >= 0) presetBox->setSelectedItemIndex(idx, juce::dontSendNotification);
    };
    content.addAndMakeVisible(*c);
    r.comp = std::move(c);
    rows.push_back(std::move(r));
    buttons({{"Save Preset...", [this] {
                 auto* w = new juce::AlertWindow("Save Preset", "Name for these generation settings:", juce::MessageBoxIconType::NoIcon);
                 w->addTextEditor("name", presetBox->getText().isEmpty() ? juce::String(genreName(state.song.settings.genre)) : presetBox->getText());
                 w->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
                 w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
                 w->enterModalState(true, juce::ModalCallbackFunction::create([this, w](int result) {
                     if (result == 1) {
                         auto name = w->getTextEditorContents("name").trim();
                         if (name.isNotEmpty() && state.savePreset(name)) { refresh(); presetBox->setText(name, juce::dontSendNotification); }
                     }
                 }), true);
             }},
             {"Delete Preset", [this] {
                 if (presetBox->getText().isNotEmpty()) { state.deletePreset(presetBox->getText()); presetBox->setText({}, juce::dontSendNotification); refresh(); }
             }}});
}

void ControlPanel::refresh() {
    refreshing = true;
    for (auto& r : rows) if (r.refresh) r.refresh();
    refreshing = false;
}

void ControlPanel::paint(juce::Graphics& g) { g.fillAll(theme::glassPanel); }

void ControlPanel::resized() {
    viewport.setBounds(getLocalBounds());
    content.setSize(getWidth() - viewport.getScrollBarThickness(), content.totalHeight());
}

int ControlPanel::Content::totalHeight() const {
    int h = 8;
    for (auto& r : *rows) h += r.height + 2;
    return h + 12;
}

void ControlPanel::Content::paint(juce::Graphics& g) {
    int y = 8;
    for (auto& r : *rows) {
        if (r.heading.isNotEmpty()) {
            g.setColour(theme::accent);
            g.setFont(juce::FontOptions(12.0f, juce::Font::bold));
            g.drawText(r.heading, 12, y + 8, getWidth() - 24, 16, juce::Justification::left);
            g.setColour(theme::outline);
            g.fillRect(12, y + r.height - 3, getWidth() - 24, 1);
        }
        y += r.height + 2;
    }
}

void ControlPanel::Content::resized() {
    int y = 8;
    const int w = getWidth();
    for (auto& r : *rows) {
        juce::Rectangle<int> b(12, y, w - 24, r.height);
        if (r.label && r.comp) {
            r.label->setBounds(b.removeFromLeft(118));
            r.comp->setBounds(b);
        } else if (r.comp && r.comp2) {
            r.comp->setBounds(b.removeFromLeft(b.getWidth() / 2 - 3).reduced(0, 2));
            b.removeFromLeft(6);
            r.comp2->setBounds(b.reduced(0, 2));
        } else if (r.comp) {
            r.comp->setBounds(b.reduced(0, 1));
        }
        y += r.height + 2;
    }
}
