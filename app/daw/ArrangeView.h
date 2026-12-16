#pragma once
// Arrangement: ruler with loop range, track headers and event lanes with the Studio One style
// tools (Arrow, Range, Split, Eraser, Paint, Mute, Listen), file drop in and MIDI drag out.
#include <juce_gui_extra/juce_gui_extra.h>

#include "Session.h"

namespace daw {

// Editing state shared by the arrangement, the toolbar and the key commands. Tools, snapping,
// mouse modifiers and key commands follow Studio One (see docs/STUDIO.md).
struct ArrangeState {
    enum class Tool { Arrow, Range, Split, Eraser, Paint, Mute, Bend, Listen };
    Tool tool = Tool::Arrow;
    double pxPerBeat = 28;
    double scroll = 0;       // first visible beat
    int rowH = 76;           // track height (Shift+E / Shift+W, Ctrl + mouse wheel)
    double snap = 1;         // grid in beats
    bool snapOn = true;      // N: snap events, ranges, splits and the playhead to the grid
    bool snapToClips = true; // also snap to event edges on every track, the playhead and loop points
    bool autoscroll = true;  // F: follow the playhead
    int selTrack = -1, selClip = -1;                 // focused event
    std::vector<std::pair<int, int>> selection;      // all selected events (track, index)
    std::vector<std::pair<int, Clip>> clipboard;     // copied events: (track offset, event with start relative to the first)
    double clipboardOrigin = -1;                     // where the copied events started (Paste at Original Position)
    int clipboardTrack = 0;
    struct Range { bool active = false; double start = 0, end = 0; int firstTrack = 0, lastTrack = 0; } range;  // Range tool selection
    std::function<bool(const juce::KeyPress&)> handleKey;
    std::function<void()> duplicate;
    std::function<void(double beat)> paste;
    std::function<void()> toolChanged;
    std::function<void(int track, int clip)> openClip;  // double-click a MIDI part
    std::function<void(int track)> openGenerator;
    std::function<void(int track)> chooseInstrument;
    std::function<void(int track)> trackMenu;
    std::function<void()> repaintAll;
    static const char* toolName(Tool t);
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
    static constexpr int kHeaderW = 230, kRulerH = 28;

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
    double lastPlayhead = -1;
public:
    void zoomFull();
    void zoomToRange(double a, double b);
    void scrollToTrack(int track);
};

}  // namespace daw
