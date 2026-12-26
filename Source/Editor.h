#pragma once
#include "Processor.h"

struct BoardLook : juce::LookAndFeel_V4 {
    BoardLook();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
};

class Pedal : public juce::Component {
public:
    Pedal (BoardProcessor&, juce::String title, juce::Colour, juce::String onId, juce::String onText = {});
    void knob (const juce::String& id, const juce::String& label);
    void choice (const juce::String& id);
    void extra (const juce::String& id, const juce::String& text);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    BoardProcessor& proc;
    juce::String title; juce::Colour colour;
    juce::OwnedArray<juce::Slider> knobs; juce::OwnedArray<juce::Label> labels;
    std::unique_ptr<juce::ComboBox> combo;
    std::unique_ptr<juce::TextButton> extraButton;
    juce::ToggleButton foot;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> sa;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> ca;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> fa, ea;
};

class BoardView : public juce::Component, private juce::Timer {
public:
    explicit BoardView (BoardProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    void refreshTones();
    void tap();
    BoardProcessor& proc;
    juce::OwnedArray<Pedal> row1, row2;
    juce::ComboBox tones;
    juce::TextButton save { "Save tone" }, importButton { "Import" }, folder { "Show files" }, tapButton { "TAP" }, ir { "Load cab IR" };
    juce::ToggleButton sync;
    juce::Slider bpm, in, out;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> bpmA, inA, outA;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> syncA;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Array<juce::File> userFiles;
    double lastTap = 0;
};

class BoardEditor : public juce::AudioProcessorEditor {
public:
    explicit BoardEditor (BoardProcessor&);
    ~BoardEditor() override;
    void resized() override;
private:
    BoardLook look;
    BoardView view;
};
