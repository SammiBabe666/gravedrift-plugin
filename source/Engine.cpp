// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Nola Drift
#include "Engine.h"
#include <cstring>
#include <mutex>
extern "C" {
#include "gravedrift_engine.h"
}
#define W(name) w2c_gravedrift_##name

static constexpr uint32_t sector = 4096;
static const uint8_t magic[8] = { 'G', 'R', 'A', 'V', 'E', 'D', 'P', '1' };

Engine::Engine() : w (new w2c_gravedrift)
{
    static std::once_flag once;
    std::call_once (once, [] { wasm_rt_init(); });
    wasm2c_gravedrift_instantiate (w);
    W(0x5Finitialize) (w);
    W(web_nor_erase) (w);
    start();
}
Engine::~Engine()
{
    wasm2c_gravedrift_free (w);
    delete w;
}
uint8_t* Engine::mem() const { return W(memory) (w)->data; }

// power on, and through the start-up picture (430 ms of silence, with the keys off) at once
void Engine::start()
{
    W(web_boot) (w);
    for (int i = 0; i < 200 && ! W(pl_booted) (w); ++i)
        W(web_render) (w, 441);
}

void Engine::render (float* left, float* right, int n)
{
    while (n > 0)
    {
        const int k = n < maxBlock ? n : maxBlock;
        W(web_render) (w, (uint32_t) k);
        std::memcpy (left, mem() + W(web_out_l) (w), (size_t) k * sizeof (float));
        std::memcpy (right, mem() + W(web_out_r) (w), (size_t) k * sizeof (float));
        left += k; right += k; n -= k;
    }
}
void Engine::midi (uint8_t s, uint8_t a, uint8_t b) { if (midiRoom()) W(web_midi) (w, s, a, b); }
void Engine::realtime (uint8_t s)                   { if (midiRoom()) W(pl_realtime) (w, s); }
bool Engine::midiRoom() const                       { return W(pl_midi_room) (w) > 1; }
void Engine::buttons (uint32_t m)                   { W(web_buttons) (w, m); }
void Engine::keys (uint32_t m)                      { W(web_keys) (w, m); }
void Engine::turn (Knob k, int n)                   { W(web_enc) (w, (uint32_t) k, (uint32_t) n); }
void Engine::master (int v)                         { W(web_master) (w, (uint32_t) v); }
void Engine::followHost (bool on)                   { W(pl_follow) (w, on ? 1u : 0u); }
void Engine::setTempo (int v)                       { W(pl_set_bpm) (w, (uint32_t) v); }
int Engine::tempo() const                           { return (int) W(pl_bpm) (w); }
bool Engine::playing() const                        { return W(web_playing) (w) != 0; }
int Engine::voice() const                           { return (int) W(pl_voice) (w); }
int Engine::pattern() const                         { return (int) W(pl_pattern) (w); }
int Engine::route() const                           { return (int) W(pl_route) (w); }
void Engine::setRoute (int v)                       { W(pl_set_route) (w, (uint32_t) v); }
uint32_t Engine::litButtons() const                 { return W(web_lit_buttons) (w); }
uint32_t Engine::litKeys() const                    { return W(web_lit_keys) (w); }
const uint16_t* Engine::screen() const              { return reinterpret_cast<const uint16_t*> (mem() + W(web_screen) (w)); }
uint32_t Engine::screenDraws() const                { return W(web_screen_draws) (w); }

static void put32 (std::vector<uint8_t>& v, uint32_t x) { for (int i = 0; i < 4; ++i) v.push_back ((uint8_t) (x >> (8 * i))); }
static uint32_t get32 (const uint8_t* p) { return p[0] | (uint32_t) p[1] << 8 | (uint32_t) p[2] << 16 | (uint32_t) p[3] << 24; }

// magic, the project as it is now (length, bytes), then the flash sectors that hold something (index, 4096 bytes), and ~0
std::vector<uint8_t> Engine::save()
{
    std::vector<uint8_t> v (magic, magic + 8);
    const uint32_t at = W(web_project_capture) (w), n = at ? W(web_project_size) (w) : 0;
    put32 (v, n);
    v.insert (v.end(), mem() + at, mem() + at + n);
    const uint8_t* nor = mem() + W(web_nor) (w);
    const uint32_t size = W(web_nor_size) (w);
    for (uint32_t s = 0; s < size / sector; ++s)
    {
        const uint8_t* p = nor + s * sector;
        uint32_t i = 0;
        while (i < sector && p[i] == 0xFF) ++i;
        if (i == sector) continue;
        put32 (v, s);
        v.insert (v.end(), p, p + sector);
    }
    put32 (v, 0xFFFFFFFFu);
    return v;
}
// checked whole before anything is touched; then a fresh FM-1 with that flash, and the music on top
bool Engine::load (const uint8_t* d, size_t size)
{
    if (size < 16 || std::memcmp (d, magic, 8) != 0) return false;
    const uint32_t n = get32 (d + 8), flash = W(web_nor_size) (w);
    if (n > W(web_project_import_capacity) (w) || size < 16 + (size_t) n) return false;
    size_t p = 12 + n;
    for (;;)
    {
        if (p + 4 > size) return false;
        const uint32_t s = get32 (d + p);
        p += 4;
        if (s == 0xFFFFFFFFu) break;
        if (s >= flash / sector || p + sector > size) return false;
        p += sector;
    }
    wasm2c_gravedrift_free (w);
    wasm2c_gravedrift_instantiate (w);
    W(0x5Finitialize) (w);
    W(web_nor_erase) (w);
    for (p = 12 + n; get32 (d + p) != 0xFFFFFFFFu; p += 4 + sector)
        std::memcpy (mem() + W(web_nor) (w) + get32 (d + p) * sector, d + p + 4, sector);
    start();
    if (n == 0) return true;
    std::memcpy (mem() + W(web_project_import_buffer) (w), d + 12, n);
    return W(web_project_restore) (w, n) != 0;
}
