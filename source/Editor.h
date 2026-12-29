// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Nola Drift
#pragma once
#include "Processor.h"

// Nola's machine: her FM-1 from a photograph (assets/panel.png), with a live screen, knobs that turn and lights that glow.
// Everything is laid out in the picture's pixels (2140 x 1434) and scaled as one.
class Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Editor (Processor&);
    ~Editor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    bool keyStateChanged (bool) override;
    void focusLost (FocusChangeType) override;
    void timerCallback() override;                      // follows the synth: refreshes what has changed
    static char letterOf (int key);                     // the computer key that plays it (the app), 0 none

    static constexpr int W = 2140, H = 1434;

private:
    struct Backdrop : juce::Component
    {
        Backdrop();
        void paint (juce::Graphics&) override;
        juce::Image image;
    };
    // the live part: one layer over the picture, so a glow can spill past its key
    struct Lights : juce::Component
    {
        explicit Lights (Editor& e) : ed (e) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics&) override;
        Editor& ed;
    };
    struct Knob : juce::Component, juce::SettableTooltipClient
    {
        Knob (Editor&, int index);
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        void move (float clicks);
        Editor& ed; const int index; float angle = 0, left = 0; juce::Point<float> from;
    };
    struct Pad : juce::Component, juce::SettableTooltipClient
    {
        Pad (Editor&, int button);
        void mouseDown (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        Editor& ed; const int button; bool down = false, latched = false;
    };
    struct Keys : juce::Component
    {
        explicit Keys (Editor&);
        void mouseDown (const juce::MouseEvent& e) override { at (e); }
        void mouseDrag (const juce::MouseEvent& e) override { at (e); }
        void mouseUp (const juce::MouseEvent&) override;
        void at (const juce::MouseEvent&);
        Editor& ed;
    };
    struct Word : juce::Component, juce::SettableTooltipClient      // a setting said in words: a click changes it
    {
        Word (Editor& e, const juce::String& t) : ed (e) { setTooltip (t); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent& e) override { if (getLocalBounds().contains (e.getPosition()) && onClick) onClick(); }
        Editor& ed; juce::String text; bool on = false; std::function<void()> onClick;
    };

    void sendButtons();
    juce::Font font (float size) const;
    juce::Rectangle<int> place (float cx, float cy, float w, float h) const;    // centre and size in the picture -> here
    float scale() const { return (float) getWidth() / W; }
    static juce::Point<float> knobAt (int), padAt (int);
    static juce::Rectangle<float> keyAt (int);

    Processor& pr;
    juce::Typeface::Ptr face;
    Backdrop backdrop;
    juce::OwnedArray<Knob> knobs;
    juce::OwnedArray<Pad> pads;
    Keys keys;
    Lights lights { *this };
    Word follow, channels;
    juce::TooltipWindow tips { this, 900 };

    juce::Image screen { juce::Image::RGB, 720, 720, true };
    juce::uint32 draws = 0xFFFFFFFFu, litButtons = 0, litKeys = 0;
    int mouseKey = -1;
    const bool typing;                                  // the app: the computer's keyboard plays. In a host it is the host's
    juce::uint32 typed = 0, typedButtons = 0;
    void sendKeys();
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Editor)
};
