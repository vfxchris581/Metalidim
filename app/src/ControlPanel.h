#pragma once
// Left panel: song settings, drummer controls, humanization, kit configuration and presets.
#include <juce_gui_extra/juce_gui_extra.h>

#include "AppState.h"

class ControlPanel : public juce::Component, private juce::ChangeListener {
public:
    explicit ControlPanel(AppState& s);
    ~ControlPanel() override;
    void resized() override;
    void paint(juce::Graphics&) override;
    void refresh();

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refresh(); }

    struct Row {
        juce::String heading;            // non-empty → section heading row
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<juce::Component> comp;
        std::unique_ptr<juce::Component> comp2;
        std::function<void()> refresh;
        int height = 26;
    };
    class Content : public juce::Component {
    public:
        std::vector<Row>* rows = nullptr;
        void paint(juce::Graphics&) override;
        void resized() override;
        int totalHeight() const;
    };

    void heading(const juce::String& text);
    juce::Slider& slider(const juce::String& name, double lo, double hi, double step, std::function<double()> get,
                         std::function<void(double)> set, const juce::String& tip = {});
    juce::ToggleButton& toggle(const juce::String& name, std::function<bool()> get, std::function<void(bool)> set);
    juce::ComboBox& combo(const juce::String& name, const juce::StringArray& items, std::function<int()> get,
                          std::function<void(int)> set);
    void buttons(std::vector<std::pair<juce::String, std::function<void()>>> b);
    void buildPresetRow();

    AppState& state;
    std::vector<Row> rows;
    Content content;
    juce::Viewport viewport;
    bool refreshing = false;
    double songLength = 180;
    juce::ComboBox* presetBox = nullptr;
};
