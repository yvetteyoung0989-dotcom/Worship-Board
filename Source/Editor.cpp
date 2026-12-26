#include "Editor.h"
using namespace juce;
namespace {
constexpr int W = 1200, H = 760;
const Colour ink (0xfff3efe6), gold (0xffe0b45a), darkInk (0xff1c1a17);

bool isLight (Colour c) { return c.getPerceivedBrightness() > 0.62f; }

// speckled paint / brushed metal grain, generated once
const Image& grain() {
    static const Image img = [] {
        Image i (Image::ARGB, 256, 256, true); Random r (7);
        for (int y = 0; y < 256; ++y)
            for (int x = 0; x < 256; ++x) {
                const float v = r.nextFloat();
                if (v > 0.93f)      i.setPixelAt (x, y, Colours::white.withAlpha (0.05f + 0.22f * r.nextFloat()));
                else if (v < 0.22f) i.setPixelAt (x, y, Colours::black.withAlpha (0.10f * r.nextFloat()));
            }
        return i; }();
    return img;
}
void screw (Graphics& g, float x, float y) {
    g.setColour (Colours::black.withAlpha (0.45f)); g.fillEllipse (x - 5, y - 4, 10, 10);
    g.setGradientFill (ColourGradient (Colour (0xfff2f3f5), x - 3, y - 4, Colour (0xff6c7077), x + 3, y + 4, false));
    g.fillEllipse (x - 4.5f, y - 4.5f, 9, 9);
    g.setColour (Colour (0xff3b3e44)); g.drawLine (x - 2.6f, y - 1.6f, x + 2.6f, y + 1.6f, 1.4f);
}
}

BoardLook::BoardLook() {
    setColour (ComboBox::backgroundColourId, Colour (0xff0e0f12));
    setColour (ComboBox::textColourId, Colour (0xffffd58a));
    setColour (ComboBox::arrowColourId, gold);
    setColour (ComboBox::outlineColourId, Colour (0xff6b5730));
    setColour (PopupMenu::backgroundColourId, Colour (0xff15161a));
    setColour (PopupMenu::highlightedBackgroundColourId, Colour (0xff6b5730));
    setColour (TextButton::buttonColourId, Colour (0xff1d1f24));
    setColour (TextButton::buttonOnColourId, Colour (0xff8fd6ff));
    setColour (TextButton::textColourOffId, ink);
    setColour (TextButton::textColourOnId, Colours::black);
}

void BoardLook::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider& s) {
    const auto area = Rectangle<int> (x, y, w, h).toFloat();
    const float r = jmin (area.getWidth(), area.getHeight()) * 0.5f - 1.0f;
    const auto c = area.getCentre();
    const float a = a0 + pos * (a1 - a0);
    const bool light = s.getProperties()["light"];
    for (int i = 0; i <= 10; ++i) {                 // printed scale
        const float t = a0 + (a1 - a0) * (float) i / 10.0f;
        g.setColour ((light ? darkInk : Colours::white).withAlpha ((float) i / 10.0f <= pos + 0.001f ? 0.95f : 0.3f));
        const auto pt = c.getPointOnCircumference (r - 1.5f, t);
        g.fillEllipse (pt.x - 1.4f, pt.y - 1.4f, 2.8f, 2.8f);
    }
    const float k = r - 5.0f;
    for (int i = 5; i >= 1; --i) {                  // soft drop shadow
        g.setColour (Colours::black.withAlpha (0.09f));
        g.fillEllipse (c.x - k - (float) i, c.y - k + 4 - (float) i * 0.5f, (k + (float) i) * 2, (k + (float) i) * 2);
    }
    Path skirt; const int teeth = 28;               // knurled grip, turns with the knob
    for (int i = 0; i < teeth * 2; ++i) {
        const auto pt = c.getPointOnCircumference (i % 2 == 0 ? k : k - 1.8f, a + (float) i * MathConstants<float>::pi / (float) teeth);
        if (i == 0) skirt.startNewSubPath (pt); else skirt.lineTo (pt);
    }
    skirt.closeSubPath();
    g.setGradientFill (ColourGradient (Colour (0xff4b4e56), c.x - k, c.y - k, Colour (0xff08090b), c.x + k, c.y + k, false));
    g.fillPath (skirt);
    const float cap = k * 0.70f;                    // spun aluminium cap
    g.setGradientFill (ColourGradient (Colour (0xfffafbfc), c.x - cap, c.y - cap, Colour (0xff777c85), c.x + cap, c.y + cap, false));
    g.fillEllipse (c.x - cap, c.y - cap, cap * 2, cap * 2);
    for (float q = cap - 2.0f; q > 2.0f; q -= 2.2f) {
        g.setColour (Colours::black.withAlpha (0.07f)); g.drawEllipse (c.x - q, c.y - q, q * 2, q * 2, 0.8f); }
    g.setColour (Colours::black.withAlpha (0.5f)); g.drawEllipse (c.x - cap, c.y - cap, cap * 2, cap * 2, 1.0f);
    Path ptr; ptr.addRoundedRectangle (-1.7f, -k + 1.5f, 3.4f, k * 0.62f, 1.7f);
    const auto tr = AffineTransform::rotation (a).translated (c.x, c.y);
    g.setColour (Colour (0xff101114)); g.strokePath (ptr, PathStrokeType (1.6f), tr);
    g.setColour (Colour (0xffff5a45)); g.fillPath (ptr, tr);
}

void BoardLook::drawToggleButton (Graphics& g, ToggleButton& b, bool over, bool down) {
    auto r = b.getLocalBounds().toFloat();
    const bool on = b.getToggleState();
    if (b.getButtonText().isNotEmpty()) {          // small checkbox
        auto box = r.removeFromLeft (18).withSizeKeepingCentre (14, 14);
        g.setColour (on ? gold : Colour (0xff1d1f24)); g.fillRoundedRectangle (box, 3);
        g.setColour (ink.withAlpha (0.8f)); g.setFont (13.0f); g.drawText (b.getButtonText(), r.withTrimmedLeft (4), Justification::centredLeft);
        return;
    }
    const float cx = r.getCentreX(), ly = 11.0f;    // jewel LED
    if (on) { g.setGradientFill (ColourGradient (Colour (0xccff4a30), cx, ly, Colour (0x00ff4a30), cx + 22, ly, true)); g.fillEllipse (cx - 22, ly - 22, 44, 44); }
    g.setGradientFill (ColourGradient (Colour (0xffd9dce1), cx, ly - 9, Colour (0xff55595f), cx, ly + 9, false)); g.fillEllipse (cx - 8, ly - 8, 16, 16);
    g.setGradientFill (ColourGradient (on ? Colour (0xfffff0d0) : Colour (0xff7a3a32), cx - 2, ly - 3, on ? Colour (0xffff2a12) : Colour (0xff2a0b08), cx + 5, ly + 5, true));
    g.fillEllipse (cx - 5.5f, ly - 5.5f, 11, 11);

    const float cy = 46.0f;                         // chrome footswitch with hex nut
    g.setColour (Colours::black.withAlpha (0.35f)); g.fillEllipse (cx - 22, cy - 18, 44, 44);
    Path nut; nut.addPolygon ({ cx, cy }, 6, 21.0f, 0.3f);
    g.setGradientFill (ColourGradient (Colour (0xfff5f6f8), cx - 18, cy - 18, Colour (0xff6e737b), cx + 18, cy + 18, false)); g.fillPath (nut);
    g.setColour (Colours::black.withAlpha (0.35f)); g.strokePath (nut, PathStrokeType (1.0f));
    g.setColour (Colour (0xff3d4046)); g.fillEllipse (cx - 14, cy - 14, 28, 28);
    const float d = down ? 21.0f : 23.0f, dy = down ? cy + 1.5f : cy;
    g.setGradientFill (ColourGradient (over ? Colours::white : Colour (0xfff0f2f4), cx - 5, dy - 7, Colour (0xff747a83), cx + 11, dy + 11, true));
    g.fillEllipse (cx - d / 2, dy - d / 2, d, d);
}

// ---------------------------------------------------------------- pedal
Pedal::Pedal (BoardProcessor& p, String t, Colour c, String onId, String onText) : proc (p), title (std::move (t)), colour (c) {
    ignoreUnused (onText);
    setBufferedToImage (true);
    foot.setClickingTogglesState (true);
    foot.setTitle (title + " on or off");
    addAndMakeVisible (foot);
    fa = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, onId, foot);
}
void Pedal::knob (const String& id, const String& label) {
    auto* s = knobs.add (new Slider (Slider::RotaryHorizontalVerticalDrag, Slider::NoTextBox));
    s->setPopupDisplayEnabled (true, false, getTopLevelComponent());
    s->setTitle (title + " " + label);
    addAndMakeVisible (s);
    sa.add (new AudioProcessorValueTreeState::SliderAttachment (proc.apvts, id, *s));
    s->setDoubleClickReturnValue (true, proc.apvts.getParameter (id)->convertFrom0to1 (proc.apvts.getParameter (id)->getDefaultValue()));
    s->textFromValueFunction = [] (double v) { return String (v, 2); };
    auto* l = labels.add (new Label ({}, label));
    l->setJustificationType (Justification::centred);
    l->setFont (FontOptions (11.5f, Font::bold));
    s->getProperties().set ("light", isLight (colour));
    l->setColour (Label::textColourId, isLight (colour) ? darkInk : ink);
    l->setMinimumHorizontalScale (0.8f);
    addAndMakeVisible (l);
}
void Pedal::choice (const String& id) {
    combo = std::make_unique<ComboBox>();
    combo->addItemList (proc.apvts.getParameter (id)->getAllValueStrings(), 1);
    addAndMakeVisible (*combo);
    ca = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, *combo);
}
void Pedal::extra (const String& id, const String& text) {
    extraButton = std::make_unique<TextButton> (text);
    extraButton->setClickingTogglesState (true);
    addAndMakeVisible (*extraButton);
    ea = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, id, *extraButton);
}
void Pedal::paint (Graphics& g) {
    auto r = getLocalBounds().toFloat().reduced (4, 6);
    const bool light = isLight (colour);
    const Colour text = light ? darkInk : ink;
    for (int i = 9; i >= 1; --i) {                          // shadow on the board
        g.setColour (Colours::black.withAlpha (0.07f));
        g.fillRoundedRectangle (r.translated (0, 7).expanded ((float) i * 0.45f), 16); }
    g.setColour (colour.darker (0.75f)); g.fillRoundedRectangle (r.translated (0, 3), 15);   // side wall
    Path body; body.addRoundedRectangle (r.withTrimmedBottom (3), 15);
    {
        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (body);
        ColourGradient paintJob (colour.brighter (0.35f), r.getX(), r.getY(), colour.darker (0.45f), r.getRight(), r.getBottom(), false);
        paintJob.addColour (0.45, colour);
        g.setGradientFill (paintJob); g.fillAll();
        g.setTiledImageFill (grain(), 0, 0, 1.0f); g.fillAll();   // sparkle finish

        // artwork unique to each pedal
        g.setColour (text.withAlpha (0.13f));
        const float artY = r.getBottom() - 128.0f;
        if (title.contains ("REVERB")) {                     // light rays rising
            for (int i = -7; i <= 7; ++i) g.drawLine (r.getCentreX(), artY + 46, r.getCentreX() + (float) i * 34.0f, artY - 70, 2.0f);
        } else if (title.contains ("DELAY")) {               // echoes
            for (int i = 0; i < 9; ++i) { const float q = 16.0f + (float) i * 19.0f; g.drawEllipse (r.getCentreX() - q, artY - q * 0.5f, q * 2, q, 1.6f); }
        } else if (title.contains ("MOD")) {                 // waves
            for (int line = 0; line < 5; ++line) { Path wave;
                for (float x = r.getX(); x <= r.getRight(); x += 4) {
                    const float y = artY - 34 + (float) line * 9 + 9 * std::sin (x * 0.055f + (float) line * 0.7f);
                    if (x == r.getX()) wave.startNewSubPath (x, y); else wave.lineTo (x, y); }
                g.strokePath (wave, PathStrokeType (1.6f)); }
        } else if (title.contains ("DRIVE")) {               // bolts of sunlight
            for (float x = r.getX() - 80; x < r.getRight(); x += 24) g.drawLine (x, artY + 26, x + 62, artY - 36, 6.0f);
        } else if (title.contains ("AMP")) {                 // grille cloth
            const auto cloth = Rectangle<float> (r.getX() + 16, artY + 1, r.getWidth() - 32, 21);
            g.setColour (Colour (0xff17120d)); g.fillRoundedRectangle (cloth, 5);
            g.setColour (Colour (0x55d8c49a));
            for (float x = cloth.getX() + 3; x < cloth.getRight(); x += 5) g.drawVerticalLine ((int) x, cloth.getY() + 3, cloth.getBottom() - 3);
            for (float y = cloth.getY() + 4; y < cloth.getBottom(); y += 4) g.drawHorizontalLine ((int) y, cloth.getX() + 3, cloth.getRight() - 3);
            g.setColour (gold); g.drawRoundedRectangle (cloth, 5, 1.5f);
        } else {
            Path star; star.addStar ({ r.getCentreX(), artY - 12 }, 8, 9.0f, 26.0f);
            g.setColour (text.withAlpha (0.22f)); g.fillPath (star);
            g.drawEllipse (r.getCentreX() - 32, artY - 44, 64, 64, 1.5f);
        }
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.20f), r.getX(), r.getY(), Colours::white.withAlpha (0.0f), r.getX() + r.getWidth() * 0.55f, r.getY() + r.getHeight() * 0.45f, false));
        g.fillAll();                                         // gloss
    }
    g.setColour (Colours::white.withAlpha (0.45f)); g.drawRoundedRectangle (r.withTrimmedBottom (3).reduced (0.8f), 14, 1.2f);
    g.setColour (text.withAlpha (0.35f)); g.drawRoundedRectangle (r.withTrimmedBottom (3).reduced (7), 10, 1.0f);
    for (float x : { r.getX() + 13, r.getRight() - 13 })
        for (float y : { r.getY() + 13, r.getBottom() - 16 }) screw (g, x, y);

    // nameplate
    auto plate = getLocalBounds().withTrimmedBottom (80).removeFromBottom (28).reduced (12, 1).toFloat();
    g.setColour (light ? darkInk : Colour (0xfff1e7cf)); g.fillRoundedRectangle (plate, 5);
    g.setColour (light ? Colour (0xfff1e7cf) : darkInk);
    g.setFont (FontOptions (Font::getDefaultSerifFontName(), 16.0f, Font::bold));
    g.drawFittedText (title.replace (" ", "\n", false).replace ("\n", " "), plate.toNearestInt().reduced (3, 0), Justification::centred, 1, 0.6f);
}
void Pedal::resized() {
    auto r = getLocalBounds().reduced (10, 14);
    foot.setBounds (r.removeFromBottom (68).withSizeKeepingCentre (60, 68));
    r.removeFromBottom (28);   // nameplate
    if (combo) { combo->setBounds (r.removeFromBottom (24).reduced (6, 0)); r.removeFromBottom (4); }
    if (extraButton) { extraButton->setBounds (r.removeFromBottom (24).reduced (12, 0)); r.removeFromBottom (4); }
    const int n = knobs.size(); if (n == 0) return;
    const int cols = n == 1 ? 1 : (getWidth() >= 260 ? 3 : 2);
    const int rows = (n + cols - 1) / cols;
    const int cw = r.getWidth() / cols, ch = jmin (74, r.getHeight() / rows);
    const int y0 = r.getY() + (r.getHeight() - ch * rows) / 2;
    for (int i = 0; i < n; ++i) {
        const int row = i / cols, inRow = jmin (cols, n - row * cols);
        Rectangle<int> cell (r.getX() + (r.getWidth() - inRow * cw) / 2 + (i % cols) * cw, y0 + row * ch, cw, ch);
        labels[i]->setBounds (cell.removeFromBottom (15));
        knobs[i]->setBounds (cell.withSizeKeepingCentre (jmin (cw, cell.getHeight()), cell.getHeight()));
    }
}

// ---------------------------------------------------------------- board
BoardView::BoardView (BoardProcessor& p) : proc (p) {
    auto make = [this] (OwnedArray<Pedal>& row, const char* t, uint32 c, const char* on) {
        auto* x = row.add (new Pedal (proc, t, Colour (c), on)); addAndMakeVisible (x); return x; };
    auto* gate = make (row1, "GATE", 0xff3a3f47, "gate_on");     gate->knob ("gate_thr", "THRESHOLD");
    auto* comp = make (row1, "COMP", 0xff1f6fb2, "comp_on");     comp->knob ("comp_sus", "SUSTAIN"); comp->knob ("comp_lvl", "LEVEL");
    auto* swl  = make (row1, "SWELL", 0xff6b4aa8, "swell_on");   swl->knob ("swell_time", "TIME");
    auto* d1   = make (row1, "LIGHT DRIVE", 0xffd9a62e, "d1_on"); d1->knob ("d1_drive", "DRIVE"); d1->knob ("d1_tone", "TONE"); d1->knob ("d1_lvl", "LEVEL");
    auto* d2   = make (row1, "BIG DRIVE", 0xffb32424, "d2_on");  d2->knob ("d2_drive", "DRIVE"); d2->knob ("d2_tone", "TONE"); d2->knob ("d2_lvl", "LEVEL");
    auto* amp  = make (row1, "AMP + CAB", 0xff2b2724, "amp_on");
    amp->knob ("amp_gain", "GAIN"); amp->knob ("amp_bass", "BASS"); amp->knob ("amp_mid", "MID"); amp->knob ("amp_treb", "TREBLE"); amp->knob ("amp_pres", "PRESENCE");

    auto* mod = make (row2, "MODULATION", 0xff8fd3c4, "mod_on"); mod->knob ("mod_rate", "RATE"); mod->knob ("mod_depth", "DEPTH"); mod->knob ("mod_mix", "MIX"); mod->choice ("mod_type");
    for (int i = 1; i <= 2; ++i) {
        auto* d = make (row2, i == 1 ? "DELAY 1" : "DELAY 2", i == 1 ? 0xffe9e2cf : 0xff2f7d4f, i == 1 ? "dl1_on" : "dl2_on");
        const String s = "dl" + String (i);
        d->knob (s + "_fb", "REPEATS"); d->knob (s + "_mix", "MIX"); d->knob (s + "_tone", "TONE"); d->knob (s + "_mod", "WOBBLE"); d->choice (s + "_div");
    }
    auto* rv = make (row2, "AMBIENT REVERB", 0xff18306b, "rv_on");
    rv->knob ("rv_decay", "DECAY"); rv->knob ("rv_mix", "MIX"); rv->knob ("rv_shim", "SHIMMER"); rv->knob ("rv_tone", "TONE"); rv->extra ("rv_freeze", "FREEZE");

    for (auto* c : std::initializer_list<Component*> { &tones, &save, &importButton, &folder, &tapButton, &sync, &bpm, &in, &out, &ir }) addAndMakeVisible (c);
    auto bar = [] (Slider& s, const String& suffix) {
        s.setSliderStyle (Slider::LinearBar); s.setColour (Slider::trackColourId, Colour (0xff55482a));
        s.setColour (Slider::textBoxTextColourId, ink); s.setTextValueSuffix (suffix); };
    bar (bpm, " BPM"); bar (in, " dB in"); bar (out, " dB out");
    bpmA = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "bpm", bpm);
    inA = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "in", in);
    outA = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "out", out);
    for (auto* s : { &bpm, &in, &out }) { s->textFromValueFunction = [s] (double v) { return String (v, s->getTextValueSuffix() == " BPM" ? 0 : 1); }; s->updateText(); }
    sync.setButtonText ("Use DAW tempo");
    syncA = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "sync", sync);

    refreshTones();
    tones.onChange = [this] {
        const int id = tones.getSelectedId();
        if (id >= 1 && id < 1000) proc.loadFactory (id - 1);
        else if (id >= 1000 && ! proc.loadTone (userFiles[id - 1000]))
            AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Worship Board", "That file is not a Worship Board tone.");
    };
    tapButton.onClick = [this] { tap(); };
    save.onClick = [this] {
        chooser = std::make_unique<FileChooser> ("Save your tone", BoardProcessor::presetFolder().getChildFile ("My Tone.worshiptone"), "*.worshiptone");
        chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting, [this] (const FileChooser& fc) {
            if (fc.getResult() == File()) return;
            if (! proc.saveTone (fc.getResult().withFileExtension ("worshiptone")))
                AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Worship Board", "Could not save the tone.");
            refreshTones(); });
    };
    importButton.onClick = [this] {
        chooser = std::make_unique<FileChooser> ("Open a shared tone", File::getSpecialLocation (File::userHomeDirectory), "*.worshiptone");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& fc) {
            const auto f = fc.getResult(); if (! f.existsAsFile()) return;
            if (! proc.loadTone (f)) { AlertWindow::showMessageBoxAsync (MessageBoxIconType::WarningIcon, "Worship Board", "That file is not a Worship Board tone."); return; }
            const auto dest = BoardProcessor::presetFolder().getChildFile (f.getFileName());
            if (! dest.existsAsFile()) f.copyFileTo (dest);
            refreshTones(); });
    };
    folder.onClick = [] { BoardProcessor::presetFolder().revealToUser(); };
    ir.onClick = [this] {
        if (proc.hasIR()) { proc.clearIR(); return; }
        chooser = std::make_unique<FileChooser> ("Load a cabinet IR", File::getSpecialLocation (File::userHomeDirectory), "*.wav;*.aif;*.aiff");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& fc) { proc.loadIR (fc.getResult()); });
    };
    setBufferedToImage (true);
    setSize (W, H);
    startTimerHz (10);
}

void BoardView::refreshTones() {
    tones.clear (dontSendNotification);
    tones.addSectionHeading ("Starter tones");
    const auto names = BoardProcessor::factoryNames();
    for (int i = 0; i < names.size(); ++i) tones.addItem (names[i], i + 1);
    userFiles = BoardProcessor::presetFolder().findChildFiles (File::findFiles, false, "*.worshiptone");
    userFiles.sort();
    if (! userFiles.isEmpty()) tones.addSectionHeading ("My tones");
    for (int i = 0; i < userFiles.size(); ++i) tones.addItem (userFiles[i].getFileNameWithoutExtension(), 1000 + i);
    tones.setText (proc.toneName, dontSendNotification);
}

void BoardView::tap() {
    const double now = Time::getMillisecondCounterHiRes();
    const double gap = now - lastTap; lastTap = now;
    if (gap > 270 && gap < 1500) { proc.setValue ("sync", 0); proc.setValue ("bpm", (float) (60000.0 / gap)); }
}

void BoardView::timerCallback() {
    ir.setButtonText (proc.hasIR() ? "Remove cab IR" : "Load cab IR");
}

void BoardView::paint (Graphics& g) {
    g.setGradientFill (ColourGradient (Colour (0xff1b1d27), 0, 0, Colour (0xff050506), 0, (float) H, false));
    g.fillAll();
    auto beam = [&g] (float x, float y, Colour c, float radius) {       // stage lights
        g.setGradientFill (ColourGradient (c, x, y, c.withAlpha (0.0f), x + radius, y, true));
        g.fillEllipse (x - radius, y - radius, radius * 2, radius * 2); };
    beam (180, 0, Colour (0x503b6cff), 520); beam (1040, 0, Colour (0x45a04bff), 520); beam (600, (float) H, Colour (0x30ffb347), 620);

    for (int y : { 80, 420 }) {                                          // pedalboard with aluminium rails
        const Rectangle<float> deck (12.0f, (float) y, W - 24.0f, 326.0f);
        g.setColour (Colour (0xd0101114)); g.fillRoundedRectangle (deck, 14);
        for (float ry = deck.getY() + 26; ry < deck.getBottom() - 30; ry += 74) {
            g.setGradientFill (ColourGradient (Colour (0xff55585f), 0, ry, Colour (0xff1c1d21), 0, ry + 34, false));
            g.fillRoundedRectangle (deck.getX() + 10, ry, deck.getWidth() - 20, 34, 5);
            g.setColour (Colours::white.withAlpha (0.18f)); g.drawHorizontalLine ((int) ry + 1, deck.getX() + 14, deck.getRight() - 14);
        }
        g.setColour (Colour (0xff6b5730)); g.drawRoundedRectangle (deck, 14, 1.5f);
    }

    const Colour leads[] = { Colour (0xffd9a62e), Colour (0xffc43c3c), Colour (0xff2f8fd0), Colour (0xff48a868), Colour (0xff8a5cc8) };
    auto cables = [&] (OwnedArray<Pedal>& row) {                         // patch cables
        for (int i = 0; i + 1 < row.size(); ++i) {
            const auto a = row[i]->getBounds().toFloat(), b = row[i + 1]->getBounds().toFloat();
            const float y = a.getY() + a.getHeight() * 0.62f;
            Path p; p.startNewSubPath (a.getRight() - 6, y);
            p.cubicTo (a.getRight() + 16, y + 46, b.getX() - 16, y + 46, b.getX() + 6, y);
            g.setColour (Colours::black.withAlpha (0.6f)); g.strokePath (p, PathStrokeType (8.0f), AffineTransform::translation (0, 3));
            g.setColour (leads[i % 5]); g.strokePath (p, PathStrokeType (5.0f, PathStrokeType::curved, PathStrokeType::rounded));
            g.setColour (Colour (0xffc9ccd2));
            g.fillRoundedRectangle (a.getRight() - 6, y - 6, 10, 12, 2); g.fillRoundedRectangle (b.getX() - 4, y - 6, 10, 12, 2);
        }
    };
    cables (row1); cables (row2);

    g.setFont (FontOptions (Font::getDefaultSerifFontName(), 30.0f, Font::bold));
    g.setColour (Colours::black); g.drawText ("Worship Board", 23, 15, 250, 36, Justification::centredLeft);
    g.setGradientFill (ColourGradient (Colour (0xffffe9b0), 0, 18, Colour (0xffc18f36), 0, 48, false));
    g.drawText ("Worship Board", 22, 13, 250, 36, Justification::centredLeft);
    g.setColour (ink.withAlpha (0.55f)); g.setFont (FontOptions (11.0f));
    g.drawText ("CLEAN  |  DRIVE  |  AMBIENT", 24, 48, 240, 16, Justification::centredLeft);
}

void BoardView::resized() {
    tones.setBounds (270, 18, 210, 30);
    save.setBounds (488, 18, 86, 30); importButton.setBounds (580, 18, 70, 30); folder.setBounds (656, 18, 84, 30);
    bpm.setBounds (756, 18, 84, 30); tapButton.setBounds (846, 18, 48, 30);
    in.setBounds (906, 18, 130, 30); out.setBounds (1046, 18, 134, 30);
    sync.setBounds (756, 52, 140, 20); ir.setBounds (1046, 52, 134, 20);
    auto lay = [] (OwnedArray<Pedal>& row, Rectangle<int> area, int gap, std::initializer_list<int> widths) {
        int i = 0; for (int w : widths) { row[i++]->setBounds (area.removeFromLeft (w)); area.removeFromLeft (gap); } };
    lay (row1, { 30, 86, 1150, 314 }, 12, { 96, 142, 96, 214, 214, 318 });
    lay (row2, { 26, 426, 1158, 314 }, 16, { 262, 278, 278, 292 });
}

BoardEditor::BoardEditor (BoardProcessor& p) : AudioProcessorEditor (&p), view (p) {
    setLookAndFeel (&look);
    addAndMakeVisible (view);
    setResizable (true, true);
    setResizeLimits (W * 7 / 10, H * 7 / 10, W * 8 / 5, H * 8 / 5);
    getConstrainer()->setFixedAspectRatio ((double) W / H);
    setSize (W, H);
}
BoardEditor::~BoardEditor() { setLookAndFeel (nullptr); }
void BoardEditor::resized() { view.setTransform (AffineTransform::scale ((float) getWidth() / W)); view.setBounds (0, 0, W, H); }

juce::AudioProcessorEditor* BoardProcessor::createEditor() { return new BoardEditor (*this); }
