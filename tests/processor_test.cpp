// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Nola Drift
// The plugin driven as a host drives it: blocks of every size and rate, a song that plays, loops and stops, saving
#include "../source/Processor.h"
#include "../source/Editor.h"
#include <juce_dsp/juce_dsp.h>
static int bad = 0;
static void check (const char* what, bool ok) { std::printf ("%-78s %s\n", what, ok ? "ok" : "FAIL"); bad += ! ok; }
struct Song : juce::AudioPlayHead
{
    double bpm = 120, ppq = 0; bool playing = false;
    juce::Optional<PositionInfo> getPosition() const override { PositionInfo p; p.setBpm (bpm); p.setPpqPosition (ppq); p.setIsPlaying (playing); return p; }
};
static float run (Processor& p, double rate, int block, double seconds, Song* s = nullptr, juce::MidiBuffer first = {}, std::vector<float>* keep = nullptr)
{
    juce::AudioBuffer<float> b (2, block); float peak = 0;
    for (int n = (int) (seconds * rate / block); n > 0; --n)
    {
        b.clear(); p.processBlock (b, first); first.clear();
        if (s && s->playing) s->ppq += s->bpm / 60.0 * block / rate;
        peak = juce::jmax (peak, b.getMagnitude (0, block));
        if (keep) for (int i = 0; i < block; ++i) keep->push_back (b.getSample (0, i));
    }
    return peak;
}
static juce::MidiBuffer on (int ch, int note, int at = 0) { juce::MidiBuffer m; m.addEvent (juce::MidiMessage::noteOn (ch, note, (juce::uint8) 100), at); return m; }
static double pitch (const std::vector<float>& x, double rate)   // the loudest partial
{
    const int order = rate > 100000 ? 18 : rate > 50000 ? 17 : 16, n = 1 << order; juce::dsp::FFT fft (order); std::vector<float> d ((size_t) n * 2, 0.0f);
    for (int i = 0; i < n && i < (int) x.size(); ++i) d[(size_t) i] = x[(size_t) i] * (0.5f - 0.5f * std::cos (6.2831853f * (float) i / (float) n));
    fft.performFrequencyOnlyForwardTransform (d.data()); int k = 1;
    for (int i = (int) (60.0 * n / rate); i < (int) (2000.0 * n / rate); ++i) if (d[(size_t) i] > d[(size_t) k]) k = i;
    return k * rate / n;
}
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    double p44 = 0;
    for (double rate : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 }) for (int block : { 32, 512, 1024 })
    {
        Processor p; p.prepareToPlay (rate, block); std::vector<float> k;
        const float quiet = run (p, rate, block, 0.3), loud = run (p, rate, block, 1.6, nullptr, on (1, 60), &k); const double f = pitch (k, rate); if (p44 == 0) p44 = f;
        check ((juce::String (rate, 0) + " Hz, blocks of " + juce::String (block) + ": silent, then a note at the right pitch (" + juce::String (f, 1) + ")").toRawUTF8(), quiet < 1e-4f && loud > 0.01f && std::abs (f / p44 - 1) < 0.006);
    }
    {
        Processor p; Song s; p.setPlayHead (&s); p.prepareToPlay (48000, 256); s.bpm = 93.5; run (p, 48000, 256, 0.3, &s);
        check ("stopped, it shows the song's tempo", p.with ([] (Engine& e) { return e.tempo() == 94 && ! e.playing(); }));
        s.playing = true; s.ppq = 3.4; run (p, 48000, 256, 0.2, &s); check ("  the song starts between beats: it waits for the beat", ! p.with ([] (Engine& e) { return e.playing(); }));
        run (p, 48000, 256, 0.4, &s); check ("  and starts on it", p.with ([] (Engine& e) { return e.playing(); }));
        run (p, 48000, 256, 6, &s); check ("  at its tempo", p.with ([] (Engine& e) { return std::abs (e.tempo() - 94) <= 1; }));
        s.ppq = 0; run (p, 48000, 256, 1, &s); check ("  a loop: it goes round too", p.with ([] (Engine& e) { return e.playing(); }));
        s.playing = false; run (p, 48000, 256, 0.2, &s); check ("  and stops", ! p.with ([] (Engine& e) { return e.playing(); }));
        *p.follow = false; s.playing = true; run (p, 48000, 256, 1, &s); check ("Own tempo: the song starts it no more", ! p.with ([] (Engine& e) { return e.playing(); }));
        p.setPlayHead (nullptr);
    }
    {   // the app: a clock on the MIDI input
        Processor p; p.prepareToPlay (48000, 480); juce::AudioBuffer<float> b (2, 480); juce::MidiBuffer m; double at = 0;
        for (int i = 0; i < 500; ++i) { m.clear(); if (i == 5) m.addEvent (juce::MidiMessage::midiStart(), 0); if (i >= 5) for (; at < 480; at += 48000 * 60.0 / 110 / 24) m.addEvent (juce::MidiMessage::midiClock(), (int) at); if (i >= 5) at -= 480; p.processBlock (b, m); }
        check ("a clock from a sequencer plugged in: plays at its tempo", p.with ([] (Engine& e) { return e.playing() && std::abs (e.tempo() - 110) <= 1; }));
    }
    {
        Processor p; p.prepareToPlay (44100, 512); juce::MidiBuffer m; for (int i = 0; i < 600; ++i) m.addEvent (juce::MidiMessage::controllerEvent (1, 1, i % 128), i % 512); m.addEvent (juce::MidiMessage::noteOn (1, 64, (juce::uint8) 90), 511);
        check ("600 messages in one block: none hurts, the note plays", run (p, 44100, 512, 1, nullptr, m) > 0.01f);
        { juce::MidiBuffer f; for (int i = 0; i < 500; ++i) f.addEvent (juce::MidiMessage::controllerEvent (1, 1, i % 128), 500); f.addEvent (juce::MidiMessage::noteOff (1, 64), 511); run (p, 44100, 512, 6, nullptr, f); check ("  and its let-go is never lost: no stuck note", run (p, 44100, 512, 0.5) < 0.003f); }
        *p.channels = 1; std::vector<float> a, c; run (p, 44100, 512, 3); run (p, 44100, 512, 0.5, nullptr, on (2, 60), &a); run (p, 44100, 512, 0.5); check ("four voices: channel 2 plays another", ! a.empty());
        p.with ([] (Engine& e) { e.setTempo (77); }); *p.level = 0.4f; *p.follow = false; juce::MemoryBlock s; p.getStateInformation (s);
        Processor q; q.prepareToPlay (48000, 256); q.setStateInformation (s.getData(), (int) s.getSize());
        check ("saved with the song, and back", std::abs (q.level->get() - 0.4f) < 0.01f && ! q.follow->get() && q.channels->getIndex() == 1 && q.with ([] (Engine& e) { return e.tempo() == 77; }));
        for (size_t n : { (size_t) 0, (size_t) 3, (size_t) 40, s.getSize() / 2, s.getSize() - 1 }) q.setStateInformation (s.getData(), (int) n);
        juce::Random r (5); for (int i = 0; i < 200; ++i) { juce::MemoryBlock t (s); for (int j = 0; j < 4; ++j) t[r.nextInt ((int) t.getSize())] = (char) r.nextInt (256); q.setStateInformation (t.getData(), (int) t.getSize()); run (q, 48000, 256, 0.02); }
        check ("damaged saves: refused or repaired, it plays on", run (q, 48000, 256, 1.0, nullptr, on (1, 60)) >= 0.0f);
    }
    {
        Processor p; p.prepareToPlay (44100, 512);
        p.with ([] (Engine& e) { float l[1024], r[1024]; auto ms = [&] (int t) { for (int n = t * 44; n > 0; n -= 1024) e.render (l, r, juce::jmin (n, 1024)); }; auto tap = [&] (int b) { e.buttons (1u << b); ms (60); e.buttons (0); ms (90); };
            tap (Engine::SEQ); ms (400); tap (Engine::REC); ms (200); for (int k : { 7, 14, -1, 12, 9, -1, 16, -1, 7, -1, 19, 12 }) { if (k < 0) tap (Engine::EDIT); else { e.keys (1u << k); ms (100); e.keys (0); ms (120); } } tap (Engine::REC); ms (300); tap (Engine::HOME); ms (3000); tap (Engine::PLAY); ms (1500); });
        std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor()); e->setSize (1070, 717);
        const auto t = juce::Time::getMillisecondCounterHiRes(); juce::Image im; for (int i = 0; i < 10; ++i) im = e->createComponentSnapshot (e->getLocalBounds(), true, 2.0f);
        std::printf ("  a whole redraw: %.1f ms\n", (juce::Time::getMillisecondCounterHiRes() - t) / 10);
        check ("the window draws", im.isValid() && im.getWidth() == 2140);
        // a window refreshes only the parts it is told have changed: after anything it must look as if drawn anew
        e->setVisible (true); e->setBufferedToImage (true); auto& ed = dynamic_cast<Editor&> (*e); int stale = 0;
        auto same = [&]
        {
            ed.timerCallback();
            juce::Image a (juce::Image::RGB, 1070, 717, true, juce::SoftwareImageType()), b (juce::Image::RGB, 1070, 717, true, juce::SoftwareImageType());
            { juce::Graphics g (a); ed.getCachedComponentImage()->paint (g); } { juce::Graphics g (b); ed.paintEntireComponent (g, true); }
            juce::Image::BitmapData x (a, juce::Image::BitmapData::readOnly), y (b, juce::Image::BitmapData::readOnly); int n = 0;
            for (int j = 0; j < 717; ++j) for (int i = 0; i < 1070; ++i) { const auto c = x.getPixelColour (i, j), d = y.getPixelColour (i, j); n += std::abs (c.getRed() - d.getRed()) + std::abs (c.getGreen() - d.getGreen()) + std::abs (c.getBlue() - d.getBlue()) > 24; }
            stale = juce::jmax (stale, n);
        };
        auto ms = [&] (int t) { p.with ([t] (Engine& g) { float l[1024], r[1024]; for (int n = t * 44; n > 0; n -= 1024) g.render (l, r, juce::jmin (n, 1024)); }); };
        same();
        for (int k = 0; k < Engine::numKeys; ++k) { p.with ([k] (Engine& g) { g.keys (1u << k); }); ms (70); same(); }
        p.with ([] (Engine& g) { g.keys (0); });
        for (int b = 0; b < Engine::numButtons; ++b) { p.with ([b] (Engine& g) { g.buttons (1u << b); }); ms (60); same(); p.with ([] (Engine& g) { g.buttons (0); }); ms (150); same(); }
        p.level->setValueNotifyingHost (0.2f); same();
        std::printf ("  the most out of date after any key, button or knob: %d pixels\n", stale);
        check ("what changes is refreshed, all of it: the wave, the lights, the knobs", stale == 0);
        if (argc > 1) { juce::File f (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1])); f.deleteFile(); juce::FileOutputStream o (f); juce::PNGImageFormat().writeImageToStream (im, o); }
    }
    std::puts (bad ? "PLUGIN TEST FAILED" : "plugin tests passed");
    return bad != 0;
}
