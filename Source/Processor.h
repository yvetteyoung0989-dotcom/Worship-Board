#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "DSP.h"

class BoardProcessor : public juce::AudioProcessor {
public:
    BoardProcessor();
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Worship Board"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 15.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    static juce::StringArray factoryNames();
    void loadFactory (int);
    static juce::File presetFolder();
    bool saveTone (const juce::File&);
    bool loadTone (const juce::File&);
    void loadIR (const juce::File&);
    void clearIR();
    bool hasIR() const { return irLoaded.load(); }
    void setValue (const juce::String& id, float value);
    float get (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    juce::AudioProcessorValueTreeState apvts;
    juce::String toneName { "Sparkle Clean" };

private:
    void processChunk (float* L, float* R, int n, double bpm);
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    std::atomic<bool> irLoaded { false };
    wb::Gate gate; wb::Compressor comp; wb::Swell swell; wb::Drive drive1, drive2; wb::AmpCab amp;
    wb::Modulation mod; wb::Delay delay1, delay2; wb::Ambience verb;
    juce::SmoothedValue<float> inGain, outGain;
    juce::AudioBuffer<float> mono;
    int maxBlock = 512;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BoardProcessor)
};
