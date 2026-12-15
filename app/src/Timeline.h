#pragma once
// Arrangement timeline: sections as blocks; select, reorder by dragging, resize, insert, duplicate,
// delete, lock and regenerate from the context menu.
#include <juce_gui_extra/juce_gui_extra.h>

#include "AppState.h"

class Timeline : public juce::Component, private juce::ChangeListener {
public:
    explicit Timeline(AppState& s);
    ~Timeline() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void setPlayhead(mdm::Tick t) { if (t != playhead) { playhead = t; repaint(); } }
    std::function<void(mdm::Tick)> onSeek;

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override { repaint(); }
    juce::Rectangle<float> blockBounds(int i) const;
    int indexAt(juce::Point<float> p) const;
    float xForTick(mdm::Tick t) const;
    void showMenu(int index);
    void addMenu(juce::PopupMenu& m, int insertAt);

    AppState& state;
    juce::TextButton addButton{"+ Section"};
    mdm::Tick playhead = -1;
    int dragIndex = -1;
    int dropIndex = -1;
    bool resizing = false;
    int resizeStartBars = 0;
    int resizeBars = 0;
    float dragStartX = 0;
};
