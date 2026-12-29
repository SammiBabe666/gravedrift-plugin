// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Nola Drift
// One simulated FM-1 running GRAVEDRIFT. All of its state is in this object: any number of them live side by side.
// Not thread safe: the owner keeps the audio and everything else apart (Processor's lock).
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

struct w2c_gravedrift;

class Engine
{
public:
    static constexpr int sampleRate = 44100, screenSize = 240, numKeys = 27, maxBlock = 1024;
    // the panel's buttons and knobs, as the firmware numbers them (panel.c)
    enum Button { FX, SCL, ENV, LFO, EDIT, GLO, HOME, SAVE, ARP, SEQ, PLAY, REC, OCTDN, OCTUP, numButtons };
    enum Knob { SELECT, ALGORITHM, PRESETS, KNOB1, KNOB2, KNOB3, KNOB4, numKnobs };

    Engine();
    ~Engine();
    Engine (const Engine&) = delete;
    Engine& operator= (const Engine&) = delete;

    void render (float* left, float* right, int numSamples);         // at 44.1 kHz
    void midi (uint8_t status, uint8_t d1, uint8_t d2);              // a channel message
    void realtime (uint8_t status);                                  // F8 clock, FA start, FB continue, FC stop
    bool midiRoom() const;

    void buttons (uint32_t mask);
    void keys (uint32_t mask);
    void turn (Knob, int clicks);
    void master (int v);                                             // 0..1023

    void followHost (bool);                                          // tempo, start and stop come from realtime()
    void setTempo (int bpm);
    int tempo() const;
    bool playing() const;
    int voice() const;                                               // the one picked, 0..3
    int pattern() const;                                             // the pattern loaded, 0..63, 255 none
    int route() const;                                               // 0: channels 1..4 play voices 1..4; 1: the voice picked
    void setRoute (int);

    uint32_t litButtons() const;                                     // bit 14: PLAY's green
    uint32_t litKeys() const;
    const uint16_t* screen() const;                                  // 240 x 240, RGB565, high byte first
    uint32_t screenDraws() const;                                    // counts up as it changes

    std::vector<uint8_t> save();                                     // everything: patterns, projects, settings, the music now
    bool load (const uint8_t* data, size_t size);

private:
    void start();
    w2c_gravedrift* w;
    uint8_t* mem() const;
};
