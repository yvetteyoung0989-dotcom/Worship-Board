#include "Processor.h"
using namespace juce;

AudioProcessorValueTreeState::ParameterLayout BoardProcessor::layout() {
    AudioProcessorValueTreeState::ParameterLayout l;
    auto f = [&] (const char* id, const char* name, float lo, float hi, float def) {
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, 0.01f), def)); };
    auto b = [&] (const char* id, const char* name, bool def) { l.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };
    auto c = [&] (const char* id, const char* name, StringArray items, int def) { l.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def)); };
    const StringArray divs { "1/4", "Dotted 1/8", "1/8", "1/2", "Triplet" };

    f ("in", "Input", -18, 24, 0);        f ("out", "Output", -30, 12, 0);
    f ("bpm", "BPM", 40, 220, 72);        b ("sync", "Follow DAW tempo", true);
    b ("gate_on", "Gate On", false);      f ("gate_thr", "Gate Threshold", -80, -30, -60);
    b ("comp_on", "Comp On", true);       f ("comp_sus", "Comp Sustain", 0, 1, 0.4f);   f ("comp_lvl", "Comp Level", -12, 12, 0);
    b ("swell_on", "Swell On", false);    f ("swell_time", "Swell Time", 0.05f, 2.0f, 0.5f);
    b ("d1_on", "Drive 1 On", false);     f ("d1_drive", "Drive 1 Gain", 0, 1, 0.3f);   f ("d1_tone", "Drive 1 Tone", 0, 1, 0.6f); f ("d1_lvl", "Drive 1 Level", -12, 12, 0);
    b ("d2_on", "Drive 2 On", false);     f ("d2_drive", "Drive 2 Gain", 0, 1, 0.5f);   f ("d2_tone", "Drive 2 Tone", 0, 1, 0.55f); f ("d2_lvl", "Drive 2 Level", -12, 12, 0);
    b ("amp_on", "Amp On", true);         f ("amp_gain", "Amp Gain", 0, 1, 0.25f);
    f ("amp_bass", "Bass", 0, 1, 0.5f);   f ("amp_mid", "Mid", 0, 1, 0.5f);             f ("amp_treb", "Treble", 0, 1, 0.55f); f ("amp_pres", "Presence", 0, 1, 0.5f);
    b ("mod_on", "Mod On", false);        c ("mod_type", "Mod Type", { "Chorus", "Tremolo", "Vibrato" }, 0);
    f ("mod_rate", "Mod Rate", 0.1f, 8, 0.8f); f ("mod_depth", "Mod Depth", 0, 1, 0.5f); f ("mod_mix", "Mod Mix", 0, 1, 0.6f);
    for (int i = 1; i <= 2; ++i) {
        const String p = "dl" + String (i), n = "Delay " + String (i);
        auto id = [&] (const char* s) { return ParameterID { p + s, 1 }; };
        l.add (std::make_unique<AudioParameterBool> (id ("_on"), n + " On", i == 1));
        l.add (std::make_unique<AudioParameterChoice> (id ("_div"), n + " Time", divs, i == 1 ? 1 : 0));
        l.add (std::make_unique<AudioParameterFloat> (id ("_fb"), n + " Repeats", 0.0f, 0.9f, i == 1 ? 0.38f : 0.3f));
        l.add (std::make_unique<AudioParameterFloat> (id ("_mix"), n + " Mix", 0.0f, 1.0f, i == 1 ? 0.28f : 0.2f));
        l.add (std::make_unique<AudioParameterFloat> (id ("_tone"), n + " Tone", 0.0f, 1.0f, 0.5f));
        l.add (std::make_unique<AudioParameterFloat> (id ("_mod"), n + " Wobble", 0.0f, 1.0f, 0.2f));
    }
    b ("rv_on", "Reverb On", true);       f ("rv_decay", "Reverb Decay", 0.5f, 15, 3.5f); f ("rv_mix", "Reverb Mix", 0, 1, 0.3f);
    f ("rv_shim", "Shimmer", 0, 1, 0);    f ("rv_tone", "Reverb Tone", 0, 1, 0.5f);       b ("rv_freeze", "Freeze", false);
    return l;
}

BoardProcessor::BoardProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "WorshipTone", layout()) {}

bool BoardProcessor::isBusesLayoutSupported (const BusesLayout& l) const {
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    return (in == AudioChannelSet::mono() || in == AudioChannelSet::stereo())
        && (out == AudioChannelSet::mono() || out == AudioChannelSet::stereo());
}

void BoardProcessor::prepareToPlay (double sr, int block) {
    maxBlock = jmax (16, block);
    mono.setSize (2, maxBlock);
    gate.prepare (sr); comp.prepare (sr); swell.prepare (sr);
    drive1.prepare (sr, maxBlock); drive2.prepare (sr, maxBlock); amp.prepare (sr, maxBlock);
    mod.prepare (sr); delay1.prepare (sr); delay2.prepare (sr); verb.prepare (sr);
    inGain.reset (sr, 0.02); outGain.reset (sr, 0.02);
}

void BoardProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&) {
    ScopedNoDenormals noDenormals;
    const int total = buffer.getNumSamples();
    double bpm = get ("bpm");
    if (get ("sync") > 0.5f)
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
                if (auto t = pos->getBpm()) bpm = *t;

    const bool stereoOut = getTotalNumOutputChannels() > 1;
    for (int start = 0; start < total; start += maxBlock) {
        const int n = jmin (maxBlock, total - start);
        float* L = mono.getWritePointer (0); float* R = mono.getWritePointer (1);
        FloatVectorOperations::copy (L, buffer.getReadPointer (0, start), n);   // guitar is on input 1
        processChunk (L, R, n, bpm);
        if (stereoOut) {
            buffer.copyFrom (0, start, L, n); buffer.copyFrom (1, start, R, n);
        } else {
            auto* o = buffer.getWritePointer (0, start);
            for (int i = 0; i < n; ++i) o[i] = 0.5f * (L[i] + R[i]);
        }
    }
}

void BoardProcessor::processChunk (float* L, float* R, int n, double bpm) {
    inGain.setTargetValue (Decibels::decibelsToGain (get ("in")));
    outGain.setTargetValue (Decibels::decibelsToGain (get ("out")));
    gate.sw.set (get ("gate_on") > 0.5f); comp.sw.set (get ("comp_on") > 0.5f); swell.sw.set (get ("swell_on") > 0.5f);
    drive1.sw.set (get ("d1_on") > 0.5f); drive2.sw.set (get ("d2_on") > 0.5f); amp.sw.set (get ("amp_on") > 0.5f);
    mod.sw.set (get ("mod_on") > 0.5f); delay1.sw.set (get ("dl1_on") > 0.5f); delay2.sw.set (get ("dl2_on") > 0.5f);
    verb.sw.set (get ("rv_on") > 0.5f);

    const float thr = get ("gate_thr"), sus = get ("comp_sus"), cl = get ("comp_lvl"), st = get ("swell_time");
    for (int i = 0; i < n; ++i) {
        float x = L[i] * inGain.getNextValue();
        x = gate.process (x, thr);
        x = comp.process (x, sus, cl);
        L[i] = swell.process (x, st);
    }
    drive1.process (L, n, get ("d1_drive"), get ("d1_tone"), get ("d1_lvl"), false);
    drive2.process (L, n, get ("d2_drive"), get ("d2_tone"), get ("d2_lvl"), true);
    amp.process (L, n, get ("amp_gain"), get ("amp_bass"), get ("amp_mid"), get ("amp_treb"), get ("amp_pres"), irLoaded.load());
    FloatVectorOperations::copy (R, L, n);

    const float beats[] = { 1.0f, 0.75f, 0.5f, 2.0f, 1.0f / 3.0f };
    const float beat = (float) (60.0 / jlimit (40.0, 220.0, bpm));
    const float t1 = beat * beats[(int) get ("dl1_div")], t2 = beat * beats[(int) get ("dl2_div")];
    verb.setDecay (get ("rv_decay"));
    const int type = (int) get ("mod_type");
    const float mr = get ("mod_rate"), md = get ("mod_depth"), mm = get ("mod_mix");
    const float f1 = get ("dl1_fb"), m1 = get ("dl1_mix"), o1 = get ("dl1_tone"), w1 = get ("dl1_mod");
    const float f2 = get ("dl2_fb"), m2 = get ("dl2_mix"), o2 = get ("dl2_tone"), w2 = get ("dl2_mod");
    const float rm = get ("rv_mix"), rs = get ("rv_shim"), rt = get ("rv_tone");
    const bool frz = get ("rv_freeze") > 0.5f;
    for (int i = 0; i < n; ++i) {
        float l = L[i], r = R[i];
        mod.process (l, r, type, mr, md, mm);
        delay1.process (l, r, t1, f1, m1, o1, w1);
        delay2.process (l, r, t2, f2, m2, o2, w2);
        verb.process (l, r, rm, rs, rt, frz);
        const float g = outGain.getNextValue();
        auto limit = [] (float v) { const float a = std::abs (v); return a <= 0.8f ? v : std::copysign (0.8f + 0.19f * std::tanh ((a - 0.8f) / 0.19f), v); };
        L[i] = limit (l * g); R[i] = limit (r * g);
    }
}

void BoardProcessor::setValue (const String& id, float value) {
    if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (value));
}

// ---------------------------------------------------------------- factory tones
namespace {
struct Tone { const char* name; std::vector<std::pair<const char*, float>> v; };
const std::vector<Tone>& tones() {
    static const std::vector<Tone> t {
        { "Sparkle Clean",    { {"comp_sus",0.45f}, {"amp_gain",0.15f}, {"amp_treb",0.62f}, {"mod_on",1}, {"mod_mix",0.35f}, {"mod_depth",0.35f}, {"out",6} } },
        { "Edge of Breakup",  { {"d1_on",1}, {"d1_drive",0.25f}, {"amp_gain",0.35f}, {"dl1_mix",0.24f}, {"rv_mix",0.25f}, {"out",2} } },
        { "Verse Ambient",    { {"dl2_on",1}, {"rv_decay",7}, {"rv_mix",0.5f}, {"rv_shim",0.25f}, {"mod_on",1}, {"mod_mix",0.3f}, {"out",5} } },
        { "Chorus Drive",     { {"d1_on",1}, {"d1_drive",0.55f}, {"d2_on",1}, {"d2_drive",0.3f}, {"amp_gain",0.35f}, {"amp_mid",0.58f}, {"rv_mix",0.25f}, {"out",-3} } },
        { "Soaring Lead",     { {"comp_sus",0.6f}, {"d1_on",1}, {"d1_drive",0.4f}, {"d2_on",1}, {"d2_drive",0.6f}, {"d2_lvl",2}, {"amp_mid",0.65f}, {"dl1_mix",0.34f}, {"dl2_on",1}, {"rv_decay",5}, {"rv_mix",0.35f}, {"out",-4} } },
        { "Swell Pad",        { {"swell_on",1}, {"swell_time",0.55f}, {"d1_on",1}, {"d1_drive",0.2f}, {"dl1_fb",0.55f}, {"dl1_mix",0.4f}, {"dl2_on",1}, {"rv_decay",11}, {"rv_mix",0.7f}, {"rv_shim",0.55f}, {"out",7} } },
    };
    return t;
}
}
StringArray BoardProcessor::factoryNames() { StringArray s; for (auto& t : tones()) s.add (t.name); return s; }

void BoardProcessor::loadFactory (int index) {
    if (! isPositiveAndBelow (index, (int) tones().size())) return;
    const float bpm = get ("bpm"), sync = get ("sync"), in = get ("in");   // keep tempo and input level
    for (auto* p : getParameters()) p->setValueNotifyingHost (p->getDefaultValue());
    setValue ("bpm", bpm); setValue ("sync", sync); setValue ("in", in);
    for (auto& [id, v] : tones()[(size_t) index].v) setValue (id, v);
    toneName = tones()[(size_t) index].name;
}

// ---------------------------------------------------------------- saving and sharing
File BoardProcessor::presetFolder() {
    auto base = File::getSpecialLocation (File::userApplicationDataDirectory);
   #if JUCE_MAC
    base = base.getChildFile ("Application Support");
   #endif
    auto dir = base.getChildFile ("WorshipBoard").getChildFile ("Tones");
    dir.createDirectory();
    return dir;
}

bool BoardProcessor::saveTone (const File& file) {
    auto state = apvts.copyState();
    state.removeProperty ("ir", nullptr);   // a file path on this computer is no use to friends
    toneName = file.getFileNameWithoutExtension();
    state.setProperty ("name", toneName, nullptr);
    auto xml = state.createXml();
    return xml != nullptr && xml->writeTo (file);
}

bool BoardProcessor::loadTone (const File& file) {
    if (file.getSize() > 200000) return false;
    auto xml = parseXML (file);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return false;
    for (auto* e : xml->getChildWithTagNameIterator ("PARAM")) {
        const auto id = e->getStringAttribute ("id");
        const float v = (float) e->getDoubleAttribute ("value");
        if (std::isfinite (v)) setValue (id, v);
    }
    toneName = file.getFileNameWithoutExtension();
    return true;
}

void BoardProcessor::loadIR (const File& f) {
    if (! f.existsAsFile()) return;
    amp.conv.loadImpulseResponse (f, dsp::Convolution::Stereo::no, dsp::Convolution::Trim::yes, 8192);
    apvts.state.setProperty ("ir", f.getFullPathName(), nullptr);
    irLoaded = true;
}
void BoardProcessor::clearIR() { irLoaded = false; apvts.state.removeProperty ("ir", nullptr); }

void BoardProcessor::getStateInformation (MemoryBlock& dest) {
    auto state = apvts.copyState();
    state.setProperty ("name", toneName, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void BoardProcessor::setStateInformation (const void* data, int size) {
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType())) {
            apvts.replaceState (ValueTree::fromXml (*xml));
            toneName = apvts.state.getProperty ("name", toneName).toString();
            const String ir = apvts.state.getProperty ("ir", "").toString();
            irLoaded = false;
            if (ir.isNotEmpty()) loadIR (File (ir));
        }
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BoardProcessor(); }
