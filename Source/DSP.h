#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <vector>
#include <cmath>

namespace wb {
using juce::Decibels;
constexpr float twoPi = juce::MathConstants<float>::twoPi;

inline float onePole (double sr, float seconds) { return std::exp (-1.0f / (float) (sr * seconds)); }

// Fractional delay line
struct Line {
    std::vector<float> b; int w = 0;
    void prepare (int size) { b.assign ((size_t) size + 4, 0.0f); w = 0; }
    void push (float x) { b[(size_t) w] = x; if (++w >= (int) b.size()) w = 0; }
    float read (float d) const {   // d = samples ago, >= 1
        const int n = (int) b.size();
        d = juce::jlimit (1.0f, (float) (n - 2), d);
        float p = (float) w - d; if (p < 0) p += (float) n;
        int i = (int) p; const float f = p - (float) i; if (i >= n) i -= n;
        const int j = i + 1 >= n ? 0 : i + 1;
        return b[(size_t) i] + f * (b[(size_t) j] - b[(size_t) i]);
    }
};

// Click-free on/off
struct Switch {
    juce::SmoothedValue<float> g;
    void prepare (double sr) { g.reset (sr, 0.02); }
    void set (bool on) { g.setTargetValue (on ? 1.0f : 0.0f); }
    float next() { return g.getNextValue(); }
};

struct Gate {
    float env = 0, gain = 1, rel = 0, att = 0, dec = 0; Switch sw;
    void prepare (double sr) { env = 0; gain = 1; att = onePole (sr, 0.001f); rel = onePole (sr, 0.12f); dec = onePole (sr, 0.05f); sw.prepare (sr); }
    float process (float x, float threshDb) {
        const float a = std::abs (x);
        env = a > env ? a : dec * env;
        const float target = env > Decibels::decibelsToGain (threshDb) ? 1.0f : 0.0f;
        const float c = target > gain ? att : rel;
        gain = target + c * (gain - target);
        const float s = sw.next();
        return x * (1.0f + s * (gain - 1.0f));
    }
};

struct Compressor {
    float env = 0, att = 0, rel = 0; Switch sw;
    void prepare (double sr) { env = 0; att = onePole (sr, 0.008f); rel = onePole (sr, 0.15f); sw.prepare (sr); }
    float process (float x, float sustain, float levelDb) {
        const float a = std::abs (x);
        env = a + (a > env ? att : rel) * (env - a);
        const float thr = -10.0f - 28.0f * sustain;
        const float over = juce::jmax (0.0f, Decibels::gainToDecibels (env) - thr);
        const float y = x * Decibels::decibelsToGain (-over * 0.75f + sustain * 11.0f + levelDb);
        const float s = sw.next();
        return x + s * (y - x);
    }
};

// Volume-pedal style swell: each new note fades in
struct Swell {
    float fast = 0, slow = 0, ramp = 1; int hold = 0; double sr = 48000; Switch sw;
    void prepare (double s) { sr = s; fast = slow = 0; ramp = 1; hold = 0; sw.prepare (s); }
    float process (float x, float seconds) {
        const float a = std::abs (x);
        fast = a + (a > fast ? onePole (sr, 0.002f) : onePole (sr, 0.03f)) * (fast - a);
        slow = a + onePole (sr, 0.12f) * (slow - a);
        if (hold > 0) --hold;
        else if (fast > 0.015f && fast > slow * 2.2f) { ramp = 0; hold = (int) (sr * 0.12); }
        ramp = juce::jmin (1.0f, ramp + 1.0f / (float) (sr * seconds));
        const float s = sw.next();
        return x * (1.0f + s * (ramp * ramp - 1.0f));
    }
};

// Overdrive with 4x oversampling
struct Drive {
    juce::dsp::Oversampling<float> os { 1, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true };
    juce::IIRFilter pre, hump, tone, dc; Switch sw; double sr = 48000;
    juce::AudioBuffer<float> wet;
    void prepare (double s, int block) {
        sr = s; os.initProcessing ((size_t) block); os.reset(); wet.setSize (1, block);
        for (auto* f : { &pre, &hump, &tone, &dc }) f->reset();
        dc.setCoefficients (juce::IIRCoefficients::makeHighPass (s, 25.0));
        sw.prepare (s);
    }
    void process (float* x, int n, float drive, float toneAmt, float levelDb, bool heavy) {
        pre.setCoefficients (juce::IIRCoefficients::makeHighPass (sr, heavy ? 110.0 : 160.0, 0.6));
        hump.setCoefficients (juce::IIRCoefficients::makePeakFilter (sr, 750.0, 0.7, heavy ? 1.5f : 2.0f));
        tone.setCoefficients (juce::IIRCoefficients::makeLowPass (sr, juce::jmin (sr * 0.45, 1500.0 * std::pow (5.0, (double) toneAmt)), 0.6));
        float* w = wet.getWritePointer (0);
        juce::FloatVectorOperations::copy (w, x, n);
        pre.processSamples (w, n); hump.processSamples (w, n);
        float* chans[] = { w };
        juce::dsp::AudioBlock<float> block (chans, 1, (size_t) n);
        auto up = os.processSamplesUp (block);
        const float g = Decibels::decibelsToGain ((heavy ? 16.0f : 6.0f) + drive * (heavy ? 30.0f : 26.0f));
        const float bias = heavy ? 0.12f : 0.25f, off = std::tanh (bias);
        const float comp = 0.32f / std::pow (g, 0.22f);
        auto* u = up.getChannelPointer (0);
        for (size_t i = 0; i < up.getNumSamples(); ++i) u[i] = (std::tanh (u[i] * g + bias) - off) * comp;
        os.processSamplesDown (block);
        tone.processSamples (w, n); dc.processSamples (w, n);
        const float lv = Decibels::decibelsToGain (levelDb) * (heavy ? 1.0f : 1.1f);
        for (int i = 0; i < n; ++i) {
            const float clean = heavy ? 0.0f : x[i] * (1.0f - drive) * 0.5f;   // light drive keeps some clean
            const float y = (w[i] + clean) * lv, s = sw.next();
            x[i] += s * (y - x[i]);
        }
    }
};

// Amp voicing + built in speaker cabinet (or a user IR)
struct AmpCab {
    juce::IIRFilter in, bass, mid, treble, presence, dc;
    std::array<juce::IIRFilter, 7> cab;
    juce::dsp::Convolution conv;
    juce::AudioBuffer<float> wet; Switch sw; double sr = 48000;
    void prepare (double s, int block) {
        sr = s; wet.setSize (1, block); sw.prepare (s);
        for (auto* f : { &in, &bass, &mid, &treble, &presence, &dc }) f->reset();
        for (auto& f : cab) f.reset();
        using C = juce::IIRCoefficients;
        in.setCoefficients (C::makeHighPass (s, 70.0));
        dc.setCoefficients (C::makeHighPass (s, 25.0));
        cab[0].setCoefficients (C::makeHighPass (s, 85.0, 0.8));
        cab[1].setCoefficients (C::makePeakFilter (s, 120.0, 1.2, 1.35f));
        cab[2].setCoefficients (C::makePeakFilter (s, 420.0, 0.9, 0.72f));
        cab[3].setCoefficients (C::makePeakFilter (s, 2400.0, 1.1, 1.45f));
        cab[4].setCoefficients (C::makeLowPass (s, 5200.0, 0.54));
        cab[5].setCoefficients (C::makeLowPass (s, 5200.0, 1.31));
        cab[6].setCoefficients (C::makeHighShelf (s, 7000.0, 0.7, 0.4f));
        conv.prepare ({ s, (juce::uint32) block, 1 });
    }
    void process (float* x, int n, float gain, float b, float m, float t, float p, bool useIR) {
        using C = juce::IIRCoefficients;
        auto db = [] (float v) { return Decibels::decibelsToGain ((v - 0.5f) * 20.0f); };
        bass.setCoefficients (C::makeLowShelf (sr, 160.0, 0.7, db (b)));
        mid.setCoefficients (C::makePeakFilter (sr, 650.0, 0.7, db (m)));
        treble.setCoefficients (C::makeHighShelf (sr, 2800.0, 0.7, db (t)));
        presence.setCoefficients (C::makePeakFilter (sr, 4200.0, 0.9, db (p)));
        float* w = wet.getWritePointer (0);
        juce::FloatVectorOperations::copy (w, x, n);
        in.processSamples (w, n);
        const float g = 1.0f + gain * gain * 14.0f, comp = 0.9f / std::pow (g, 0.6f);
        const float off = std::tanh (0.15f);
        for (int i = 0; i < n; ++i) w[i] = (std::tanh (w[i] * g * 1.3f + 0.15f) - off) * comp;
        dc.processSamples (w, n);
        for (auto* f : { &bass, &mid, &treble, &presence }) f->processSamples (w, n);
        if (useIR) {
            float* chans[] = { w };
            juce::dsp::AudioBlock<float> block (chans, 1, (size_t) n);
            conv.process (juce::dsp::ProcessContextReplacing<float> (block));
        } else {
            for (auto& f : cab) f.processSamples (w, n);
        }
        for (int i = 0; i < n; ++i) { const float s = sw.next(); x[i] += s * (w[i] - x[i]); }
    }
};

struct Modulation {
    Line l; float ph = 0; double sr = 48000; Switch sw;
    void prepare (double s) { sr = s; ph = 0; l.prepare ((int) (s * 0.05)); sw.prepare (s); }
    void process (float& L, float& R, int type, float rate, float depth, float mix) {
        l.push (0.5f * (L + R));
        ph += rate / (float) sr; if (ph >= 1) ph -= 1;
        const float a = std::sin (twoPi * ph), c = std::cos (twoPi * ph), ms = (float) sr * 0.001f;
        float yl = L, yr = R;
        if (type == 0) {         // chorus
            const float dl = l.read ((9.0f + 3.5f * depth * a) * ms), dr = l.read ((9.0f + 3.5f * depth * c) * ms);
            const float norm = 1.0f / (1.0f + 0.4f * mix);
            yl = (L + mix * dl) * norm; yr = (R + mix * dr) * norm;
        } else if (type == 1) {  // tremolo
            const float g = 1.0f - depth * mix * (0.5f + 0.5f * a);
            yl = L * g; yr = R * g;
        } else {                 // vibrato
            const float v = l.read ((5.0f + 1.8f * depth * a / juce::jmax (1.0f, rate)) * ms);
            yl = L + mix * (v - L); yr = R + mix * (v - R);
        }
        const float s = sw.next();
        L += s * (yl - L); R += s * (yr - R);
    }
};

// Stereo tempo delay with trails
struct Delay {
    Line l, r; float time = 0, ph = 0, lpL = 0, lpR = 0, hpL = 0, hpR = 0; double sr = 48000; Switch sw;
    void prepare (double s) { sr = s; l.prepare ((int) (s * 4)); r.prepare ((int) (s * 4)); time = 0; ph = lpL = lpR = hpL = hpR = 0; sw.prepare (s); }
    void process (float& L, float& R, float seconds, float feedback, float mix, float tone, float mod) {
        const float target = juce::jlimit (0.02f, 3.9f, seconds) * (float) sr;
        time = time <= 0 ? target : time + 0.0004f * (target - time);
        ph += 0.6f / (float) sr; if (ph >= 1) ph -= 1;
        const float wob = mod * 0.0025f * (float) sr * std::sin (twoPi * ph);
        float dl = l.read (time + wob), dr = r.read (time * 1.008f - wob);
        const float lpc = std::exp (-twoPi * (1200.0f + 7000.0f * tone) / (float) sr);
        const float hpc = std::exp (-twoPi * 180.0f / (float) sr);
        lpL = dl + lpc * (lpL - dl); lpR = dr + lpc * (lpR - dr);
        hpL = lpL + hpc * (hpL - lpL); hpR = lpR + hpc * (hpR - lpR);
        const float wl = lpL - hpL, wr = lpR - hpR, s = sw.next();
        l.push (std::tanh (L * s + wl * feedback)); r.push (std::tanh (R * s + wr * feedback));
        L += wl * mix; R += wr * mix;
    }
};

// Octave up, for shimmer
struct OctaveUp {
    Line l; float ph = 0, win = 1;
    void prepare (double s) { win = (float) (s * 0.09); l.prepare ((int) win + 16); ph = 0; }
    float process (float x) {
        l.push (x);
        ph += 1.0f / win; if (ph >= 1) ph -= 1;
        float ph2 = ph + 0.5f; if (ph2 >= 1) ph2 -= 1;
        auto tap = [this] (float p) { const float g = std::sin (juce::MathConstants<float>::pi * p); return g * g * l.read (2.0f + (1.0f - p) * win); };
        return tap (ph) + tap (ph2);
    }
};

// 8 line modulated feedback network reverb with shimmer and freeze
struct Ambience {
    static constexpr int N = 8;
    std::array<Line, N> line; std::array<float, N> len {}, damp {}, gain {};
    std::array<Line, 4> ap; std::array<float, 4> apLen {};
    Line pre; OctaveUp oct; float shimLp = 0, shim = 0, ph = 0; double sr = 48000; Switch sw;
    juce::SmoothedValue<float> frz;
    void prepare (double s) {
        sr = s; const double k = s / 48000.0;
        const int lens[N] = { 1433, 1867, 2239, 2647, 3089, 3433, 3919, 4373 };
        const int apl[4] = { 229, 347, 557, 811 };
        for (int i = 0; i < N; ++i) { len[(size_t) i] = (float) (lens[i] * k); line[(size_t) i].prepare ((int) len[(size_t) i] + 64); damp[(size_t) i] = 0; }
        for (int i = 0; i < 4; ++i) { apLen[(size_t) i] = (float) (apl[i] * k); ap[(size_t) i].prepare ((int) apLen[(size_t) i] + 4); }
        pre.prepare ((int) (s * 0.1)); oct.prepare (s); shimLp = shim = ph = 0; sw.prepare (s); frz.reset (s, 0.1);
    }
    void setDecay (float rt60) { for (size_t i = 0; i < N; ++i) gain[i] = std::pow (10.0f, -3.0f * len[i] / (rt60 * (float) sr)); }
    void process (float& L, float& R, float mix, float shimmer, float tone, bool freeze) {
        const float s = sw.next();
        frz.setTargetValue (freeze ? 1.0f : 0.0f);
        const float f = frz.getNextValue();
        pre.push (0.5f * (L + R) * s);
        float in = pre.read ((float) sr * 0.035f) + std::tanh (shim) * shimmer * 0.30f;
        for (size_t i = 0; i < 4; ++i) {
            const float d = ap[i].read (apLen[i]), v = in + 0.6f * d;
            ap[i].push (v); in = d - 0.6f * v;
        }
        in *= (1.0f - f);
        ph += 0.35f / (float) sr; if (ph >= 1) ph -= 1;
        std::array<float, N> o;
        const float c = std::exp (-twoPi * (2000.0f + 9000.0f * tone) / (float) sr);
        for (size_t i = 0; i < N; ++i) {
            const float m = 14.0f * std::sin (twoPi * (ph + (float) i / (float) N));
            const float y = line[i].read (len[i] + m * (1.0f - f));
            damp[i] = y + c * (1.0f - f) * (damp[i] - y);
            o[i] = damp[i];
        }
        float sum = 0; for (float v : o) sum += v;
        const float wl = 0.5f * (o[0] - o[2] + o[4] - o[6]), wr = 0.5f * (o[1] - o[3] + o[5] - o[7]);
        for (size_t i = 0; i < N; ++i) {
            const float g = gain[i] + f * (0.9999f - gain[i]);
            line[i].push (juce::jlimit (-4.0f, 4.0f, (o[i] - sum * (2.0f / N)) * g + in * 0.5f));  // Householder mix
        }
        const float up = oct.process (0.5f * (wl + wr) * (1.0f - f));
        shimLp = up + 0.55f * (shimLp - up); shim = shimLp;
        const float dry = 1.0f - 0.35f * mix;
        L = L * dry + wl * mix * 0.9f; R = R * dry + wr * mix * 0.9f;
    }
};
} // namespace wb
