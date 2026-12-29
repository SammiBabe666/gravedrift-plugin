/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Nola Drift (on GHOULBOX by Jason Persinger, on Felucca by Leo Kuroshita, Hügelton Instruments) */
/* GRAVEDRIFT as a plugin's engine: the firmware as its browser version runs it (web/emu/felucca_web.c: a simulated FM-1
 * whose clock is the audio asked for), and what a host adds. tools/make_engine.sh compiles this to WebAssembly and turns
 * that into plain C with every bit of state in one block, so each copy of the plugin is an FM-1 of its own.
 * FW is the firmware's folder (a copy, with tools/make_engine.sh's few changes to the drawing). */
#include "web/emu/felucca_web.c"

/* MIDI clock, Start, Continue, Stop, as they come over USB */
EXPORT void pl_realtime(uint32_t status) { (void)midi_enqueue(0xFu | (status & 0xFFu) << 8, 1u); }
/* 1: the tempo and the start and stop are the host's; 0: our own */
EXPORT void pl_follow(uint32_t on)
{
    if (song.g[G_CLOCK] != (int16_t)(on ? 1 : 0))
        song.g[G_CLOCK] = (int16_t)(on ? 1 : 0);
}
EXPORT uint32_t pl_bpm(void) { return (uint32_t)song.g[G_BPM]; }
EXPORT void pl_set_bpm(uint32_t v) { song.g[G_BPM] = (int16_t)clamp((int32_t)v, 40, 240); }
/* MIDI IN: 0 channels 1..4 play voices 1..4; 1 every channel plays the voice picked */
EXPORT uint32_t pl_route(void) { return (uint32_t)song.g[G_ROUTE]; }
EXPORT void pl_set_route(uint32_t v) { song.g[G_ROUTE] = (int16_t)(v ? 1 : 0); }
EXPORT uint32_t pl_voice(void) { return song.sel; }
EXPORT uint32_t pl_pattern(void) { return pb.cur; }
EXPORT uint32_t pl_booted(void) { return web_booted && !web_boot_ms; }
/* room for one more MIDI message (the host's block can hold more than the FM-1's queue) */
EXPORT uint32_t pl_midi_room(void) { return midi_in_overflow ? 0u : MQ - (mi_w - mi_r); }
