#pragma once
// MIDI clip editor: draw, move, resize and delete notes; velocity with the mouse wheel or the
// velocity lane; GM drum names on the keyboard for drum tracks; audition on click.
#include <juce_gui_extra/juce_gui_extra.h>

#include "Session.h"

namespace daw {

class PianoRoll : public juce::Component {
public:
    explicit PianoRoll(Session& s);
    void setClip(int track, int clip);
    int track() const { return ti; }
    int clipIndex() const { return ci; }
    void setExpandable(bool canExpand) { expandBtn.setVisible(canExpand); }
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed(const juce::KeyPress&) override;
    std::function<void()> onClose;
    std::function<void()> onExpand;

private:
    Clip* clip();
    void commit();
    float xOf(double beat) const;
    double beatAt(float x) const;
    float yOf(int note) const;
    int noteAt(float y) const;
    int hitNote(juce::Point<float> p, bool& edge) const;
    juce::Rectangle<int> gridArea() const;
    juce::Rectangle<int> velArea() const;
    bool drumNames() const;

    Session& session;
    int ti = -1, ci = -1;
    Clip working;
    double pxPerBeat = 80, scroll = 0, snap = 0.25;
    int topNote = 84;
    float rowH = 12;
    std::vector<int> selection;
    enum class Drag { None, Move, Resize, Velocity, Band } drag = Drag::None;
    std::vector<MidiNote> dragStart;
    juce::Point<float> anchor;
    juce::Rectangle<float> band;
    juce::ComboBox gridBox;
    juce::TextButton closeBtn{"Close"}, expandBtn{"Expand"}, snapBtn{"Snap"};
    bool snapOn = true;
    double effectiveSnap() const { return snapOn ? snap : 1.0 / 64; }
    juce::Label title;
    int lastLength = 1;
};

}  // namespace daw
