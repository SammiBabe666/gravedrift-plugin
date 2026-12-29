// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Nola Drift
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"

class Processor : public juce::AudioProcessor
{
public:
    Processor();
    void prepareToPlay (double rate, int block) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "GRAVEDRIFT"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // the editor's way to the synth: one at a time with the audio
    template <typename F> auto with (F&& f) { const juce::ScopedLock l (lock); return f (engine); }
    void idle();                                        // the host asks for no audio: the synth's screen and buttons go on all the same

    juce::AudioParameterFloat* level;
    juce::AudioParameterBool* follow;                   // the host's tempo, start and stop
    juce::AudioParameterChoice* channels;               // MIDI plays the voice picked, or channels 1..4 the four voices

private:
    void generate (int numEngineSamples, const juce::MidiBuffer&, int numHostSamples);
    void hostClock (int numHostSamples);

    juce::CriticalSection lock;
    Engine engine;
    double hostRate = 44100.0;
    juce::AudioBuffer<float> fifo;                      // the synth's sound at 44.1 kHz, not yet used
    int held = 0;
    juce::WindowedSincInterpolator resampler[2];
    std::atomic<juce::uint32> lastBlock { 0 };

    struct Tick { double at; juce::uint8 status; };     // at: 0..1 of the block
    std::vector<Tick> ticks;
    std::vector<std::array<juce::uint8, 3>> late;       // MIDI the synth had no room for yet: in order, never lost
    size_t lateRead = 0;
    void flushLate();
    bool hostPlaying = false, waiting = false, extClock = false;
    double nextPpq = 0;                                 // where the song should be when the next block begins
    int lastMaster = -1;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Processor)
};
