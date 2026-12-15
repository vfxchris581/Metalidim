#pragma once
// Arrangement: ruler with loop range, track headers and clip lanes (move, resize, trim,
// duplicate, delete, file drop in, MIDI drag out), and the drum generator's sections.
#include <juce_gui_extra/juce_gui_extra.h>

#include "Session.h"

namespace daw {

struct ArrangeState {
    double pxPerBeat = 28;
    double scroll = 0;       // first visible beat
    double snap = 1;         // beats (0 = off)
    int selTrack = -1, selClip = -1;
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
    static constexpr int kHeaderW = 230, kRowH = 76, kRulerH = 30;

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
    juce::Label snapLabel{"snap", "Snap"};
    double lastPlayhead = -1;
};

}  // namespace daw
