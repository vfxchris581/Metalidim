#pragma once
// Arrangement: ruler with loop range, track headers and clip lanes (move, resize, trim,
// duplicate, delete, file drop in, MIDI drag out), and the drum generator's sections.
#include <juce_gui_extra/juce_gui_extra.h>

#include "Session.h"

namespace daw {

struct ArrangeState {
    enum class Tool { Select, Razor, Pencil, Eraser, Mute, Glue };
    Tool tool = Tool::Select;
    double pxPerBeat = 28;
    double scroll = 0;       // first visible beat
    double snap = 1;         // grid in beats
    bool snapOn = true;      // snap clips, notes and the playhead to the grid
    bool snapToClips = true; // also snap to clip edges on every track, the playhead and loop points
    int selTrack = -1, selClip = -1;                 // primary selection
    std::vector<std::pair<int, int>> selection;      // all selected clips (track, index)
    std::vector<std::pair<int, Clip>> clipboard;     // copied clips: (track offset, clip with start relative to the first)
    std::function<bool(const juce::KeyPress&)> handleKey;
    std::function<void()> duplicate;
    std::function<void(double beat)> paste;
    std::function<void()> toolChanged;
    std::function<void(bool)> setInspector;   // toolbar "Inspector" button
    bool inspectorOn = true;
    std::function<void(int track, int clip)> openClip;  // double-click a MIDI clip
    std::function<void(int track)> openGenerator;
    std::function<void(int track)> chooseInstrument;
    std::function<void(int track)> trackMenu;
    std::function<void()> repaintAll;
};

class ArrangeView : public juce::Component, private juce::ChangeListener, private juce::Timer, private juce::ScrollBar::Listener {
public:
    ArrangeView(Session& s, ArrangeState& st);
    ~ArrangeView() override;
    void resized() override;
    void paint(juce::Graphics&) override;
    void refresh();
    void zoom(double factor);

    class Ruler;
    class Content;
    class Header;
    static constexpr int kHeaderW = 230, kRowH = 76, kRulerH = 28;

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refresh(); }
    void timerCallback() override;
    void scrollBarMoved(juce::ScrollBar*, double) override;
    Session& session;
    ArrangeState& state;
    std::unique_ptr<Ruler> ruler;
    std::unique_ptr<Content> content;
    juce::Viewport viewport;
    juce::ScrollBar hbar{false};
    juce::Slider zoomSlider;
    juce::ComboBox snapBox;
    juce::TextButton toolBtns[6], snapBtn{"Snap"}, magnetBtn{"Snap to clips"}, splitBtn{"Split"}, inspectorBtn{"Inspector"};
    juce::Label zoomLabel{"zoom", "Zoom"};
public:
    void updateTools();
    static constexpr int kToolH = 34;
    double lastPlayhead = -1;
};

}  // namespace daw
