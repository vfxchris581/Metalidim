#pragma once
// Sample kit editor: import a folder (auto-mapped by file name), assign or drag-and-drop samples
// onto each drum, set gain/pan/tune/decay, test each drum, and save/open kits (.mdmkit).
#include <juce_gui_extra/juce_gui_extra.h>

#include "PluginProcessor.h"

class KitEditor : public juce::Component, private juce::ListBoxModel, private juce::Timer {
public:
    explicit KitEditor(MetalidimProcessor& p);
    ~KitEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

    // Shared helpers (also used by the top bar's kit menu).
    static juce::File kitsDir();
    static juce::Array<juce::File> userKits();
    static bool importFolder(MetalidimProcessor& p, const juce::File& folder, juce::String& report);
    static bool openKitFile(MetalidimProcessor& p, const juce::File& f, juce::String& error);

private:
    class Row;
    int getNumRows() override { return mdm::kArticulationCount; }
    void paintListBoxItem(int, juce::Graphics&, int, int, bool) override {}
    juce::Component* refreshComponentForRow(int row, bool, juce::Component* existing) override;
    void timerCallback() override;
    void apply(const mdm::SampleKitDef& def);   // push edits to the processor (fast: samples are reused)
    void assignFiles(mdm::Articulation a, const juce::StringArray& files);
    void saveKit(bool askForFile);
    void refresh();

    MetalidimProcessor& proc;
    mdm::SampleKitDef def;
    juce::TextEditor nameEditor;
    juce::TextButton importBtn{"Import Folder..."}, openBtn{"Open Kit..."}, saveBtn{"Save Kit"}, saveAsBtn{"Save As..."},
        newBtn{"New Empty Kit"};
    juce::ToggleButton useKit{"Play this kit"}, fillGaps{"Fill missing drums with the built-in kit"};
    juce::Slider room;
    juce::Label roomLabel{"room", "Built-in room"};
    juce::Label status, help;
    juce::ListBox list;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String lastStatus;
};
