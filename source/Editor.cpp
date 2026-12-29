// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Nola Drift
#include "Editor.h"
#include "BinaryData.h"

namespace
{
    const juce::Colour ground { 0xFF09070C }, bone { 0xFFDED5E6 }, lilac { 0xFFB5A6CE }, rose { 0xFFEC707E }, dim { 0xFFBEB3CB }, slit { 0xFF7E738C }, quiet { 0xFFA99FBB };
    constexpr float px (float x) { return 70.0f + x * 4.0f / 3.0f; }        // the photograph's own grid
    constexpr float py (float y) { return 170.0f + y * 4.0f / 3.0f; }
    const char* const knobNames[8] = { "MASTER", "SELECT", "PRESETS", "ALGORITHM", "KNOB 1", "KNOB 2", "KNOB 3", "KNOB 4" };
    const char* const knobTips[8] = { "Volume", "Tempo", "The sound of the voice picked", "Picks the voice, 1 to 4", "The first box on the screen", "The second box on the screen", "The third box on the screen", "The fourth box on the screen" };
    const Engine::Knob knobIds[8] = { Engine::numKnobs, Engine::SELECT, Engine::PRESETS, Engine::ALGORITHM, Engine::KNOB1, Engine::KNOB2, Engine::KNOB3, Engine::KNOB4 };
    const char* const padNames[Engine::numButtons] = { "FX", "SCL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ", "PLAY", "REC", "OCT \xe2\x88\x92", "OCT +" };
    bool black (int k) { const int s = (k + 5) % 12; return s == 1 || s == 3 || s == 6 || s == 8 || s == 10; }   // key 0 is an F
}

// The letters lie as the keys do: A S D F .. the white ones from the left, the row above them the black ones between
char Editor::letterOf (int k)
{
    static const char l[] = "AWSEDRFGYHUJKOLP;['";
    return k >= 0 && k < (int) sizeof l - 1 ? l[k] : 0;
}

Editor::Editor (Processor& p) : AudioProcessorEditor (p), pr (p),
    face (juce::Typeface::createSystemTypefaceFor (BinaryData::InterSemiBoldsubset_otf, BinaryData::InterSemiBoldsubset_otfSize)),
    keys (*this),
    follow (*this, "On: your song sets the tempo and starts and stops the sequencer. Off: the synth keeps its own."),
    channels (*this, "What MIDI plays: the voice picked on the screen, or channels 1 to 4 the four voices."),
    typing (p.wrapperType == juce::AudioProcessor::wrapperType_Standalone)
{
    setWantsKeyboardFocus (typing);
    setOpaque (true);
    addAndMakeVisible (backdrop);
    addAndMakeVisible (keys);
    for (int i = 0; i < 8; ++i) addAndMakeVisible (knobs.add (new Knob (*this, i)));
    for (int i = 0; i < Engine::numButtons; ++i) addAndMakeVisible (pads.add (new Pad (*this, i)));
    addAndMakeVisible (lights);
    addAndMakeVisible (follow);
    addAndMakeVisible (channels);
    follow.onClick = [this] { pr.follow->setValueNotifyingHost (pr.follow->get() ? 0.0f : 1.0f); };
    channels.onClick = [this] { pr.channels->setValueNotifyingHost (pr.channels->getIndex() == 0 ? 1.0f : 0.0f); };
    static const float start[8] = { 0, 20, 110, -70, 8, -112, -60, 30 };
    for (int i = 0; i < 8; ++i) knobs[i]->angle = start[i];
    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double) W / H);
    setResizeLimits (W / 4, H / 4, W, H);
    // open small enough that all of it is on the screen, whatever the screen: the corner makes it bigger
    float s = 0.5f;
    if (const auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        s = juce::jlimit (0.25f, 0.5f, juce::jmin (0.72f * (float) d->userArea.getWidth() / W, 0.72f * (float) d->userArea.getHeight() / H));
    setSize (juce::roundToInt (W * s), juce::roundToInt (H * s));
    timerCallback();
    startTimerHz (60);
}
Editor::~Editor()
{
    pr.with ([] (Engine& e) { e.buttons (0); e.keys (0); });
}

juce::Font Editor::font (float size) const { return juce::Font (juce::FontOptions (face).withHeight (size)); }
juce::Rectangle<int> Editor::place (float cx, float cy, float w, float h) const
{
    const float s = scale();
    return juce::Rectangle<float> ((cx - w / 2) * s, (cy - h / 2) * s, w * s, h * s).toNearestInt();
}
juce::Point<float> Editor::knobAt (int i)
{
    static const float at[8][2] = { { 131, 148 }, { 291, 148 }, { 126, 307 }, { 291, 307 }, { 853, 148 }, { 1019, 148 }, { 1185, 148 }, { 1351, 148 } };
    return { px (at[i][0]), py (at[i][1]) };
}
juce::Point<float> Editor::padAt (int i)
{
    static const float xs[6] = { 874, 967, 1060, 1153, 1246, 1341 };
    if (i >= Engine::OCTDN) return { px (i == Engine::OCTDN ? 150.0f : 267.0f), py (436) };
    const float x = xs[i % 6];
    return { px (x), py ((i < 6 ? 311.0f : 406.0f) - (x - 874.0f) * 0.006f) };
}
juce::Rectangle<float> Editor::keyAt (int k)            // a key's own outline
{
    static const float bx[11] = { 163, 249, 334, 505, 589, 758, 842, 926, 1094, 1178, 1349 };
    int w = 0, b = 0;
    for (int i = 0; i < k; ++i) (black (i) ? b : w)++;
    const float x = black (k) ? bx[b] : 118.0f + (float) w * 84.8f;
    const float y = black (k) ? 616.0f - (float) b * 0.7f : 765.0f - (float) w * 0.6f;
    return juce::Rectangle<float> (px (x) - 47.0f, py (y) - (black (k) ? 88.0f : 90.0f), 94.0f, black (k) ? 176.0f : 180.0f);
}

void Editor::paint (juce::Graphics& g) { g.fillAll (ground); }
void Editor::resized()
{
    backdrop.setBounds (getLocalBounds());
    lights.setBounds (getLocalBounds());
    for (int i = 0; i < 8; ++i) knobs[i]->setBounds (place (knobAt (i).x, knobAt (i).y, 130, 130));
    for (int i = 0; i < Engine::numButtons; ++i) pads[i]->setBounds (place (padAt (i).x, padAt (i).y, i >= Engine::OCTDN ? 150.0f : 118.0f, i >= Engine::OCTDN ? 92.0f : 118.0f));
    keys.setBounds (place (px (752), py (690), 1860, 450));
    follow.setBounds (place (1620, 93, 250, 60));
    channels.setBounds (place (1905, 93, 300, 60));
}

void Editor::timerCallback()
{
    pr.idle();
    if (typing && isShowing() && ! hasKeyboardFocus (true))         // the app listens to the keyboard from the start
        if (auto* top = getTopLevelComponent(); top->getPeer() != nullptr && top->getPeer()->isFocused() && juce::Component::getCurrentlyModalComponent() == nullptr)
            grabKeyboardFocus();
    juce::uint32 d, b, k;
    pr.with ([&] (Engine& e)
    {
        d = e.screenDraws(); b = e.litButtons(); k = e.litKeys();
        if (d == draws) return;
        const auto* s = e.screen();
        juce::Image::BitmapData to (screen, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < 240; ++y)
        {
            for (int x = 0; x < 240; ++x)
            {
                const auto v = juce::ByteOrder::swap (s[y * 240 + x]);
                const juce::Colour c ((juce::uint8) ((v >> 11) * 255 / 31), (juce::uint8) (((v >> 5) & 63) * 255 / 63), (juce::uint8) ((v & 31) * 255 / 31));
                for (int i = 0; i < 3; ++i) to.setPixelColour (x * 3 + i, y * 3, c);
            }
            for (int i = 1; i < 3; ++i) std::memcpy (to.getLinePointer (y * 3 + i), to.getLinePointer (y * 3), (size_t) to.lineStride);
        }
    });
    if (d != draws) { draws = d; lights.repaint (place (831, 511, 408, 408)); }
    if (b != litButtons) { litButtons = b; lights.repaint (place (1548, 646, 860, 320)); lights.repaint (place (350, 752, 340, 130)); }
    if (k != litKeys) { litKeys = k; lights.repaint (keys.getBounds().expanded (8)); }
    knobs[0]->angle = -140.0f + 280.0f * pr.level->get();
    if (knobs[0]->angle != knobs[0]->left) { knobs[0]->left = knobs[0]->angle; lights.repaint (knobs[0]->getBounds()); }
    auto say = [] (Word& w, const juce::String& t, bool on) { if (w.text != t || w.on != on) { w.text = t; w.on = on; w.repaint(); } };
    say (follow, pr.follow->get() ? "Follows the song" : "Own tempo", pr.follow->get());
    say (channels, pr.channels->getIndex() == 0 ? "MIDI: one voice" : "MIDI: four voices", pr.channels->getIndex() != 0);
}
void Editor::sendKeys()
{
    const juce::uint32 m = typed | (mouseKey < 0 ? 0u : 1u << mouseKey);
    pr.with ([m] (Engine& e) { e.keys (m); });
    lights.repaint (keys.getBounds().expanded (8));
}
bool Editor::keyStateChanged (bool)
{
    if (! typing) return false;
    juce::uint32 k = 0, b = 0;
    auto down = [] (int c) { return juce::KeyPress::isKeyCurrentlyDown (c); };
    const auto mods = juce::ModifierKeys::currentModifiers;
    if (! mods.isCommandDown() && ! mods.isCtrlDown() && ! mods.isAltDown())
    {
        for (int i = 0; i < Engine::numKeys; ++i)
            if (const char c = letterOf (i); c != 0 && (down (c) || down (juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) c)))) k |= 1u << i;
        auto button = [&] (int c, int id) { if (down (c) || down (juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) c))) b |= 1u << id; };
        button (juce::KeyPress::spaceKey, Engine::PLAY);
        button (juce::KeyPress::returnKey, Engine::REC);
        button (juce::KeyPress::escapeKey, Engine::HOME);
        button ('Z', Engine::OCTDN);
        button ('X', Engine::OCTUP);
    }
    if (k != typed) { typed = k; sendKeys(); }
    if (b != typedButtons) { typedButtons = b; sendButtons(); lights.repaint(); }
    return k != 0 || b != 0;
}
bool Editor::keyPressed (const juce::KeyPress& p)
{
    if (! typing || p.getModifiers().isCommandDown() || p.getModifiers().isCtrlDown() || p.getModifiers().isAltDown()) return false;
    const int c = p.getKeyCode();
    if (c == juce::KeyPress::upKey || c == juce::KeyPress::downKey) { knobs[2]->move (c == juce::KeyPress::upKey ? -1.0f : 1.0f); return true; }
    if (c >= '1' && c <= '4')
    {
        const int now = pr.with ([] (Engine& e) { return e.voice(); });
        if (c - '1' != now) knobs[3]->move ((float) (c - '1' - now));
        return true;
    }
    if (c == juce::KeyPress::spaceKey || c == juce::KeyPress::returnKey || c == juce::KeyPress::escapeKey) return true;
    const auto u = (char) juce::CharacterFunctions::toUpperCase ((juce::juce_wchar) c);
    if (u == 'Z' || u == 'X') return true;
    for (int i = 0; i < Engine::numKeys; ++i) if (letterOf (i) != 0 && letterOf (i) == u) return true;
    return false;
}
void Editor::focusLost (FocusChangeType)
{
    if (typed != 0) { typed = 0; sendKeys(); }
    if (typedButtons != 0) { typedButtons = 0; sendButtons(); lights.repaint(); }
}
void Editor::sendButtons()
{
    juce::uint32 m = typedButtons;
    for (auto* p : pads) if (p->down || p->latched) m |= 1u << p->button;
    pr.with ([m] (Engine& e) { e.buttons (m); });
}

Editor::Backdrop::Backdrop() : image (juce::ImageFileFormat::loadFrom (BinaryData::panel_png, BinaryData::panel_pngSize))
{
    setInterceptsMouseClicks (false, false);
    setBufferedToImage (true);
    setOpaque (true);
}
void Editor::Backdrop::paint (juce::Graphics& g)
{
    g.fillAll (ground);
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (image, getLocalBounds().toFloat());
    const float s = (float) getWidth() / W;
    if (auto* e = findParentComponentOfClass<Editor>())
    {
        g.addTransform (juce::AffineTransform::scale (s));
        g.setColour (quiet);
        g.setFont (e->font (34.0f));
        g.drawText (juce::String::fromUTF8 ("Play with Nola\xe2\x80\x99s machine"), 640, 63, 640, 64, juce::Justification::centredLeft);
    }
}

void Editor::Lights::paint (juce::Graphics& g)
{
    g.addTransform (juce::AffineTransform::scale (ed.scale()));
    const auto clip = g.getClipBounds().toFloat();
    const juce::Rectangle<float> scr (561, 311, 400, 400);
    if (clip.intersects (scr))
    {
        juce::Graphics::ScopedSaveState s (g);
        juce::Path p; p.addRoundedRectangle (scr.translated (70, 0).withX (631), 10.0f);
        g.reduceClipRegion (p);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (ed.screen, scr.withX (631));
    }
    for (int i = 0; i < 8; ++i)
    {
        const auto c = Editor::knobAt (i);
        if (! clip.intersects (juce::Rectangle<float> (130, 130).withCentre (c))) continue;
        const float a = juce::degreesToRadians (ed.knobs[i]->angle);
        g.setColour (bone);
        g.drawLine ({ c.getPointOnCircumference (15.0f, a), c.getPointOnCircumference (31.0f, a) }, 4.2f);
    }
    auto glow = [&] (juce::Rectangle<float> r, juce::Colour c)
    {
        for (int i = 6; i > 0; --i) { g.setColour (c.withAlpha (0.055f)); g.fillRoundedRectangle (r.expanded ((float) i * 3.2f), 4.0f + (float) i * 3.2f); }
    };
    for (int k = 0; k < Engine::numKeys; ++k)
    {
        const auto r = Editor::keyAt (k);
        if (! clip.intersects (r)) continue;
        const bool on = (ed.litKeys >> k) & 1u, press = ed.mouseKey == k || ((ed.typed >> k) & 1u);
        const float half = black (k) && k != 25 ? 28.0f : 51.0f;
        const juce::Rectangle<float> l (r.getCentreX() - 3.6f, (black (k) && k != 25 ? py (603) - (float) k * 0.35f : r.getCentreY()) - half, 7.2f, half * 2);
        if (press) { g.setColour (juce::Colours::black.withAlpha (0.18f)); g.fillRoundedRectangle (r.reduced (4), 42.0f); }
        const auto c = press ? rose : lilac;
        if (on || press) glow (l, c);
        g.setColour (on || press ? c.brighter (0.15f) : slit);
        g.fillRoundedRectangle (l, 3.6f);
        if (ed.typing && Editor::letterOf (k) != 0)
        {
            g.setColour (on || press ? c.brighter (0.2f) : quiet);
            g.setFont (ed.font (25.0f));
            g.drawText (juce::String::charToString ((juce::juce_wchar) Editor::letterOf (k)), juce::Rectangle<float> (60, 28).withCentre ({ r.getCentreX(), r.getBottom() - (black (k) ? 36.0f : 26.0f) }), juce::Justification::centred, false);
        }
    }
    g.setFont (ed.font (32.0f));
    for (int i = 0; i < Engine::numButtons; ++i)
    {
        const auto c = Editor::padAt (i);
        const juce::Rectangle<float> r = juce::Rectangle<float> (130, 60).withCentre (c);
        if (! clip.intersects (r)) continue;
        const bool on = ((ed.litButtons >> i) & 1u) || (i == Engine::PLAY && (ed.litButtons >> 14 & 1u)), held = ed.pads[i]->down || ed.pads[i]->latched || ((ed.typedButtons >> i) & 1u);
        const bool red = i == Engine::PLAY || i == Engine::REC;
        if (held) { g.setColour (juce::Colours::black.withAlpha (0.22f)); g.fillRoundedRectangle (juce::Rectangle<float> (i >= Engine::OCTDN ? 108.0f : 88.0f, i >= Engine::OCTDN ? 56.0f : 88.0f).withCentre (c), 8.0f); }
        if (on || held)
        {
            juce::Graphics::ScopedSaveState st (g);
            const auto col = red ? rose : lilac;
            g.addTransform (juce::AffineTransform::scale (1.0f, 0.72f, c.x, c.y));
            g.setGradientFill (juce::ColourGradient (col.withAlpha (0.38f), c, col.withAlpha (0.0f), c.translated (62.0f, 0), true));
            g.fillEllipse (juce::Rectangle<float> (124, 124).withCentre (c));
        }
        g.setColour (red ? (on || held ? rose.brighter (0.4f) : rose.withMultipliedSaturation (0.85f)) : on || held ? juce::Colour (0xFFEDE6F6) : dim);
        g.drawText (juce::String::fromUTF8 (padNames[i]), r, juce::Justification::centred, false);
    }
}

Editor::Knob::Knob (Editor& e, int i) : ed (e), index (i)
{
    setTitle (knobNames[i]);
    setTooltip (knobTips[i]);
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
}
void Editor::Knob::move (float clicks)
{
    if (index == 0)
    {
        ed.pr.level->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, ed.pr.level->get() + clicks * 0.02f));
        return;
    }
    left += clicks;
    const int n = (int) left;
    if (n == 0) return;
    left -= (float) n;
    angle += (float) n * 15.0f;
    ed.pr.with ([&] (Engine& e) { e.turn (knobIds[index], n); });
    ed.lights.repaint (getBounds());
}
void Editor::Knob::mouseDown (const juce::MouseEvent& e)
{
    from = e.position;
    if (index == 0) ed.pr.level->beginChangeGesture(); else left = 0;
}
void Editor::Knob::mouseDrag (const juce::MouseEvent& e)
{
    e.source.enableUnboundedMouseMovement (true);
    const float d = (e.position.x - from.x) - (e.position.y - from.y);
    from = e.position;
    move (d / (e.mods.isShiftDown() ? 24.0f : index == 0 ? 3.0f : 7.0f));
}
void Editor::Knob::mouseUp (const juce::MouseEvent&) { if (index == 0) ed.pr.level->endChangeGesture(); }
void Editor::Knob::mouseDoubleClick (const juce::MouseEvent&) { if (index == 0) ed.pr.level->setValueNotifyingHost (0.7f); }
void Editor::Knob::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    const float d = (std::abs (w.deltaY) > std::abs (w.deltaX) ? w.deltaY : -w.deltaX) * (w.isReversed ? -1.0f : 1.0f);
    move (w.isSmooth ? d * 12.0f : d > 0 ? 1.0f : -1.0f);
}

Editor::Pad::Pad (Editor& e, int b) : ed (e), button (b)
{
    setTitle (juce::String::fromUTF8 (padNames[b]));
    setTooltip (b == Engine::HOME ? "Home. Hold it for the menu." : "Right-click keeps it held.");
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}
void Editor::Pad::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) latched = ! latched; else { down = true; latched = false; }
    ed.sendButtons(); ed.lights.repaint (getBounds());
}
void Editor::Pad::mouseUp (const juce::MouseEvent&) { down = false; ed.sendButtons(); ed.lights.repaint (getBounds()); }

Editor::Keys::Keys (Editor& e) : ed (e) { setTitle ("Keys"); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
void Editor::Keys::at (const juce::MouseEvent& e)
{
    const auto p = e.getEventRelativeTo (&ed).position / ed.scale();
    int k = -1;
    for (int i = 0; i < Engine::numKeys; ++i) if (Editor::keyAt (i).contains (p)) k = i;
    if (k == ed.mouseKey) return;
    ed.mouseKey = k;
    ed.sendKeys();
}
void Editor::Keys::mouseUp (const juce::MouseEvent&)
{
    ed.mouseKey = -1;
    ed.sendKeys();
}

void Editor::Word::paint (juce::Graphics& g)
{
    g.setColour (on ? lilac : quiet);
    g.setFont (ed.font (31.0f * ed.scale()));
    g.drawText (text, getLocalBounds(), juce::Justification::centredRight, false);
}
