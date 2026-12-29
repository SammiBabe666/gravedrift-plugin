// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Nola Drift
#include "Processor.h"
#include "Editor.h"

Processor::Processor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    addParameter (level = new juce::AudioParameterFloat ({ "level", 1 }, "Master", 0.0f, 1.0f, 0.7f));
    addParameter (follow = new juce::AudioParameterBool ({ "follow", 1 }, "Follow song", true));
    addParameter (channels = new juce::AudioParameterChoice ({ "channels", 1 }, "MIDI plays", { "The voice picked", "Four voices (ch 1-4)" }, 0));
    engine.setRoute (1);
    ticks.reserve (512);
    late.reserve (8192);
}

bool Processor::isBusesLayoutSupported (const BusesLayout& l) const { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }

void Processor::prepareToPlay (double rate, int block)
{
    const juce::ScopedLock l (lock);
    hostRate = rate;
    fifo.setSize (2, (int) (juce::jmax (block, 64) * 44100.0 / rate) + 4096, false, true);
    held = 0;
    for (auto& r : resampler) r.reset();
    setLatencySamples (rate == 44100.0 ? 0 : (int) std::ceil (juce::WindowedSincInterpolator::getBaseLatency() * rate / 44100.0));
    hostPlaying = waiting = false;
}

// The host's song as MIDI clock: 24 a beat, and a Start on the first whole beat after its Play, or after a jump (a loop)
void Processor::hostClock (int n)
{
    ticks.clear();
    juce::Optional<juce::AudioPlayHead::PositionInfo> pos;
    if (auto* ph = getPlayHead()) pos = ph->getPosition();
    const auto bpm = pos.hasValue() ? pos->getBpm() : juce::Optional<double>();
    const auto ppq = pos.hasValue() ? pos->getPpqPosition() : juce::Optional<double>();
    if (! bpm.hasValue() || *bpm < 20.0 || ! follow->get())
    {
        if (hostPlaying) ticks.push_back ({ 0.0, 0xFC });
        hostPlaying = waiting = false;
        if (! follow->get()) extClock = false;
        engine.followHost (extClock);
        return;
    }
    engine.followHost (true);
    const bool playing = pos->getIsPlaying() && ppq.hasValue();
    if (! playing)
    {
        if (hostPlaying) ticks.push_back ({ 0.0, 0xFC });
        hostPlaying = waiting = false;
        if (! engine.playing() && engine.tempo() != juce::roundToInt (*bpm)) engine.setTempo (juce::roundToInt (*bpm));
        return;
    }
    const double p0 = *ppq, span = *bpm / 60.0 * n / hostRate;
    if (! hostPlaying || std::abs (p0 - nextPpq) > 0.02)
    {
        if (hostPlaying && ! waiting) ticks.push_back ({ 0.0, 0xFC });
        waiting = true;
    }
    hostPlaying = true;
    nextPpq = p0 + span;
    for (auto k = (juce::int64) std::ceil (p0 * 24.0 - 1.0e-6); ; ++k)
    {
        const double at = ((double) k / 24.0 - p0) / span;
        if (at >= 1.0 || ticks.size() > 500) break;
        if (waiting && k % 24 == 0) { ticks.push_back ({ juce::jmax (0.0, at), 0xFA }); waiting = false; }
        if (! waiting) ticks.push_back ({ juce::jmax (0.0, at), 0xF8 });
    }
}

void Processor::flushLate()
{
    for (; lateRead < late.size() && engine.midiRoom(); ++lateRead) engine.midi (late[lateRead][0], late[lateRead][1], late[lateRead][2]);
    if (lateRead == late.size()) { late.clear(); lateRead = 0; }
}

// `total` more samples of the synth onto the fifo, the MIDI and the clock put in where they belong
void Processor::generate (int total, const juce::MidiBuffer& midi, int hostSamples)
{
    int done = 0;
    size_t t = 0;
    auto upTo = [&] (int to)
    {
        to = juce::jlimit (done, total, to);
        while (done < to)
        {
            flushLate();
            const int k = late.empty() ? to - done : juce::jmin (128, to - done);
            engine.render (fifo.getWritePointer (0, held), fifo.getWritePointer (1, held), k);
            held += k;
            done += k;
        }
    };
    auto clockUntil = [&] (double at)
    {
        for (; t < ticks.size() && ticks[t].at <= at; ++t) { upTo ((int) (ticks[t].at * total)); engine.realtime (ticks[t].status); }
    };
    for (const auto m : midi)
    {
        const double at = juce::jlimit (0.0, 1.0, (double) m.samplePosition / juce::jmax (1, hostSamples));
        clockUntil (at);
        upTo ((int) (at * total));
        const auto s = m.data[0];
        if (s >= 0xF8)                                  // a clock on the MIDI input itself (the OP-XY into the app): when no song leads
        {
            if ((s == 0xF8 || s == 0xFA || s == 0xFB || s == 0xFC) && follow->get() && ! hostPlaying)
            {
                if (! extClock) { extClock = true; engine.followHost (true); }
                engine.realtime (s);
            }
        }
        else if (s >= 0x80 && s < 0xF0 && m.numBytes >= 2)
        {
            late.push_back ({ s, m.data[1], (juce::uint8) (m.numBytes > 2 ? m.data[2] : 0) });
            flushLate();
        }
    }
    clockUntil (1.0);
    upTo (total);
}

void Processor::processBlock (juce::AudioBuffer<float>& out, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    const juce::ScopedLock l (lock);
    lastBlock = juce::Time::getMillisecondCounter();
    const int n = out.getNumSamples();
    if (n == 0 || out.getNumChannels() < 2) { out.clear(); return; }
    engine.setRoute (channels->getIndex() == 0 ? 1 : 0);
    if (const int m = juce::roundToInt (level->get() * 1023.0f); m != lastMaster) engine.master (lastMaster = m);
    hostClock (n);
    const double ratio = 44100.0 / hostRate;
    const int need = ratio == 1.0 ? n : (int) std::ceil (n * ratio) + 4;
    if (fifo.getNumSamples() < need + 256) fifo.setSize (2, need + 4096, true, true);
    generate (juce::jmax (0, need - held), midi, n);
    int used = n;
    for (int c = 0; c < 2; ++c)
    {
        if (ratio == 1.0) out.copyFrom (c, 0, fifo, c, 0, n);
        else used = resampler[c].process (ratio, fifo.getReadPointer (c), out.getWritePointer (c), n);
    }
    held -= used;
    jassert (held >= 0);
    held = juce::jmax (0, held);
    for (int c = 0; c < 2; ++c) std::memmove (fifo.getWritePointer (c), fifo.getReadPointer (c, used), (size_t) held * sizeof (float));
    for (int c = 2; c < out.getNumChannels(); ++c) out.clear (c, 0, n);
    midi.clear();
}

void Processor::idle()
{
    const auto now = juce::Time::getMillisecondCounter(), last = lastBlock.load();
    if (last != 0 && now - last < 150) return;
    const juce::ScopedLock l (lock);
    float a[735], b[735];                               // a sixtieth of a second, heard by no one
    engine.render (a, b, 735);
}

// "GDP1", the parameters, the synth
void Processor::getStateInformation (juce::MemoryBlock& to)
{
    juce::MemoryOutputStream s (to, false);
    s.writeInt (0x31504447);
    s.writeFloat (level->get());
    s.writeBool (follow->get());
    s.writeInt (channels->getIndex());
    const auto v = with ([] (Engine& e) { return e.save(); });
    s.writeInt ((int) v.size());
    s.write (v.data(), v.size());
}
void Processor::setStateInformation (const void* data, int size)
{
    juce::MemoryInputStream s (data, (size_t) juce::jmax (0, size), false);
    if (size < 21 || s.readInt() != 0x31504447) return;
    const float lv = s.readFloat();
    const bool fo = s.readBool();
    const int ch = s.readInt(), n = s.readInt();
    if (n < 0 || n > s.getNumBytesRemaining() || ! std::isfinite (lv)) return;
    const auto* p = static_cast<const juce::uint8*> (data) + s.getPosition();
    const bool ok = with ([&] (Engine& e) { const bool r = e.load (p, (size_t) n); lastMaster = -1; late.clear(); lateRead = 0; hostPlaying = waiting = extClock = false; held = 0; return r; });
    if (! ok) return;
    *level = juce::jlimit (0.0f, 1.0f, lv);
    *follow = fo;
    *channels = juce::jlimit (0, 1, ch);
}

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Processor(); }
