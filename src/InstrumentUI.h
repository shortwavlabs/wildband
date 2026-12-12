// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
// WILDBAND's prototype interface parts, shared by the standalone (Main.cpp) and the plug-ins' editor (Plugin.cpp): the
// colours, the look of the knobs and the DEPTH slider, the TUNE dial, KORUPT's and ROOM's panels and the patch bay. Deliberately plain
// (docs/UI-AND-BLENDER-DIRECTION.md: interaction first). Nothing here touches an audio device, the microphone or a file.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "Instrument.h"
#include "KeyWatch.h"
#include "PatchEdit.h"

namespace wildband::ui
{

// kRoom: the microphone (MIC, `room.*`); kSpace: ROOM, the filter, delay and reverb (`space.*`); kKorupt: KORUPT (`korupt.*`)
inline const juce::Colour kOrange (0xffF59E0B), kRadio (0xff38BDF8), kRoom (0xff34D399), kSpace (0xffA78BFA), kLocal (0xff9CA3AF), kPanel (0xff1C1917), kBack (0xff0C0A09), kText (0xffE7E5E4),
                          kKorupt (0xffF43F5E), kLoop (0xffA3E635);
inline juce::Colour moduleColour (int module)
{
    switch (module)
    {
        case kModRadio: return kRadio;
        case kModRoom: return kRoom;
        case kModSpace: return kSpace;
        case kModLocal: return kLocal;
        case kModLoop: return kLoop;
        case kModKorupt: return kKorupt;
        case kModMixer: case kModMaster: return kText;
        default: return kOrange;      // the voice: the resonator, DISSOLVE, RINGS
    }
}

// ---------------------------------------------------------------------------------------------------------------------
struct Look final : juce::LookAndFeel_V4
{
    /** The DEPTH slider: a track with a centre mark, filled from the centre toward the thumb. */
    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float minPos, float maxPos, juce::Slider::SliderStyle style, juce::Slider& s) override
    {
        if (! s.getProperties().contains ("bipolar")) return LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, pos, minPos, maxPos, style, s);
        const float midY = (float) y + (float) h * 0.5f, centre = (float) x + (float) w * 0.5f;
        g.setColour (kPanel.brighter (0.5f));
        g.fillRoundedRectangle ((float) x, midY - 3.0f, (float) w, 6.0f, 3.0f);
        g.setColour (pos >= centre ? kOrange : kRadio);                       // also told apart by side and by the signed number
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (juce::jmin (pos, centre), midY - 3.0f, juce::jmax (pos, centre), midY + 3.0f));
        g.setColour (kText);
        g.fillRect (centre - 1.0f, midY - 9.0f, 2.0f, 18.0f);
        g.fillEllipse (juce::Rectangle<float> (14.0f, 14.0f).withCentre ({ pos, midY }));
    }

    juce::Image knobStrip;   // optional Blender-rendered filmstrip (vertical, square frames), used by the TUNE knob

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s) override
    {
        const auto area = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (6.0f);
        const float size = juce::jmin (area.getWidth(), area.getHeight()), radius = size * 0.5f, angle = a0 + pos * (a1 - a0);
        const auto centre = area.getCentre();
        if (knobStrip.isValid() && s.getProperties().contains ("rendered"))
        {
            const int frame = knobStrip.getWidth(), frames = knobStrip.getHeight() / frame;
            const int index = juce::jlimit (0, frames - 1, juce::roundToInt (pos * (float) (frames - 1)));
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            g.drawImage (knobStrip, juce::roundToInt (centre.x - radius), juce::roundToInt (centre.y - radius), juce::roundToInt (size), juce::roundToInt (size),
                         0, index * frame, frame, frame);
            return;
        }
        g.setColour (kPanel.brighter (0.25f));
        g.fillEllipse (juce::Rectangle<float> (size, size).withCentre (centre).reduced (5.0f));
        juce::Path track, value;
        track.addCentredArc (centre.x, centre.y, radius - 2, radius - 2, 0, a0, a1, true);
        value.addCentredArc (centre.x, centre.y, radius - 2, radius - 2, 0, a0, angle, true);
        g.setColour (kPanel.brighter (0.5f));
        g.strokePath (track, juce::PathStrokeType (3.0f));
        g.setColour (s.hasKeyboardFocus (false) || s.getProperties().contains ("learn") ? juce::Colours::white : kOrange);
        g.strokePath (value, juce::PathStrokeType (3.0f));
        g.drawLine ({ centre.getPointOnCircumference (radius * 0.3f, angle), centre.getPointOnCircumference (radius - 8.0f, angle) }, 3.0f);
    }
};

/** The TUNE dial: station arcs, clean zones and the needle. It shows where the knob is, not a radio frequency. */
struct StationDial final : juce::Component
{
    std::function<void (int)> onPick;        // a station's cell was clicked
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (onPick) onPick (juce::jlimit (0, kNumStations - 1, (int) ((float) e.x / (float) juce::jmax (1, getWidth()) * kNumStations)));
    }
    std::array<Station, kNumStations> stations;
    float tune = 0;
    int tuned = 0;
    Radio::State state = Radio::State::Idle;

    void paint (juce::Graphics& g) override
    {
        const auto area = getLocalBounds().toFloat().reduced (2.0f);
        g.setColour (kPanel);
        g.fillRoundedRectangle (area, 6.0f);
        const float slot = area.getWidth() / kNumStations;
        for (int i = 0; i < kNumStations; ++i)
        {
            const auto cell = juce::Rectangle<float> (area.getX() + slot * (float) i, area.getY(), slot, area.getHeight());
            const auto clean = cell.withSizeKeepingCentre (slot * 0.4f, cell.getHeight()).removeFromBottom (8.0f);
            g.setColour (i == tuned ? kRadio.withAlpha (state == Radio::State::Playing ? 1.0f : 0.45f) : kPanel.brighter (0.5f));
            g.fillRect (clean);                                             // the clean-reception zone of each arc
            g.setColour (i == tuned ? kText : kText.withAlpha (0.5f));
            g.setFont (12.0f);
            g.drawFittedText (stations[(size_t) i].name, cell.reduced (4.0f, 2.0f).withTrimmedBottom (10.0f).toNearestInt(), juce::Justification::centred, 2);
            g.setColour (kBack);
            g.drawVerticalLine (juce::roundToInt (cell.getRight()), area.getY(), area.getBottom());
        }
        g.setColour (kOrange);
        g.fillRect (area.getX() + tune * area.getWidth() - 1.5f, area.getY(), 3.0f, area.getHeight());
    }
};

/** ROOM (docs/p1/ROOM.md, RM-17): on/off, CLEAR and its nine knobs, the same in every shell. Each shell binds them: the
    plug-ins to their host parameters, the standalone to the instrument. Nothing here acts by itself. */
inline constexpr const char* kModelTip = "The resonator's model: PITCH = note, SHAPE = structure, TONE = brightness, FEEDBACK = decay, DRIFT = position.";
/** What a control's label adds for MIDI (A72): " ?" while LEARN waits for it, else its controller or note */
inline juce::String learnt (int cc, int note, bool waiting) { return waiting ? " ?" : cc >= 0 ? " cc" + juce::String (cc) : note >= 0 ? " n" + juce::String (note) : juce::String(); }
/** LEARN on a control with no drag (MODEL's box, A72): a press while LEARN is on arms it; the box still opens */
struct OnPress final : juce::MouseListener
{
    std::function<void()> action;
    void mouseDown (const juce::MouseEvent&) override { if (action) action(); }
};

struct RoomPanel final : juce::Component
{
    juce::TextButton on, clear;
    std::array<juce::TextButton, 3> parts;      // FILTER's, DELAY's and REVERB's own switches (UI-12, A56)
    std::array<juce::Slider, kNumSpaceParams> knobs;
    std::array<juce::Label, kNumSpaceParams> names;

    RoomPanel()
    {
        on.setButtonText ("ROOM");
        on.setClickingTogglesState (true);
        on.setColour (juce::TextButton::buttonOnColourId, kSpace);
        on.setColour (juce::TextButton::textColourOnId, kBack);
        on.setTooltip ("ROOM: its three processors (FILTER, DELAY, REVERB) on, or bypassed, wherever they are cabled. A setting of the patch: saved with it, not automated");
        clear.setButtonText ("CLEAR");
        clear.setTooltip ("Empties ROOM's delay and reverb at once (ROOM only: PANIC silences the whole instrument)");
        addAndMakeVisible (on);
        addAndMakeVisible (clear);
        static const char* partIDs[] = { "filterOn", "delayOn", "reverbOn" };
        static const char* partNames[] = { "FILTER", "DELAY", "REVERB" };
        for (size_t k = 0; k < 3; ++k)
        {
            parts[k].setComponentID (partIDs[k]);
            parts[k].setButtonText (partNames[k]);
            parts[k].setClickingTogglesState (true);
            parts[k].setColour (juce::TextButton::buttonOnColourId, kSpace);
            parts[k].setColour (juce::TextButton::textColourOnId, kBack);
            parts[k].setTooltip (juce::String (partNames[k]) + " on, or bypassed, wherever it is cabled, on its own. A setting of the patch: saved with it, not automated");
            addAndMakeVisible (parts[k]);
        }
        for (int i = 0; i < kNumSpaceParams; ++i)
        {
            auto& k = knobs[(size_t) i];
            k.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            k.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            k.setTitle (juce::String ("ROOM ") + spaceParamNames[i]);
            addAndMakeVisible (k);
            names[(size_t) i].setJustificationType (juce::Justification::centredTop);
            names[(size_t) i].setFont (juce::FontOptions (11.0f, juce::Font::bold));
            names[(size_t) i].setText (spaceParamNames[i], juce::dontSendNotification);
            addAndMakeVisible (names[(size_t) i]);
        }
    }
    /** The patch played's three switches; ROOM on when all three are, off when none is, MIXED otherwise (UI-12) */
    void show (const std::array<int, 3>& s)
    {
        const bool all = s == std::array<int, 3> { 1, 1, 1 }, none = s == std::array<int, 3> { 0, 0, 0 };
        const juce::String text = all || none ? "ROOM" : "ROOM: MIXED";
        if (on.getToggleState() == all && on.getButtonText() == text && parts[0].getToggleState() == (s[0] == 1)
            && parts[1].getToggleState() == (s[1] == 1) && parts[2].getToggleState() == (s[2] == 1)) return;
        on.setToggleState (all, juce::dontSendNotification);
        on.setButtonText (text);
        for (size_t k = 0; k < 3; ++k) parts[k].setToggleState (s[k] == 1, juce::dontSendNotification);
        repaint();
    }
    /** A knob's name, with its controller or the LEARN prompt under it, as the ten have. */
    void label (int i, int cc, bool waiting)
    {
        names[(size_t) i].setText (juce::String (spaceParamNames[i]) + "\n" + (waiting ? "move a control" : cc >= 0 ? "cc " + juce::String (cc) : ""), juce::dontSendNotification);
        waiting ? (void) knobs[(size_t) i].getProperties().set ("learn", true) : (void) knobs[(size_t) i].getProperties().remove ("learn");
    }
    void labelClear (int cc, int note, bool waiting) { clear.setButtonText ("CLEAR" + learnt (cc, note, waiting)); }      // A72
    void paint (juce::Graphics& g) override
    {
        g.setColour (kPanel);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
        g.setColour (kSpace.withAlpha (on.getToggleState() ? 0.9f : 0.3f));
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 6.0f, 1.0f);
    }
    void resized() override
    {
        auto area = getLocalBounds().reduced (8, 6);
        auto side = area.removeFromLeft (84);
        on.setBounds (side.removeFromTop (side.getHeight() / 2).reduced (0, 4));
        clear.setBounds (side.reduced (0, 4));
        area.removeFromLeft (6);
        auto switches = area.removeFromLeft (70);
        const int h = switches.getHeight() / 3;
        for (auto& b : parts) b.setBounds (switches.removeFromTop (h).reduced (0, 2));
        area.removeFromLeft (8);
        const int w = area.getWidth() / kNumSpaceParams;
        for (int i = 0; i < kNumSpaceParams; ++i)
        {
            auto cell = area.removeFromLeft (w);
            names[(size_t) i].setBounds (cell.removeFromBottom (28));
            knobs[(size_t) i].setBounds (cell);
        }
    }
};

/** VOICE's settings of the patch (UI-12, A56): DISSOLVE A's and B's wet, VOICE WET's LEVEL and REFERENCE on or bypassed.
    Development controls: each the patch's own setting, saved with it, not a host parameter. Its owner hands `edit` the change */
struct VoiceRow final : juce::Component
{
    std::array<juce::Slider, 3> values;      // DISSOLVE A's wet, DISSOLVE B's wet, VOICE WET's LEVEL
    std::array<juce::Label, 3> names;
    juce::TextButton reference;
    std::function<void (std::function<void (PatchState&)>)> edit;

    VoiceRow()
    {
        static const char* ids[] = { "dissolveAWet", "dissolveBWet", "voiceLevel" };
        static const char* texts[] = { "DISSOLVE A WET", "DISSOLVE B WET", "VOICE WET LEVEL" };
        static const char* tips[] = { "How much of DISSOLVE A's grains its output carries, 0 to 1",
                                      "How much of DISSOLVE B's grains its output carries, 0 to 1",
                                      "VOICE WET's LEVEL: the gain on its ENGINE input, 0 to 4 (1 is unity)" };
        for (size_t i = 0; i < 3; ++i)
        {
            auto& v = values[i];
            v.setComponentID (ids[i]);
            v.setSliderStyle (juce::Slider::LinearHorizontal);
            v.setTextBoxStyle (juce::Slider::TextBoxRight, false, 40, 20);
            v.setRange (0.0, i == 2 ? 4.0 : 1.0, 0.0);
            v.setNumDecimalPlacesToDisplay (2);
            v.setTooltip (juce::String (tips[i]) + ". A setting of the patch: saved with it, not automated");
            v.onValueChange = [this, i] {
                const float x = (float) values[i].getValue();
                if (edit) edit ([i, x] (PatchState& s) { (i == 0 ? s.wetA : i == 1 ? s.wetB : s.voiceLevel) = x; });
            };
            addAndMakeVisible (v);
            names[i].setText (texts[i], juce::dontSendNotification);
            names[i].setFont (juce::FontOptions (11.0f, juce::Font::bold));
            names[i].setJustificationType (juce::Justification::centredRight);
            addAndMakeVisible (names[i]);
        }
        reference.setComponentID ("reference");
        reference.setButtonText ("REFERENCE ON");
        reference.setClickingTogglesState (true);
        reference.setColour (juce::TextButton::buttonOnColourId, kOrange);
        reference.setColour (juce::TextButton::textColourOnId, kBack);
        reference.setTooltip ("The REFERENCE module on, or bypassed (its input passes), wherever it is cabled. A setting of the patch: saved with it, not automated");
        reference.onClick = [this] { const int on = reference.getToggleState() ? 1 : 0; if (edit) edit ([on] (PatchState& s) { s.reference = on; }); };
        addAndMakeVisible (reference);
    }
    void label (int i, int cc, bool waiting)      // A72: a controller on each (OD-20)
    {
        static const char* texts[] = { "DISSOLVE A WET", "DISSOLVE B WET", "VOICE WET LEVEL" };
        names[(size_t) i].setText (texts[i] + learnt (cc, -1, waiting), juce::dontSendNotification);
    }
    /** The patch played's values, exactly; a value being dragged is left to the hand */
    void show (const PatchState& s)
    {
        const float x[] = { s.wetA, s.wetB, s.voiceLevel };
        for (size_t i = 0; i < 3; ++i)
            if (! values[i].isMouseButtonDown() && ! juce::exactlyEqual (values[i].getValue(), (double) x[i])) values[i].setValue ((double) x[i], juce::dontSendNotification);
        reference.setToggleState (s.reference == 1, juce::dontSendNotification);
    }
    void resized() override
    {
        auto area = getLocalBounds();
        reference.setBounds (area.removeFromRight (120));
        area.removeFromRight (12);
        const int w = area.getWidth() / 3;
        for (size_t i = 0; i < 3; ++i)
        {
            auto cell = area.removeFromLeft (w);
            names[i].setBounds (cell.removeFromLeft (110));
            values[i].setBounds (cell.reduced (4, 0));
        }
    }
};

/** MODE's three (UI-12 f): what each does, on VOICE WET and VOICE BLEND only */
inline const char* const kVoiceModeTips[3] = {
    "VOICE WET plays its ENGINE input, times its LEVEL. MODE acts on VOICE WET and VOICE BLEND only, not on the whole instrument",
    "VOICE BLEND passes its DRY input alone and VOICE WET is silent, for comparison. MODE acts on VOICE WET and VOICE BLEND only, not on the whole instrument",
    "VOICE WET plays its REFERENCE input (an ordinary resonant filter and feedback delay on the same knobs, wherever REFERENCE is cabled), for comparison. "
    "MODE acts on VOICE WET and VOICE BLEND only, not on the whole instrument" };
inline const char* const kVoiceModeIDs[3] = { "modeEngine", "modeDry", "modeReference" };

/** KORUPT (docs/p1/KORUPT.md, KR-12): on/off, VINTAGE (the original as written: KV-1), its five knobs and five choices, the
    same in every shell. Each shell binds them: the plug-ins' knobs to their host parameters, the standalone's to the
    instrument; on/off, VINTAGE and the choices to the instrument. Nothing here acts by itself. */
struct KoruptPanel final : juce::Component
{
    juce::TextButton on, original;
    std::array<juce::Slider, kNumKoruptParams> knobs;
    std::array<juce::Label, kNumKoruptParams> names;
    std::array<juce::ComboBox, kNumKoruptChoices> choices;
    static constexpr int kHeight = 92;

    KoruptPanel()
    {
        on.setButtonText ("KORUPT");
        on.setClickingTogglesState (true);
        on.setColour (juce::TextButton::buttonOnColourId, kKorupt);
        on.setColour (juce::TextButton::textColourOnId, kBack);
        on.setTooltip ("KORUPT: a tracking fuzz on what its input brings, by default what excites the resonator (ROOM comes after it). Off, it is a bypass: MIXED is its input at unity, untouched, and SQUARE, OSC and SUB are silent; with nothing patched, the instrument sounds exactly as without it. A cable never turns it on. Saved, not automated");
        original.setButtonText ("VINTAGE");
        original.setClickingTogglesState (true);
        original.setColour (juce::TextButton::buttonOnColourId, kKorupt.withAlpha (0.6f));
        original.setTooltip ("VINTAGE: KORUPT as the original module computes it, which sounds even on silence, at the corrected version's level. Off, KORUPT plays its corrected version. Never saved; off at start-up; PANIC turns it off");
        addAndMakeVisible (on);
        addAndMakeVisible (original);
        for (int i = 0; i < kNumKoruptParams; ++i)
        {
            auto& k = knobs[(size_t) i];
            k.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            k.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            k.setTitle (juce::String ("KORUPT ") + koruptParamNames[i]);
            addAndMakeVisible (k);
            names[(size_t) i].setJustificationType (juce::Justification::centredTop);
            names[(size_t) i].setFont (juce::FontOptions (11.0f, juce::Font::bold));
            names[(size_t) i].setText (koruptParamNames[i], juce::dontSendNotification);
            addAndMakeVisible (names[(size_t) i]);
        }
        for (int i = 0; i < kNumKoruptChoices; ++i)
        {
            auto& c = choices[(size_t) i];
            for (int n = 0; n < koruptChoiceCounts[i]; ++n) c.addItem (juce::String (koruptChoiceTitles[i]) + "  " + koruptChoiceNames[i][n], n + 1);
            c.setTitle (juce::String ("KORUPT ") + koruptChoiceTitles[i]);
            c.setTooltip (i == kKoruptOscProgram ? "The oscillator: the input's frequency times this"
                          : i == kKoruptOscRoot ? "Which of the input's cycles the oscillator locks to"
                          : i == kKoruptSubProgram ? "The subharmonic: what it divides, divided by this"
                          : i == kKoruptSubSource ? "What the subharmonic divides" : "GLIDE: the oscillator slides between notes. VIBRATO: it wavers");
            addAndMakeVisible (c);
        }
    }
    /** A knob's name, with its controller or the LEARN prompt under it, as the ten have. */
    void label (int i, int cc, bool waiting)
    {
        names[(size_t) i].setText (juce::String (koruptParamNames[i]) + "\n" + (waiting ? "move a control" : cc >= 0 ? "cc " + juce::String (cc) : ""), juce::dontSendNotification);
        waiting ? (void) knobs[(size_t) i].getProperties().set ("learn", true) : (void) knobs[(size_t) i].getProperties().remove ("learn");
    }
    /** What the instrument holds now: a restored state or setting, MIDI and PANIC change these. */
    void show (const Instrument& in)
    {
        const bool isOn = in.koruptOn.load() == 1;
        if (on.getToggleState() != isOn) { on.setToggleState (isOn, juce::dontSendNotification); repaint(); }
        original.setToggleState (in.koruptOriginal.load(), juce::dontSendNotification);
        for (int i = 0; i < kNumKoruptChoices; ++i) choices[(size_t) i].setSelectedId (choiceOr (0, in.koruptChoices[(size_t) i].load(), koruptChoiceCounts[i]) + 1, juce::dontSendNotification);
    }
    void paint (juce::Graphics& g) override
    {
        g.setColour (kPanel);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
        g.setColour (kKorupt.withAlpha (on.getToggleState() ? 0.9f : 0.3f));
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 6.0f, 1.0f);
    }
    void resized() override
    {
        auto area = getLocalBounds().reduced (8, 6);
        auto side = area.removeFromLeft (84);
        on.setBounds (side.removeFromTop (side.getHeight() / 2).reduced (0, 2));
        original.setBounds (side.reduced (0, 2));
        area.removeFromLeft (8);
        for (int i = 0; i < kNumKoruptParams; ++i)
        {
            auto cell = area.removeFromLeft (60);
            names[(size_t) i].setBounds (cell.removeFromBottom (28));
            knobs[(size_t) i].setBounds (cell);
        }
        area.removeFromLeft (12);
        const int w = area.getWidth() / 3, top = area.getY() + (area.getHeight() - 56) / 2;
        for (int i = 0; i < kNumKoruptChoices; ++i)
            choices[(size_t) i].setBounds (area.getX() + (i % 3) * w, top + (i / 3) * 32, w - 8, 24);
    }
};

/** LOOP's waveform and splice editor (docs/p1/LOOP-EDITOR.md), a functional prototype: the captured waveform, the splices
    with the current one lit, the playhead with its direction and speed, the grains; edits by mouse (LoopGestures), queued
    for the audio thread. It reads the engine's snapshot and overview on the UI's timer (show). Never saved. */
struct LoopWaveform final : juce::Component, juce::SettableTooltipClient
{
    LoopWaveform()
    {
        setTitle ("LOOP waveform");
        setTooltip ("Click a splice: play it from its start. Double-click: add a marker there. Drag a marker: move it. "
                    "Alt-click or right-click a marker: remove it. Never saved");
    }
    /** The UI's timer: the latest snapshot and overview. */
    void show (Instrument& in)
    {
        target = &in;
        view = in.engine.loopView.read();
        emptied = in.engine.loopEmptied.load();
        bins = view.capacity == 0 ? 0 : std::min ((size_t) Engine::kLoopBins, (view.used * (size_t) Engine::kLoopBins + view.capacity - 1) / view.capacity);
        for (size_t b = 0; b < bins; ++b) peaks[b] = in.engine.loopOverview[b].load (std::memory_order_relaxed);
        repaint();
    }
    void mouseDown (const juce::MouseEvent& e) override { send (gestures.down (view, map(), e.position.x, e.mods.isPopupMenu() || e.mods.isAltDown())); }
    void mouseDrag (const juce::MouseEvent& e) override { gestures.drag (e.position.x); repaint(); }
    void mouseUp (const juce::MouseEvent& e) override { send (gestures.up (view, map(), e.position.x, e.getNumberOfClicks())); repaint(); }
    void mouseDoubleClick (const juce::MouseEvent& e) override { send (gestures.doubleClick (view, map(), e.position.x)); }

    void paint (juce::Graphics& g) override
    {
        const auto area = plot();
        g.setColour (kBack);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 4.0f);
        const auto state = (loop::State) view.state;
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        if (view.used == 0)
        {
            g.setColour (kText.withAlpha (0.5f));
            g.drawText (emptied ? "EMPTY: the sample rate changed" : "EMPTY: CAPTURE records up to 8 s", area, juce::Justification::centred);
            return;
        }
        const LoopMap m = map();
        const float top = area.getY(), h = area.getHeight(), mid = area.getCentreY();
        for (int i = 0; i < view.count; ++i)      // the splices, alternately shaded; the current one lit
        {
            const float a = m.x ((double) view.starts[i]), b = m.x ((double) view.starts[i + 1]);
            const bool current = i == view.current && state != loop::State::capturing;
            g.setColour (current ? kLoop.withAlpha (0.22f) : kPanel.brighter (i % 2 == 0 ? 0.12f : 0.25f));
            g.fillRect (juce::Rectangle<float>::leftTopRightBottom (a, top, b, top + h));
        }
        float loudest = 0.05f;      // the waveform, scaled to the loop's peak
        for (size_t b = 0; b < bins; ++b) loudest = std::max (loudest, peaks[b]);
        g.setColour (kLoop.withAlpha (0.85f));
        const size_t k = (size_t) Engine::kLoopBins;
        for (int px = 0; px < (int) area.getWidth(); ++px)
        {
            const float x = area.getX() + (float) px;
            const size_t f0 = m.frame (x), f1 = std::max (f0 + 1, m.frame (x + 1.0f));
            if (f0 >= view.used) break;
            float p = 0.0f;
            for (size_t b = f0 * k / view.capacity; b <= (f1 - 1) * k / view.capacity && b < bins; ++b) p = std::max (p, peaks[b]);
            const float y = 0.5f * h * std::min (1.0f, p / loudest);
            g.drawVerticalLine ((int) x, mid - y, mid + y + 1.0f);
        }
        for (int i = 1; i < view.count; ++i)      // the markers; the current splice's brighter
        {
            const bool edge = (i == view.current || i == view.current + 1) && state != loop::State::capturing;
            g.setColour (edge ? kText : kText.withAlpha (0.45f));
            g.fillRect (juce::Rectangle<float> (m.x ((double) view.starts[i]) - (edge ? 1.0f : 0.5f), top, edge ? 2.0f : 1.0f, h));
        }
        if (gestures.dragX() >= 0.0f)      // a marker on its way
        {
            const float x = juce::jlimit (area.getX(), area.getRight(), gestures.dragX()), dash[] = { 4.0f, 3.0f };
            g.setColour (juce::Colours::white);
            g.drawDashedLine ({ x, top, x, top + h }, dash, 2, 1.5f);
        }
        const bool plays = state == loop::State::playing || state == loop::State::overdubbing;      // a layer is written while the loop plays (LD12)
        juce::String text = state == loop::State::capturing ? "CAPTURING" : state == loop::State::overdubbing ? "OVERDUBBING" : plays ? "PLAYING" : "STOPPED";
        if (state != loop::State::capturing)
        {
            const float x = m.x (view.playhead);      // the playhead, its direction and speed
            g.setColour (juce::Colour (0xffEF4444).withAlpha (plays ? 1.0f : 0.4f));
            g.fillRect (juce::Rectangle<float> (x - 1.0f, top, 2.0f, h));
            juce::Path arrow;
            if (view.ratio > 0.0f) arrow.addTriangle (x + 2.0f, top, x + 2.0f, top + 10.0f, x + 9.0f, top + 5.0f);
            else if (view.ratio < 0.0f) arrow.addTriangle (x - 2.0f, top, x - 2.0f, top + 10.0f, x - 9.0f, top + 5.0f);
            g.fillPath (arrow);
            text << "   " << (view.ratio > 0.0f ? "forward x" + juce::String (view.ratio, 2) : view.ratio < 0.0f ? "reverse x" + juce::String (-view.ratio, 2) : juce::String ("speed 0: silent"));
            if (view.plain) text << "   PLAIN";
            else
            {
                text << "   GRAINS " << view.voices;
                g.setColour (kOrange);
                for (int i = 0; i < loop::Loop::kVoices; ++i)      // each grain: a tick as high as its window
                    if (view.window[i] > 0.0f)
                        g.fillRect (juce::Rectangle<float> (m.x (view.grain[i]) - 1.0f, top + h * (1.0f - view.window[i]), 2.0f, h * view.window[i]));
            }
        }
        g.setColour (kText);
        g.drawText (text, area.reduced (4.0f, 1.0f), juce::Justification::topLeft);
    }

private:
    juce::Rectangle<float> plot() const { return getLocalBounds().toFloat().reduced (4.0f, 3.0f); }
    /** During a capture across the reel's capacity, so it fills from the left; otherwise across the loop. */
    LoopMap map() const
    {
        const auto area = plot();
        return { area.getX(), area.getWidth(), view.state == (int) loop::State::capturing ? view.capacity : view.used };
    }
    void send (const std::optional<loop::Edit>& e) { if (e && target != nullptr) target->engine.editLoop (*e); }

    Instrument* target = nullptr;
    LoopView view;
    LoopGestures gestures;
    std::array<float, Engine::kLoopBins> peaks {};
    size_t bins = 0;
    bool emptied = false;
};

/** LOOP (docs/p1/LOOP.md, LI-07): its six actions, its five knobs, a status line and the waveform editor
    (docs/p1/LOOP-EDITOR.md). What an action does is the shell's (`onAction`): a press, or MIDI LEARN's arming. CAPTURE and
    PLAY are lit while the loop captures or plays. */
struct LoopPanel final : juce::Component
{
    std::array<juce::TextButton, kNumLoopActions> actions;
    std::array<juce::Slider, kNumLoopParams> knobs;
    std::array<juce::Label, kNumLoopParams> names;
    juce::Label status;
    juce::ToggleButton overdub { "OVERDUB" };      // LD12: how CAPTURE records into a loop that is there; a setting, not a transport
    LoopWaveform waveform;
    std::function<void (int action)> onAction;
    std::function<void (bool on)> onOverdub;
    static constexpr int kHeight = 168;      // 80, and the waveform's 88 (LE-D1)

    LoopPanel()
    {
        static const char* const tips[kNumLoopActions] = {
            "CAPTURE: records what LOOP's input hears, up to 8 s; press again to stop, and it plays. With OVERDUB on and a loop there, it records over the loop while it plays. Not automated, never saved: a restore empties LOOP",
            "PLAY: stops the loop, or plays it again from the start of the current splice. After PANIC, only PLAY starts it",
            "MARK: splits the splice where the loop is playing",
            "NEXT: the next splice",
            "CLEAR LOOP: deletes the recording and its markers (PANIC only stops it)",
            "CLEAR MARKERS: removes every marker and keeps the recording, which plays on as one splice. Nothing while LOOP records" };
        for (int a = 0; a < kNumLoopActions; ++a)
        {
            auto& b = actions[(size_t) a];
            b.setButtonText (loopActionNames[a]);
            b.setColour (juce::TextButton::buttonOnColourId, kLoop);
            b.setColour (juce::TextButton::textColourOnId, kBack);
            b.setTooltip (tips[a]);
            b.onClick = [this, a] { if (onAction) onAction (a); };
            addAndMakeVisible (b);
        }
        actions[kLoopClear].setColour (juce::TextButton::textColourOffId, juce::Colour (0xffF87171));      // it deletes the recording; CLEAR MARKERS does not (A74)
        for (int i = 0; i < kNumLoopParams; ++i)
        {
            auto& k = knobs[(size_t) i];
            k.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            k.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            k.setTitle (juce::String ("LOOP ") + loopParamNames[i]);
            addAndMakeVisible (k);
            names[(size_t) i].setJustificationType (juce::Justification::centredTop);
            names[(size_t) i].setFont (juce::FontOptions (11.0f, juce::Font::bold));
            names[(size_t) i].setText (loopParamNames[i], juce::dontSendNotification);
            addAndMakeVisible (names[(size_t) i]);
        }
        overdub.setTooltip ("OVERDUB: on, CAPTURE adds what it records to the loop, which keeps playing and keeps its length. Off, CAPTURE replaces the loop. The switch alone starts, stops and clears nothing");
        overdub.onClick = [this] { if (onOverdub) onOverdub (overdub.getToggleState()); };
        addAndMakeVisible (overdub);
        status.setFont (juce::FontOptions (12.0f));
        status.setText ("EMPTY", juce::dontSendNotification);
        addAndMakeVisible (status);
        addAndMakeVisible (waveform);
    }
    /** A knob's name, with its controller or the LEARN prompt under it, as the ten have. */
    void label (int i, int cc, bool waiting)
    {
        names[(size_t) i].setText (juce::String (loopParamNames[i]) + "\n" + (waiting ? "move a control" : cc >= 0 ? "cc " + juce::String (cc) : ""), juce::dontSendNotification);
        waiting ? (void) knobs[(size_t) i].getProperties().set ("learn", true) : (void) knobs[(size_t) i].getProperties().remove ("learn");
    }
    /** An action's name, with its controller or note, or the LEARN prompt, as < and > have. */
    void labelOverdub (int cc, bool waiting) { overdub.setButtonText ("OVERDUB" + learnt (cc, -1, waiting)); }      // A72
    void labelAction (int a, int cc, int note, bool waiting)
    {
        actions[(size_t) a].setButtonText (juce::String (loopActionNames[a]) + (waiting ? " ?" : cc >= 0 ? " cc" + juce::String (cc) : note >= 0 ? " n" + juce::String (note) : ""));
    }
    /** What LOOP is doing now (the engine's status and snapshot). */
    void show (Instrument& in)
    {
        waveform.show (in);
        const auto& e = in.engine;
        const auto state = (loop::State) e.loopState.load();
        const juce::String splice = "  splice " + juce::String (e.loopSplice.load()) + " of " + juce::String (e.loopSplices.load());
        juce::String text = state == loop::State::capturing ? "CAPTURING  " + juce::String (e.loopSeconds.load(), 1) + " of " + juce::String ((int) loop::Loop::kSeconds) + " s"
                          : state == loop::State::overdubbing ? "OVERDUBBING" + splice
                          : state == loop::State::playing ? "PLAYING" + splice
                          : state == loop::State::stopped ? "STOPPED" + splice
                          : juce::String ("EMPTY") + (e.loopEmptied.load() ? "  emptied: the sample rate changed" : "");
        if (e.loopStatic.load()) text << "  with tuner static";
        status.setText (text, juce::dontSendNotification);
        const bool records = state == loop::State::capturing || state == loop::State::overdubbing, plays = state == loop::State::playing || state == loop::State::overdubbing;
        if (actions[kLoopCapture].getToggleState() != records || actions[kLoopPlay].getToggleState() != plays)
        {
            actions[kLoopCapture].setToggleState (records, juce::dontSendNotification);
            actions[kLoopPlay].setToggleState (plays, juce::dontSendNotification);
            repaint();
        }
        if (const bool on = in.loopOverdub.load() != 0; overdub.getToggleState() != on) overdub.setToggleState (on, juce::dontSendNotification);      // a restore, or another editor
    }
    void paint (juce::Graphics& g) override
    {
        g.setColour (kPanel);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
        g.setColour (kLoop.withAlpha (actions[kLoopCapture].getToggleState() || actions[kLoopPlay].getToggleState() ? 0.9f : 0.3f));
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 6.0f, 1.0f);
    }
    void resized() override
    {
        auto area = getLocalBounds().reduced (8, 6);
        waveform.setBounds (area.removeFromBottom (82));
        area.removeFromBottom (6);
        auto side = area.removeFromLeft (84);
        actions[kLoopCapture].setBounds (side.removeFromTop (side.getHeight() / 2).reduced (0, 3));
        actions[kLoopPlay].setBounds (side.reduced (0, 3));
        area.removeFromLeft (8);
        for (int i = 0; i < kNumLoopParams; ++i)
        {
            auto cell = area.removeFromLeft (60);
            names[(size_t) i].setBounds (cell.removeFromBottom (28));
            knobs[(size_t) i].setBounds (cell);
        }
        area.removeFromLeft (12);
        auto row = area.removeFromTop (area.getHeight() / 2);
        for (const auto& [a, w] : { std::pair<int, int> { kLoopMark, 90 }, { kLoopNext, 90 }, { kLoopClearMarkers, 160 } })
        {
            actions[(size_t) a].setBounds (row.removeFromLeft (w).reduced (0, 3));
            row.removeFromLeft (6);
        }
        overdub.setBounds (row.removeFromLeft (110).reduced (0, 3));
        row.removeFromLeft (24);
        actions[kLoopClear].setBounds (row.removeFromLeft (120).reduced (0, 3));      // apart from CLEAR MARKERS (A74)
        status.setBounds (area);
    }
};

/** The mixer (docs/p2/ROUTING.md, section 5): four channels, each a LEVEL and a PAN knob, MUTE and a meter, the peak after
    LEVEL, PAN and MUTE as the engine holds it (decaying; PANIC clears it). Each channel hears what is patched into it
    (in "WILDBAND", channel 1 the voice). Each shell binds the knobs and MUTE: the plug-ins' to their host parameters, the
    standalone's to the instrument. Nothing here acts by itself. Prototype, not the design. */
struct MixerPanel final : juce::Component
{
    std::array<juce::Slider, 2 * kNumChannels> knobs;      // LEVEL 1 to 4, then PAN 1 to 4 (MixerParam's order)
    std::array<juce::Label, 2 * kNumChannels> names;
    std::array<juce::TextButton, kNumChannels> mutes;
    std::array<float, kNumChannels> meters {};
    std::function<void (int ch)> onMute;                    // a press of MUTE (its toggle state is the new value)
    static constexpr int kHeight = 76;

    MixerPanel()
    {
        for (int i = 0; i < 2 * kNumChannels; ++i)
        {
            auto& k = knobs[(size_t) i];
            k.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            k.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            k.setTitle (juce::String ("MIXER ") + mixerParamNames[i]);
            if (i >= kNumChannels) k.getProperties().set ("bipolar", true);
            addAndMakeVisible (k);
            names[(size_t) i].setJustificationType (juce::Justification::centredTop);
            names[(size_t) i].setFont (juce::FontOptions (11.0f, juce::Font::bold));
            addAndMakeVisible (names[(size_t) i]);
            label (i, -1, false);
        }
        for (int ch = 0; ch < kNumChannels; ++ch)
        {
            auto& m = mutes[(size_t) ch];
            m.setClickingTogglesState (true);
            m.setColour (juce::TextButton::buttonOnColourId, kOrange);
            m.setColour (juce::TextButton::textColourOnId, kBack);
            m.setTooltip (ch == 0 ? "MUTE 1: silences channel 1, the voice, over 5 ms" : "MUTE " + juce::String (ch + 1) + ": silences what is patched into channel " + juce::String (ch + 1) + ", over 5 ms");
            m.onClick = [this, ch] { if (onMute) onMute (ch); };
            addAndMakeVisible (m);
            labelMute (ch, -1, false);
        }
    }
    /** A knob's name (LEVEL or PAN), with its controller or the LEARN prompt, as the ten have. `i`: MixerParam, below kMixMute1. */
    void label (int i, int cc, bool waiting)
    {
        names[(size_t) i].setText (juce::String (i < kNumChannels ? "LEVEL" : "PAN") + "\n" + (waiting ? "move a control" : cc >= 0 ? "cc " + juce::String (cc) : ""), juce::dontSendNotification);
        waiting ? (void) knobs[(size_t) i].getProperties().set ("learn", true) : (void) knobs[(size_t) i].getProperties().remove ("learn");
    }
    /** MUTE's name, with its controller or the LEARN prompt, as LOOP's actions have. */
    void labelMute (int ch, int cc, bool waiting)
    {
        mutes[(size_t) ch].setButtonText ("MUTE " + juce::String (ch + 1) + (waiting ? " ?" : cc >= 0 ? " cc" + juce::String (cc) : ""));
    }
    /** MUTE as the shell holds it (a restore, the host or MIDI change it). */
    void showMute (int ch, bool muted) { if (mutes[(size_t) ch].getToggleState() != muted) mutes[(size_t) ch].setToggleState (muted, juce::dontSendNotification); }
    /** The meters, from the engine. */
    void show (const Instrument& in)
    {
        for (int ch = 0; ch < kNumChannels; ++ch) meters[(size_t) ch] = in.engine.meterChannel[(size_t) ch].load (std::memory_order_relaxed);
        repaint();
    }
    void paint (juce::Graphics& g) override
    {
        g.setColour (kPanel);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
        g.setColour (kText.withAlpha (0.3f));
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 6.0f, 1.0f);
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        for (int ch = 0; ch < kNumChannels; ++ch)
        {
            g.setColour (kText.withAlpha (0.8f));
            g.drawText (ch == 0 ? "1 VOICE" : juce::String (ch + 1), number[(size_t) ch], juce::Justification::centredLeft);
            // the meter: -60 to +6 dB of the peak, full scale (1) marked
            const auto r = meter[(size_t) ch].toFloat();
            g.setColour (kBack);
            g.fillRect (r);
            const float db = 20.0f * std::log10 (std::max (meters[(size_t) ch], 1.0e-6f)), at = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 66.0f);
            g.setColour (db > 0.0f ? juce::Colours::orangered : kRoom);
            g.fillRect (r.withTrimmedTop (r.getHeight() * (1.0f - at)));
            g.setColour (kText.withAlpha (0.5f));
            g.fillRect (r.getX(), r.getY() + r.getHeight() * (6.0f / 66.0f), r.getWidth(), 1.0f);
        }
    }
    void resized() override
    {
        auto area = getLocalBounds().reduced (8, 4);
        const int w = area.getWidth() / kNumChannels;
        for (int ch = 0; ch < kNumChannels; ++ch)
        {
            auto strip = area.removeFromLeft (w).reduced (4, 0);
            number[(size_t) ch] = strip.removeFromLeft (54);
            meter[(size_t) ch] = strip.removeFromRight (8).reduced (0, 4);
            strip.removeFromRight (6);
            mutes[(size_t) ch].setBounds (strip.removeFromRight (62).withSizeKeepingCentre (62, 26));
            const int kw = strip.getWidth() / 2;
            for (int k = 0; k < 2; ++k)
            {
                auto cell = strip.removeFromLeft (kw);
                const int i = ch + k * kNumChannels;
                names[(size_t) i].setBounds (cell.removeFromBottom (26));
                knobs[(size_t) i].setBounds (cell);
            }
        }
    }

private:
    std::array<juce::Rectangle<int>, kNumChannels> number, meter;
};

/** DRIFT A and B's knobs (C3.2; the owner, A68's review: eight ordinary development controls, no production design):
    each generator's SPEED, RANGE, OFFSET and MIX (DriftParam's order), MIX bipolar. Each shell binds them: the plug-ins'
    to their host parameters, the standalone's to the instrument. Nothing here acts by itself. Prototype, not the design. */
struct DriftPanel final : juce::Component
{
    std::array<juce::Slider, kNumDriftParams> knobs;
    std::array<juce::Label, kNumDriftParams> names;
    static constexpr int kHeight = 64;

    DriftPanel()
    {
        for (int i = 0; i < kNumDriftParams; ++i)
        {
            auto& k = knobs[(size_t) i];
            k.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            k.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            k.setTitle (juce::String ("DRIFT ") + driftParamNames[i]);
            k.setRange (driftParamMin (i), 1.0);
            k.setValue (driftParamDefaults[i], juce::dontSendNotification);
            k.setDoubleClickReturnValue (true, (double) driftParamDefaults[i]);
            if (driftParamMin (i) < 0.0f) k.getProperties().set ("bipolar", true);
            addAndMakeVisible (k);
            names[(size_t) i].setJustificationType (juce::Justification::centredTop);
            names[(size_t) i].setFont (juce::FontOptions (11.0f, juce::Font::bold));
            addAndMakeVisible (names[(size_t) i]);
            label (i, -1, false);
        }
    }
    /** A knob's name, with its controller or the LEARN prompt, as the mixer's have. */
    void label (int i, int cc, bool waiting)
    {
        names[(size_t) i].setText (juce::String (driftParamNames[i]) + "\n" + (waiting ? "move a control" : cc >= 0 ? "cc " + juce::String (cc) : ""), juce::dontSendNotification);
        waiting ? (void) knobs[(size_t) i].getProperties().set ("learn", true) : (void) knobs[(size_t) i].getProperties().remove ("learn");
    }
    void paint (juce::Graphics& g) override
    {
        g.setColour (kPanel);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
        g.setColour (kText.withAlpha (0.3f));
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 6.0f, 1.0f);
        g.setColour (kText.withAlpha (0.8f));
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText ("DRIFT", title, juce::Justification::centredLeft);
    }
    void resized() override
    {
        auto area = getLocalBounds().reduced (8, 4);
        title = area.removeFromLeft (54);
        const int w = area.getWidth() / kNumDriftParams;
        for (int i = 0; i < kNumDriftParams; ++i)
        {
            auto cell = area.removeFromLeft (w);
            if (i == 4) cell.removeFromLeft (8);      // A, then B
            names[(size_t) i].setBounds (cell.removeFromBottom (26));
            knobs[(size_t) i].setBounds (cell);
        }
    }

private:
    juce::Rectangle<int> title;
};

/** The patch field (Stage 2, step 2c; docs/p2/ROUTING.md, section 16.6, A53): outputs along the top, inputs along the
    bottom, and between them exactly the cables of the patch the engine plays. No normals. The gestures are PatchGestures'
    (src/PatchEdit.h, sections 16.12 to 16.14): a cable is made from either end; a drag from an output's socket is always
    a new cable; a cable is moved or pulled out by a drag from its plug at either end (the solid sleeve just outside the
    socket, A61), or from its input's socket. Shift adds a cable beside those at a socket (an audio input sums four, RD7),
    a double-click removes a cable and Escape cancels a drag.
    A cable is keyed by both its ends. The patch is not changed during a drag: a gesture is at most one edit, through
    Graph, and the shell makes it to the patch played (editPatch).
    P2's sockets in one row each, labels on two lines: a prototype until the patch field is enlarged (docs/p2/ROUTING.md, section 10) */
struct PatchBay final : juce::Component, juce::SettableTooltipClient
{
    Graph graph;                                   // the patch played's cables, as the shell gives them
    int selected = -1, selectedFrom = -1;          // the selected cable's input and output, or -1
    bool roomNeutral = false;                      // the plug-ins: MIC (the microphone) is not there, so its sockets are shown dimmed and named so
    std::function<void()> onChange, onSelect;
    std::function<void (const juce::String&)> onMessage;
    std::function<float (int port)> valueOf;      // live 0..1 value of an output port
    const Instrument* instrument = nullptr;        // the shells': what a migration did not keep, reported

    static constexpr float kRing = 22.0f;
    /** The sockets along each row, module by module in the voice's order (not the registry's, which puts every control
        output after every audio output) */
    static constexpr int kRow[kNumPorts] = {
        kRadioAudioOut, kRadioLevelOut, kRadioActivityOut, kRadioHitsTrigOut, kLocalAudioOut, kRoomAudioOut, kRoomLevelOut, kRoomActivityOut, kRoomBrightnessOut, kRoomHitsTrigOut,
        kLoopAudioOut, kLoopEnvOut, kLoopEndTrigOut, kKoruptMixedOut, kKoruptSquareOut, kKoruptOscillatorOut, kKoruptSubharmonicOut, kKoruptLockOut, kKoruptTrackingOut,
        kKoruptGlitchOut, kDissolveAudioOut, kRingsOddOut, kRingsEvenOut, kRingsAudioOut, kDissolveBAudioOut, kReferenceAudioOut, kVoiceWetAudioOut, kFilterAudioOut, kDelayAudioOut, kReverbAudioOut, kResAudioOut, kMixerMixOut, kShHoldOut, kShTrigOut,      // the sample-and-hold (A67)
        kDriftAOut, kDriftBOut, kDriftCOut, kDriftATrigOut, kDriftBTrigOut,      // DRIFT last (A68)
        kRadioTuneCvIn, kRadioStaticCvIn, kRadioPrevIn, kRadioNextIn,      // A72; NEXT and PREV A74, in the buttons' order
        kResAudioIn, kResPitchIn, kResShapeIn, kResDampIn, kResExciteIn, kResDriftIn, kResFeedbackIn, kResMixCvIn, kResCoupleCvIn, kResStrikeIn, kLoopAudioIn, kLoopLevelCvIn, kLoopSpeedCvIn, kLoopSizeCvIn, kLoopDensityCvIn, kLoopScanCvIn, kLoopPlayIn, kLoopNextIn, kLoopMarkIn, kLoopClearMarkersIn, kKoruptAudioIn,
        kKoruptLevelCvIn, kKoruptSquareCvIn, kKoruptOscillatorCvIn, kKoruptSubharmonicCvIn, kKoruptRateCvIn, kKoruptOscProgramCvIn, kKoruptSubProgramCvIn,      // A72
        kDissolveAudioIn, kDissolveWetCvIn,
        kRingsAudioIn, kDissolveBAudioIn, kDissolveBWetCvIn, kReferenceAudioIn, kVoiceWetEngineIn, kVoiceWetReferenceIn, kVoiceWetLevelCvIn, kFilterAudioIn, kSpaceCutoffIn, kSpaceResonanceIn, kDelayAudioIn, kSpaceTimeIn, kSpaceRepeatsIn, kSpaceAgeIn, kSpaceDelayIn,
        kReverbAudioIn, kSpaceSizeIn, kSpaceDecayIn, kSpaceReverbIn, kSpaceClearIn, kVoiceBlendWetIn, kMixerIn1, kMixerIn2, kMixerIn3, kMixerIn4,
        kMixerLevel1CvIn, kMixerLevel2CvIn, kMixerLevel3CvIn, kMixerLevel4CvIn, kMixerPan1CvIn, kMixerPan2CvIn, kMixerPan3CvIn, kMixerPan4CvIn, kMixerMute1In, kMixerMute2In, kMixerMute3In, kMixerMute4In,
        kMasterAudioIn, kMasterLevelCvIn, kShSignalIn, kShTriggerIn,
        kDriftAIn, kDriftASpeedIn, kDriftARangeIn, kDriftAOffsetIn, kDriftAMixIn, kDriftAReseedIn, kDriftBIn, kDriftBSpeedIn, kDriftBRangeIn, kDriftBOffsetIn, kDriftBMixIn, kDriftBReseedIn };
    static constexpr bool everySocketOnce() noexcept
    {
        for (int port = 0; port < kNumPorts; ++port)
        {
            int n = 0;
            for (int i = 0; i < kNumPorts; ++i) n += kRow[i] == port && (i < kFirstInput) == (port < kFirstInput);
            if (n != 1) return false;
        }
        return true;
    }
    static int placeOf (int port) noexcept { for (int i = 0; i < kNumPorts; ++i) if (kRow[i] == port) return i; return 0; }
    /** A72, provisional (the owner: the field must limit nothing; grouping, resizing or scrolling may be proposed): a row of
        more than kPerLine sockets wraps onto further lines, in the same order, kLineGap apart, each line with its modules'
        names. 46 a line: the most accepted on one (A69: an input's reach 13.76 px at the default width, 12.02 at the
        smallest). By the counts, never the width, so a resize moves no socket to another line; the windows are
        extraHeight() taller. One line each: as before A72 */
    static constexpr int kPerLine = 46;
    static constexpr float kLineGap = 76.0f;      // the names below a line 16 px clear of the next line's rings (62 at first: they read as the next line's)
    static constexpr int linesOf (bool out) noexcept { return ((out ? kFirstInput : kNumInputs) + kPerLine - 1) / kPerLine; }
    static constexpr int perLineOf (bool out) noexcept { return ((out ? kFirstInput : kNumInputs) + linesOf (out) - 1) / linesOf (out); }
    static constexpr int extraHeight() noexcept { return (linesOf (true) - 1 + linesOf (false) - 1) * (int) kLineGap; }
    juce::Point<float> socket (int port) const
    {
        const bool out = port < kFirstInput;
        const int at = placeOf (port), index = out ? at : at - kFirstInput, per = perLineOf (out), line = index / per, lines = linesOf (out);
        return { (float) getWidth() * ((float) (index % per) + 0.5f) / (float) per,
                 out ? 50.0f + (float) line * kLineGap : (float) getHeight() - 50.0f - (float) (lines - 1 - line) * kLineGap };
    }
    float socketReach() const noexcept { return std::min (0.5f * kRing + 4.0f, 0.5f * (float) getWidth() / (float) std::max (perLineOf (true), perLineOf (false))); }      // the ring and its glow, at most: beyond it is the plug (A61; 22 px before)
    int socketAt (juce::Point<float> p) const
    {
        const float r = socketReach();
        for (int i = 0; i < kNumPorts; ++i) if (socket (i).getDistanceFrom (p) < r) return i;
        return -1;
    }
    /** Where a cable's signed amount is drawn, if it is: on the selected control cable, and on any not at the default.
        Each cable its own: an input may take several (D2, A66) */
    juce::Rectangle<float> badge (int from, int input) const
    {
        if (from < 0 || input < 0 || ! graph.contains (from, input) || ports[from].type != PortType::CV
            || (! (input == selected && from == selectedFrom) && std::abs (graph.depthOf (from, input) - 1.0f) <= 0.005f)) return {};
        const auto path = cable (socket (from), socket (input));
        const float len = path.getLength(), r = socketReach();
        const auto at = [&] (float f) { return juce::Rectangle<float> (46.0f, 16.0f).withCentre (path.getPointAlongPath (len * f)); };
        if ((placeOf (input) - kFirstInput) / perLineOf (false) == 0) return at (0.55f);      // into the first input line: as A72
        // A73: at 0.55, the badge of a cable into a lower input line may lie on an upper line's socket, which hides it and
        // takes its press (A61). The place nearest 0.55 (toward the output first) clear of every socket's reach; else 0.55.
        juce::Point<float> s[kNumPorts];
        for (int i = 0; i < kNumPorts; ++i) s[i] = socket (i);
        for (int k = 0; k <= 36; ++k)
        {
            const float f = 0.55f + 0.025f * (float) ((k + 1) / 2) * (k % 2 == 1 ? -1.0f : 1.0f);
            if (f < 0.1f || f > 0.9f) continue;
            const auto box = at (f);
            bool clear = true;
            for (int i = 0; i < kNumPorts && clear; ++i) clear = s[i].getDistanceFrom (box.getConstrainedPoint (s[i])) >= r;
            if (clear) return box;
        }
        return at (0.55f);
    }
    int indexOf (int from, int to) const noexcept { for (int i = 0; i < graph.size(); ++i) if (graph[i].from == from && graph[i].to == to) return i; return -1; }
    /** The cable whose badge is under `p` (a control cable's: one to an input), or -1 */
    int badgeAt (juce::Point<float> p) const
    {
        if (selected >= 0 && badge (selectedFrom, selected).contains (p)) return indexOf (selectedFrom, selected);
        for (int i = graph.size(); --i >= 0;) if (badge (graph[i].from, graph[i].to).contains (p)) return i;
        return -1;
    }
    static constexpr float kPlug = 32.0f;      // a plug: a cable's first or last 32 px of path (at most half of it), A61
    /** The plug of the cable `from` -> `to` at its end `end` (a port), from `start` px along the cable to the plug's end */
    juce::Path plugOf (int from, int to, int end, float start = 0.0f) const
    {
        const auto path = cable (socket (from), socket (to));
        const float len = path.getLength(), reach = std::min (kPlug, 0.5f * len);
        juce::Path p;
        for (int k = 0; k <= 8; ++k)
        {
            const float d = start + (reach - start) * (float) k / 8.0f;
            const auto q = path.getPointAlongPath (end == from ? d : len - d);
            if (k == 0) p.startNewSubPath (q); else p.lineTo (q);
        }
        return p;
    }
    /** The plug under `p`, as a hit: the plug that runs nearest the pointer (within 10 px). Where plugs at its socket
        overlap it (within 2 px: narrower than a plug drawn), the selected cable's, else the one drawn on top. */
    PatchHit plugAt (juce::Point<float> p) const
    {
        float dist[Graph::kMaxConnections][2], best = 10.0f;
        int port = -1;
        for (int i = 0; i < graph.size(); ++i)
            for (int k = 0; k < 2; ++k)
            {
                const int end = k == 0 ? graph[i].to : graph[i].from;
                juce::Point<float> nearest;
                plugOf (graph[i].from, graph[i].to, end).getNearestPoint (p, nearest);
                if ((dist[i][k] = nearest.getDistanceFrom (p)) < best) { best = dist[i][k]; port = end; }
            }
        PatchHit h;
        for (int i = graph.size(); --i >= 0;)
            for (int k = 0; k < 2; ++k)
                if ((k == 0 ? graph[i].to : graph[i].from) == port && dist[i][k] <= best + 2.0f && (h.cable < 0 || (graph[i].from == selectedFrom && graph[i].to == selected)))
                    h = { -1, i, port };
        return h;
    }
    /** The cable under `p` (its index in the graph), or -1: the one drawn on top. A badge belongs to its own cable,
        whatever crosses under it. */
    int cableAt (juce::Point<float> p) const
    {
        if (const int b = badgeAt (p); b >= 0) return b;
        for (int i = graph.size(); --i >= 0;)
        {
            juce::Point<float> nearest;
            cable (socket (graph[i].from), socket (graph[i].to)).getNearestPoint (p, nearest);
            if (nearest.getDistanceFrom (p) < 10.0f) return i;
        }
        return -1;
    }
    /** One cable, by both its ends; none if the graph does not hold it */
    void select (int from, int to)
    {
        if (to < 0 || indexOf (from, to) < 0) from = to = -1;
        selectedFrom = from;
        selected = to;
        if (onSelect) onSelect();
        repaint();
    }
    /** The first cable into `input` (an input may take several: D2, A66) */
    void select (int input) { select (input >= 0 ? graph.cableInto (input) : -1, input); }
    static juce::Path cable (juce::Point<float> a, juce::Point<float> b)
    {
        juce::Path p;
        const float sag = 30.0f + 0.12f * std::abs (a.x - b.x);
        p.startNewSubPath (a);
        p.cubicTo (a.x, a.y + sag, b.x, b.y - sag * 0.4f, b.x, b.y);
        return p;
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (kPanel);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
        for (int at = 0; at < kNumPorts; ++at)
        {
            const int i = kRow[at];
            const auto& spec = ports[i];
            const auto p = socket (i);
            const auto colour = moduleColour (spec.module);
            const bool out = i < kFirstInput;
            const bool asked = gestures.carrying() && i != gestures.anchor();      // a cable is carried: where a release would take it
            const bool offered = asked && gestures.offer (graph, i, juce::ModifierKeys::currentModifiers.isShiftDown()) == ConnectError::None;
            const float dim = (asked && ! offered) || (roomNeutral && spec.module == kModRoom) ? 0.25f : 1.0f;
            const auto ring = juce::Rectangle<float> (kRing, kRing).withCentre (p);
            if (out) { g.setColour (colour.withAlpha (0.15f + 0.6f * std::min (1.0f, std::abs (valueOf (i))))); spec.type == PortType::Audio ? g.fillRect (ring.expanded (4.0f)) : g.fillEllipse (ring.expanded (4.0f)); }
            g.setColour (kBack);
            spec.type == PortType::Audio ? g.fillRect (ring) : g.fillEllipse (ring);                   // audio sockets are square, control round
            g.setColour ((offered ? juce::Colours::white : colour).withAlpha (dim));
            spec.type == PortType::Audio ? g.drawRect (ring, offered && i == hover ? 4.0f : 2.0f) : g.drawEllipse (ring, offered && i == hover ? 4.0f : 2.0f);
            g.setColour (kText.withAlpha (dim));
            g.setFont (10.0f);
            const float line = (at % 2 == 0 ? 0.0f : 11.0f) * (out ? -1.0f : 1.0f);         // neighbours' labels on two lines
            g.drawText (spec.label, juce::Rectangle<float> (64.0f, 11.0f).withCentre ({ p.x, (out ? p.y - 20.0f : p.y + 20.0f) + line }), juce::Justification::centred);
            const int base = out ? 0 : kFirstInput, per = perLineOf (out), lineOf = (at - base) / per;      // A72: the module names line by line
            if (at == 0 || at == kFirstInput || ports[kRow[at - 1]].module != spec.module || (at - base) % per == 0)
            {
                g.setColour (colour);
                g.setFont (11.0f);
                const bool neutral = roomNeutral && spec.module == kModRoom;
                int next = at + 1;                                                   // the name stays within its module's sockets
                while (next < (out ? kFirstInput : kNumPorts) && ports[kRow[next]].module == spec.module && (next - base) / per == lineOf) ++next;
                const bool last = next == (out ? kFirstInput : kNumPorts) || (next - base) / per != lineOf;
                const float end = last ? (float) getWidth() : socket (kRow[next]).x - 12.0f;
                const auto name = neutral ? juce::String ("MIC: not in the plug-in, neutral") : juce::String (moduleNames[spec.module]);
                float left = p.x - 10.0f;
                if (last) left = std::min (left, end - juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), name) - 2.0f);      // the row's last name ends at the edge (MASTER's lone socket, A45)
                g.drawText (name, juce::Rectangle<float> (end - left, 12.0f).withPosition (left, out ? p.y - 49.0f : p.y + 37.0f), juce::Justification::left, true);
            }
        }
        for (int i = 0; i < graph.size(); ++i)
        {
            const auto c = graph[i];
            const bool audio = ports[c.from].type == PortType::Audio;
            const float faint = gestures.lifted (c) ? 0.3f : 1.0f;                           // the cable carried: still in the patch until the release
            const float amount = std::abs (c.depth), v = std::min (1.0f, std::abs (valueOf (c.from))) * amount;          // a cable at depth 0 carries nothing and looks it
            const auto path = cable (socket (c.from), socket (c.to));
            const juce::PathStrokeType stroke ((audio ? 5.0f : 2.0f + 1.5f * amount) + 3.0f * v, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
            juce::Path drawn;
            if (c.depth < 0.0f) { const float dashes[] = { 9.0f, 7.0f }; stroke.createDashedStroke (drawn, path, dashes, 2); }   // inverted cables are dashed
            else stroke.createStrokedPath (drawn, path);
            if (c.to == selected && c.from == selectedFrom && faint == 1.0f)
            {
                g.setColour (juce::Colours::white.withAlpha (0.9f));
                g.strokePath (path, juce::PathStrokeType (stroke.getStrokeThickness() + 5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
            g.setColour (moduleColour (ports[c.from].module).withAlpha (faint * (0.3f + 0.25f * amount + 0.45f * v)));
            g.fillPath (drawn);
            g.setColour (moduleColour (ports[c.from].module).withAlpha (faint * 0.95f));      // its plugs, solid, just outside its sockets (A61)
            for (const int end : { (int) c.from, (int) c.to })
                g.strokePath (plugOf (c.from, c.to, end, 0.5f * kRing + 4.0f), juce::PathStrokeType ((audio ? 5.0f : 3.5f) + 3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
            if (const auto box = badge (c.from, c.to); ! box.isEmpty())          // signed amount
            {
                const auto text = (c.depth > 0.0f ? "+" : "") + juce::String (juce::roundToInt (c.depth * 100.0f)) + " %";
                g.setColour (kBack.withAlpha (0.85f));
                g.fillRoundedRectangle (box, 4.0f);
                g.setColour (c.to == selected ? juce::Colours::white : kText.withAlpha (0.8f));
                g.setFont (11.0f);
                g.drawText (text, box, juce::Justification::centred);
            }
        }
        if (instrument != nullptr && instrument->dropped.load() > 0)      // what a migration did not keep: reported, never silent
        {
            g.setColour (kText.withAlpha (0.6f));
            g.setFont (10.0f);
            g.drawText (juce::String (instrument->dropped.load()) + " cables of the older patch not kept (a loop, or a full input)",
                        juce::Rectangle<float> ((float) getWidth() - 20.0f, 12.0f).withPosition (10.0f, 70.0f), juce::Justification::left, true);
        }
        if (const int a = gestures.anchor(); a >= 0)      // the cable carried, from the end that stays to the pointer
        {
            g.setColour (juce::Colours::white.withAlpha (0.8f));
            g.strokePath (a < kFirstInput ? cable (socket (a), dragAt) : cable (dragAt, socket (a)), juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }

    PatchBay() { setWantsKeyboardFocus (true); }      // for Escape (also caught from the press to the release: A63); every other key is left to the window or the host

    // The gestures are PatchGestures' (src/PatchEdit.h): here, only what is under the pointer and what its outcome
    // does to the selection, the status line and the shell. Nothing reaches the shell unless the graph changed.
    PatchHit hit (juce::Point<float> p) const      // a socket, a badge, a plug, a cable: in that order (A61)
    {
        if (const int s = socketAt (p); s >= 0) return { s };
        if (const int b = badgeAt (p); b >= 0) return { -1, b };
        if (const auto h = plugAt (p); h.cable >= 0) return h;
        return { -1, cableAt (p) };
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        dragAt = e.position;
        apply (gestures.down (graph, hit (e.position), e.position.x, e.position.y));
        escapes.arm ([this] { return cancel(); });
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        gestures.drag (graph, e.position.x, e.position.y, e.mods.isShiftDown(), selectedFrom, selected);
        dragAt = e.position;
        hover = socketAt (e.position);
        repaint();
    }
    void mouseUp (const juce::MouseEvent& e) override { escapes.disarm(); apply (gestures.up (graph, hit (e.position), e.mods.isShiftDown(), selectedFrom, selected)); }
    void mouseDoubleClick (const juce::MouseEvent& e) override { escapes.disarm(); apply (gestures.doubleClick (graph, hit (e.position))); }
    bool keyPressed (const juce::KeyPress& k) override      // Escape during a press or a drag cancels it; otherwise the key is not ours
    {
        return k == juce::KeyPress::escapeKey && cancel();
    }

private:
    bool cancel()
    {
        if (gestures.cancel().what != PatchOutcome::cancelled) return false;
        hover = -1;
        repaint();
        return true;
    }
    void apply (const PatchOutcome& o)
    {
        hover = -1;
        if (o.changed() && onChange) onChange();
        if (onMessage && (o.changed() || o.what == PatchOutcome::refused))
            onMessage (o.what == PatchOutcome::refused ? juce::String ("Not patched: ") + describe (o.error)
                                                       : (o.what == PatchOutcome::removed ? "Removed: " : "") + juce::String (ports[o.from].id) + " -> " + ports[o.to].id);
        if (o.what == PatchOutcome::selected || o.what == PatchOutcome::connected || o.what == PatchOutcome::moved) select (o.from, o.to);      // a new cable is selected, ready for DEPTH
        else if (o.what == PatchOutcome::deselected || (selected >= 0 && indexOf (selectedFrom, selected) < 0)) select (-1, -1);
        repaint();
    }
    PatchGestures gestures;
    EscapeWatch escapes;      // armed from a press to its release (A63)
    int hover = -1;
    juce::Point<float> dragAt;
};

static_assert (PatchBay::everySocketOnce(), "every socket once, in its row");

} // namespace wildband::ui
