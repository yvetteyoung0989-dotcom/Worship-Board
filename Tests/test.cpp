#include "Processor.h"
#include <cstdio>
using namespace juce;

static AudioBuffer<float> guitar (double sr, double secs) {
    AudioBuffer<float> b (2, (int) (sr * secs)); b.clear();
    const double notes[] = { 196.0, 246.9, 293.7, 392.0, 329.6 };
    Random rnd (1);
    for (int k = 0; k < 5; ++k) {   // Karplus-Strong plucks
        int N = (int) (sr / notes[k]); std::vector<float> s ((size_t) N);
        for (auto& v : s) v = rnd.nextFloat() * 0.5f - 0.25f;
        for (int i = (int) (k * 0.6 * sr), p = 0; i < b.getNumSamples() && i < (int) ((k * 0.6 + 2.0) * sr); ++i, p = (p + 1) % N) {
            b.addSample (0, i, s[(size_t) p]);
            s[(size_t) p] = 0.498f * (s[(size_t) p] + s[(size_t) ((p + 1) % N)]);
        }
    }
    return b;
}

int main (int argc, char** argv) {
    ScopedJuceInitialiser_GUI gui;
    int fails = 0;
    auto run = [&] (BoardProcessor& p, double sr, int block, AudioBuffer<float>& audio, const String& label) {
        p.setRateAndBufferSizeDetails (sr, block); p.prepareToPlay (sr, block);
        MidiBuffer m; float peak = 0; double sq = 0; bool bad = false;
        const auto t0 = Time::getMillisecondCounterHiRes();
        for (int s = 0; s < audio.getNumSamples(); s += block) {
            const int n = jmin (block, audio.getNumSamples() - s);
            AudioBuffer<float> view (audio.getArrayOfWritePointers(), 2, s, n);
            p.processBlock (view, m);
        }
        const double cpu = (Time::getMillisecondCounterHiRes() - t0) / (10.0 * audio.getNumSamples() / sr);
        for (int c = 0; c < 2; ++c) for (int i = 0; i < audio.getNumSamples(); ++i) {
            const float v = audio.getSample (c, i); bad |= ! std::isfinite (v); peak = jmax (peak, std::abs (v)); sq += v * v; }
        const double rms = 10 * std::log10 (sq / (2 * audio.getNumSamples()) + 1e-20);
        const bool fail = bad || peak > 1.0f || rms < -60;
        fails += fail;
        printf ("%-28s sr=%.0f blk=%d peak=%.2f rms=%.1fdB cpu=%.1f%% %s\n", label.toRawUTF8(), sr, block, peak, rms, cpu, fail ? "FAIL" : "ok");
    };
    const auto names = BoardProcessor::factoryNames();
    for (double sr : { 44100.0, 48000.0, 96000.0 })
        for (int i = 0; i < names.size(); ++i) {
            BoardProcessor p; p.loadFactory (i); auto a = guitar (sr, 5);
            run (p, sr, sr == 44100.0 ? 32 : 512, a, names[i]);
        }
    {   // everything maxed for 40 s: must stay bounded
        BoardProcessor p;
        for (auto* q : p.getParameters()) q->setValueNotifyingHost (1.0f);
        p.setValue ("rv_freeze", 0); p.setValue ("mod_type", 0); p.setValue ("gate_on", 0);
        auto a = guitar (48000, 40); run (p, 48000, 256, a, "All maxed");
        printf ("   tail rms last second: %.1f dB\n", Decibels::gainToDecibels (a.getRMSLevel (0, a.getNumSamples() - 48000, 48000)));
    }
    {   // tone save / load round trip
        BoardProcessor p, q; p.loadFactory (5);
        auto f = File::createTempFile (".worshiptone"); const bool s = p.saveTone (f), l = q.loadTone (f);
        bool same = true; for (int i = 0; i < p.getParameters().size(); ++i) same &= std::abs (p.getParameters()[i]->getValue() - q.getParameters()[i]->getValue()) < 0.002f;
        printf ("save/load: %s\n", s && l && same ? "ok" : "FAIL"); fails += ! (s && l && same); f.deleteFile();
    }
    if (argc > 1) {
        BoardProcessor p; p.loadFactory (4); p.toneName = "Soaring Lead";
        std::unique_ptr<AudioProcessorEditor> e (p.createEditor());
        auto img = e->createComponentSnapshot (e->getLocalBounds(), true, 1.0f);
        File f (argv[1]); f.deleteFile(); FileOutputStream os (f); PNGImageFormat().writeImageToStream (img, os);
    }
    printf ("failures: %d\n", fails);
    return fails ? 1 : 0;
}
