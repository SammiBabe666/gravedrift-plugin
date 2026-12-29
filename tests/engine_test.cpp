// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Nola Drift
// The engine without a host: engine_test [NATIVE.f32]
// NATIVE.f32: the firmware built as an ordinary program playing the same thing (firmware/web/emu/native_check.c)
#include "../source/Engine.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <thread>
extern "C" {
#include "gravedrift_engine.h"
}
static int bad = 0;
static void check (const char* what, bool ok) { std::printf ("%-78s %s\n", what, ok ? "ok" : "FAIL"); bad += ! ok; }
using Audio = std::vector<float>;
static void run (Engine& e, int n, Audio* a = nullptr)
{
    float l[512], r[512];
    while (n > 0) { const int k = n < 512 ? n : 512; e.render (l, r, k); if (a) for (int i = 0; i < k; ++i) { a->push_back (l[i]); a->push_back (r[i]); } n -= k; }
}
static void ms (Engine& e, double t, Audio* a = nullptr) { run (e, (int) (t * 44.1 + 0.5), a); }
static float peak (const Audio& a) { float p = 0; for (float x : a) p = std::fmax (p, std::fabs (x)); return p; }
static void tap (Engine& e, int b) { e.buttons (1u << b); ms (e, 60); e.buttons (0); ms (e, 60); }
static int lit (Engine& e) { const auto* s = e.screen(); int n = 0; for (int i = 0; i < 240 * 240; ++i) n += s[i] != s[0]; return n; }

int main (int argc, char** argv)
{
    if (argc > 1)       // sample for sample the firmware (the calls of native_check.c, through the raw engine)
    {
        w2c_gravedrift w; wasm_rt_init(); wasm2c_gravedrift_instantiate (&w); w2c_gravedrift_0x5Finitialize (&w);
        w2c_gravedrift_web_nor_erase (&w); w2c_gravedrift_web_boot (&w);
        Audio a; bool rec = false;
        auto go = [&] (double t) { uint32_t n = (uint32_t) (t * 44.1 + 0.5); for (uint32_t k = 0; k < n; k += 128) { uint32_t m = n - k < 128 ? n - k : 128; w2c_gravedrift_web_render (&w, m);
            const float* l = (const float*) (w.w2c_memory.data + w2c_gravedrift_web_out_l (&w)); const float* r = (const float*) (w.w2c_memory.data + w2c_gravedrift_web_out_r (&w)); if (rec) for (uint32_t i = 0; i < m; ++i) { a.push_back (l[i]); a.push_back (r[i]); } } };
        go (500); w2c_gravedrift_web_test_heavy (&w); w2c_gravedrift_web_buttons (&w, 1u << Engine::PLAY); go (60); w2c_gravedrift_web_buttons (&w, 0); go (60); rec = true; go (2000);
        std::FILE* f = std::fopen (argv[1], "rb"); Audio b (a.size() + 1); const size_t n = f ? std::fread (b.data(), 4, b.size(), f) : 0; if (f) std::fclose (f);
        check ("a heavy song, sample for sample what the firmware plays", n == a.size() && peak (a) > 0.05f && ! std::memcmp (a.data(), b.data(), n * 4));
        wasm2c_gravedrift_free (&w);
    }
    {
        Engine e; Audio q, s, t;
        check ("starts, with something on its screen", lit (e) > 2000 && ! e.playing());
        ms (e, 300, &q); e.midi (0x90, 60, 100); ms (e, 700, &s); e.midi (0x80, 60, 0); ms (e, 200);
        check ("silent until a note comes, then it sounds", peak (q) < 1e-4f && peak (s) > 0.01f);
        const auto before = e.screenDraws(); tap (e, Engine::SEQ); check ("a button turns the page", e.screenDraws() != before);
    }
    {   // two at once: one plays, the other hears nothing of it
        Engine a, b; Audio x, y, z; a.midi (0x90, 60, 100);
        for (int i = 0; i < 50; ++i) { run (a, 256, &x); run (b, 256, &y); }
        Engine c; c.midi (0x90, 60, 100); run (c, 50 * 256, &z);
        check ("two at once: nothing of one in the other", peak (x) > 0.01f && peak (y) < 1e-4f && x == z);
        std::vector<Audio> o (4); std::vector<std::thread> th;
        for (int k = 0; k < 4; ++k) th.emplace_back ([&, k] { Engine e; e.midi (0x90, 60, 100); run (e, 50 * 256, &o[(size_t) k]); });
        for (auto& t : th) t.join();
        check ("four on four threads: each the same", o[0] == z && o[1] == z && o[2] == z && o[3] == z);
    }
    {   // the host's clock: 24 a beat at 137.5 BPM
        Engine e; e.followHost (true); ms (e, 50); e.realtime (0xFA); const double step = 60000.0 / 137.5 / 24.0; double at = 0; int sent = 0;
        for (int i = 0; i < 4000; ++i) { if (i >= at) { e.realtime (0xF8); at += step; ++sent; } ms (e, 1); }
        check ("follows the host: plays, at its tempo", e.playing() && std::abs (e.tempo() - 138) <= 1);
        e.realtime (0xFC); ms (e, 50); check ("  and stops with it", ! e.playing());
    }
    {   // each channel its voice, or all the one picked
        Engine e; e.setRoute (0); Audio a[4]; for (int c = 0; c < 4; ++c) { e.midi ((uint8_t) (0x90 + c), 60, 100); ms (e, 400, &a[c]); e.midi ((uint8_t) (0x80 + c), 60, 0); ms (e, 1500); }
        check ("channels 1 to 4 play four voices", peak (a[0]) > .003f && peak (a[1]) > .003f && peak (a[2]) > .003f && peak (a[3]) > .003f && a[0] != a[1] && a[1] != a[2] && a[2] != a[3]);
    }
    {   // write a sequence, save it, and get it back in another
        Engine e; tap (e, Engine::SEQ); ms (e, 500); tap (e, Engine::REC); ms (e, 200); for (int k : { 7, 9, 12 }) { e.keys (1u << k); ms (e, 120); e.keys (0); ms (e, 150); } tap (e, Engine::REC); ms (e, 200); e.setTempo (77);
        const auto s = e.save(); Engine f; check ("saved, and loaded in another", f.load (s.data(), s.size()) && f.tempo() == 77);
        Audio x, y; for (Engine* g : { &e, &f }) { tap (*g, Engine::HOME); ms (*g, 3000); tap (*g, Engine::PLAY); ms (*g, 3000, g == &e ? &x : &y); }
        check ("  the same song plays there", peak (x) > .01f && peak (y) > .01f && std::fabs (peak (x) - peak (y)) < 0.2f * peak (x) && f.playing());
        auto t = s; t.resize (s.size() / 2); check ("  a damaged one is refused, and nothing is lost", ! f.load (t.data(), t.size()) && f.tempo() == 77 && f.playing());
        std::printf ("  %zu bytes saved\n", s.size());
    }
    {
        Engine e; for (int i = 0; i < 4; ++i) for (int k = 0; k < 3; ++k) e.midi ((uint8_t) 0x90, (uint8_t) (48 + 4 * k + 12 * i), 100);
        const auto t0 = std::chrono::steady_clock::now(); run (e, 441000); const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("  10 s of chords in %.0f ms: %.1f %% of one core\n", s * 1000, s * 10); check ("light enough", s < 3.0);
    }
    std::puts (bad ? "ENGINE TEST FAILED" : "engine tests passed");
    return bad != 0;
}
