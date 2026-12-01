// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Stephane P. Pericat
// WILDBAND P0 standalone app: audio callback, MIDI, placeholder performance UI and patch bay.
// The UI is deliberately plain (docs/UI-AND-BLENDER-DIRECTION.md: interaction first). `--measure=FILE` runs the
// CoreAudio timing sweep used for docs/p0/EVIDENCE-LOG.md and quits.
#include <juce_audio_utils/juce_audio_utils.h>

#include <csignal>
#include <unistd.h>

#include "AudioIO.h"
#include "BuildIdentity.h"
#include "Engine.h"
#include "Instrument.h"
#include "MicPermission.h"
#include "Radio.h"

#if WILDBAND_HAS_KNOB
 #include <BinaryData.h>
#endif

namespace
{
using namespace wildband;

const juce::Colour kOrange (0xffF59E0B), kRadio (0xff38BDF8), kRoom (0xff34D399), kLocal (0xff9CA3AF), kPanel (0xff1C1917), kBack (0xff0C0A09), kText (0xffE7E5E4);
juce::Colour moduleColour (int module) { return module == kModRadio ? kRadio : module == kModRoom ? kRoom : module == kModLocal ? kLocal : kOrange; }

bool roomAtStart = false;   // --room (test aid)
juce::String statusLogPath; // --log=FILE (test aid): one status line every 5 s
// Settings profile. This build keeps its settings in "WILDBAND-<profile>.settings", NOT in the "WILDBAND.settings" file
// the four earlier audition builds share, so playing with one can no longer change what another one starts with.
// --profile=NAME picks another profile (e.g. one per comparison). A new profile starts as a copy of the shared file.
// An audition build that must not touch the owner's working profile is built with its own name (-DWILDBAND_PROFILE=...).
#ifndef WILDBAND_PROFILE
 #define WILDBAND_PROFILE "integration"
#endif
juce::String settingsProfile = WILDBAND_PROFILE;
constexpr int kDefaultHeight = 672, kMinHeight = 632;     // of the window's content
bool navTest = false;       // --nav-test (test aid): NEXT at 12 s, five quick NEXTs at 22 s, PREVIOUS at 32 s
bool switchTest = false;    // --switch-test (test aid): move the output to the built-in speakers and back while playing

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

/** Outputs along the top, resonator inputs along the bottom, cables in between. Drag from an output to an input to
    patch; drag a cable off its input to move it, or drop it in space to pull it out. All edits go through Graph. */
struct PatchBay final : juce::Component, juce::SettableTooltipClient
{
    Graph graph = Graph::defaultPatch();
    int selected = -1;                             // input port of the selected cable (an input has at most one), or -1
    std::function<void()> onChange, onSelect;
    std::function<void (const juce::String&)> onMessage;
    std::function<float (int port)> valueOf;      // live 0..1 value of an output port

    juce::Point<float> socket (int port) const
    {
        const bool out = port < kFirstInput;
        const int index = out ? port : port - kFirstInput, count = out ? kFirstInput : kNumInputs;
        return { (float) getWidth() * ((float) index + 0.5f) / (float) count, out ? 52.0f : (float) getHeight() - 44.0f };
    }
    int socketAt (juce::Point<float> p) const
    {
        for (int i = 0; i < kNumPorts; ++i) if (socket (i).getDistanceFrom (p) < 22.0f) return i;
        return -1;
    }
    /** Where a cable's signed amount is drawn, if it is: on the selected control cable, and on any not at the default. */
    juce::Rectangle<float> badge (int input) const
    {
        const int from = graph.cableInto (input);
        if (from < 0 || ports[from].type == PortType::Audio || (input != selected && std::abs (graph.depthInto (input) - 1.0f) <= 0.005f)) return {};
        const auto path = cable (socket (from), socket (input));
        return juce::Rectangle<float> (46.0f, 16.0f).withCentre (path.getPointAlongPath (path.getLength() * 0.55f));
    }
    /** The cable under `p` (as its input port), or -1. A badge belongs to its own cable, whatever crosses under it. */
    int cableAt (juce::Point<float> p) const
    {
        if (selected >= 0 && badge (selected).contains (p)) return selected;
        for (int i = graph.size(); --i >= 0;) if (badge (graph[i].to).contains (p)) return graph[i].to;
        for (int i = graph.size(); --i >= 0;)
        {
            juce::Point<float> nearest;
            cable (socket (graph[i].from), socket (graph[i].to)).getNearestPoint (p, nearest);
            if (nearest.getDistanceFrom (p) < 10.0f) return graph[i].to;
        }
        return -1;
    }
    void select (int input)
    {
        if (input >= 0 && graph.cableInto (input) < 0) input = -1;
        selected = input;
        if (onSelect) onSelect();
        repaint();
    }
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
        g.setFont (11.0f);
        for (int i = 0; i < kNumPorts; ++i)
        {
            const auto& spec = ports[i];
            const auto p = socket (i);
            const auto colour = moduleColour (spec.module);
            const bool out = i < kFirstInput;
            ConnectError verdict = ConnectError::None;
            if (dragFrom >= 0 && ! out) verdict = graph.check (dragFrom, i);
            const bool offered = dragFrom >= 0 && ! out && (verdict == ConnectError::None || verdict == ConnectError::FanIn);
            const float dim = dragFrom >= 0 && ! out && ! offered ? 0.25f : 1.0f;
            const auto ring = juce::Rectangle<float> (26.0f, 26.0f).withCentre (p);
            if (out) { g.setColour (colour.withAlpha (0.15f + 0.6f * valueOf (i))); spec.type == PortType::Audio ? g.fillRect (ring.expanded (4.0f)) : g.fillEllipse (ring.expanded (4.0f)); }
            g.setColour (kBack);
            spec.type == PortType::Audio ? g.fillRect (ring) : g.fillEllipse (ring);                   // audio sockets are square, control round
            g.setColour ((offered ? juce::Colours::white : colour).withAlpha (dim));
            spec.type == PortType::Audio ? g.drawRect (ring, offered && i == hover ? 4.0f : 2.0f) : g.drawEllipse (ring, offered && i == hover ? 4.0f : 2.0f);
            g.setColour (kText.withAlpha (dim));
            g.drawText (spec.label, juce::Rectangle<float> (80.0f, 14.0f).withCentre ({ p.x, out ? p.y - 24.0f : p.y + 24.0f }), juce::Justification::centred);
            if (i == 0 || ports[i - 1].module != spec.module)
            {
                g.setColour (colour);
                g.drawText (moduleNames[spec.module], juce::Rectangle<float> (120.0f, 14.0f).withPosition (p.x - 14.0f, out ? 4.0f : (float) getHeight() - 16.0f), juce::Justification::left);
            }
        }
        for (int i = 0; i < graph.size(); ++i)
        {
            const auto c = graph[i];
            const bool audio = ports[c.from].type == PortType::Audio;
            const float amount = std::abs (c.depth), v = valueOf (c.from) * amount;          // a cable at depth 0 carries nothing and looks it
            const auto path = cable (socket (c.from), socket (c.to));
            const juce::PathStrokeType stroke ((audio ? 5.0f : 2.0f + 1.5f * amount) + 3.0f * v, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
            juce::Path drawn;
            if (c.depth < 0.0f) { const float dashes[] = { 9.0f, 7.0f }; stroke.createDashedStroke (drawn, path, dashes, 2); }   // inverted cables are dashed
            else stroke.createStrokedPath (drawn, path);
            if (c.to == selected)
            {
                g.setColour (juce::Colours::white.withAlpha (0.9f));
                g.strokePath (path, juce::PathStrokeType (stroke.getStrokeThickness() + 5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
            g.setColour (moduleColour (ports[c.from].module).withAlpha (0.3f + 0.25f * amount + 0.45f * v));
            g.fillPath (drawn);
            if (const auto box = badge (c.to); ! box.isEmpty())                  // signed amount
            {
                const auto text = (c.depth > 0.0f ? "+" : "") + juce::String (juce::roundToInt (c.depth * 100.0f)) + " %";
                g.setColour (kBack.withAlpha (0.85f));
                g.fillRoundedRectangle (box, 4.0f);
                g.setColour (c.to == selected ? juce::Colours::white : kText.withAlpha (0.8f));
                g.setFont (11.0f);
                g.drawText (text, box, juce::Justification::centred);
            }
        }
        if (dragFrom >= 0)
        {
            g.setColour (juce::Colours::white.withAlpha (0.8f));
            g.strokePath (cable (socket (dragFrom), dragAt), juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }

    // Click a cable (or an occupied input) to select it for the DEPTH control. Drag from an output to patch. Drag a
    // cable off its input to move it - it keeps its depth - or drop it in space to pull it out.
    void mouseDown (const juce::MouseEvent& e) override
    {
        pressAt = dragAt = e.position;
        pendingInput = -1;
        const int port = socketAt (e.position);
        if (port < 0) return select (cableAt (e.position));                    // a cable, or empty space (deselects)
        if (port < kFirstInput) { dragFrom = port; dragDepth = 1.0f; }
        else if (graph.cableInto (port) >= 0) pendingInput = port;             // decided on release: click selects, drag picks up
        repaint();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (pendingInput >= 0 && e.position.getDistanceFrom (pressAt) > 6.0f)  // it is a drag: pick the cable up by its input end
        {
            dragFrom = graph.cableInto (pendingInput);
            dragDepth = graph.depthInto (pendingInput);
            graph.disconnect (dragFrom, pendingInput);
            pendingInput = -1;
            select (-1);
            changed();
        }
        dragAt = e.position;
        hover = socketAt (e.position);
        repaint();
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (pendingInput >= 0) { const int input = pendingInput; pendingInput = -1; return select (input); }
        if (dragFrom < 0) return;
        if (const int to = socketAt (e.position); to >= 0 && to != dragFrom)
        {
            auto error = graph.check (dragFrom, to);
            if (error == ConnectError::FanIn)                                  // the input is taken: the new cable replaces the old one
            {
                graph.disconnect (graph.cableInto (to), to);
                error = graph.check (dragFrom, to);
            }
            if (error == ConnectError::None) graph.connect (dragFrom, to, dragDepth);
            if (onMessage) onMessage (error == ConnectError::None ? juce::String (ports[dragFrom].id) + " -> " + ports[to].id : juce::String ("Not patched: ") + describe (error));
            changed();
            dragFrom = hover = -1;
            return select (error == ConnectError::None ? to : -1);             // a new cable is selected, ready for DEPTH
        }
        dragFrom = hover = -1;
        if (selected >= 0 && graph.cableInto (selected) < 0) select (-1);
        repaint();
    }

private:
    void changed() { if (onChange) onChange(); }
    int dragFrom = -1, hover = -1, pendingInput = -1;
    float dragDepth = 1.0f;
    juce::Point<float> dragAt, pressAt;
};

// ---------------------------------------------------------------------------------------------------------------------
class MainComponent final : public juce::Component, private juce::Timer
{
public:
    MainComponent (const juce::String& measureFile, bool muted, int station, const juce::String& output) : measurePath (measureFile), transient (muted || measureFile.isNotEmpty())
    {
        outputOverride = output.startsWith ("snapshot:") ? juce::String() : output;
        snapshotPath = output.startsWith ("snapshot:") ? output.fromFirstOccurrenceOf (":", false, false) : juce::String();
        juce::PropertiesFile::Options options;
        options.applicationName = "WILDBAND-" + settingsProfile;
        options.filenameSuffix = "settings";
        options.osxLibrarySubFolder = "Application Support";
        {
            const auto mine = options.getDefaultFile(), working = mine.getSiblingFile ("WILDBAND-integration.settings"), shared = mine.getSiblingFile ("WILDBAND.settings");
            if (! mine.existsAsFile() && working.existsAsFile()) working.copyFileTo (mine);       // first run: start from the owner's existing setup; those files themselves are never written
            else if (! mine.existsAsFile() && shared.existsAsFile()) shared.copyFileTo (mine);
        }
        settings.setStorageParameters (options);
        setLookAndFeel (&look);
       #if WILDBAND_HAS_KNOB
        look.knobStrip = juce::ImageCache::getFromMemory (BinaryData::knob_png, BinaryData::knob_pngSize);
       #endif

        loadSettings();
        if (transient) instrument.params[kLevel] = 0.0f;      // --mute / --measure: everything runs, nothing is heard
        if (station >= 0 && station < kNumStations)           // --station=N (test aid): start on slot N
        {
            instrument.params[kTune] = dialCentre (station, kNumStations);
            wanted = tuned = station;
            instrument.radio.tune (stations[(size_t) tuned].url);
            urlEditor.setText (stations[(size_t) tuned].url, false);
        }
        for (int i = 0; i < kNumParams; ++i)
        {
            auto& s = knobs[(size_t) i];
            s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            s.setRange (0.0, 1.0);
            s.setDoubleClickReturnValue (true, i == kTune ? (double) dialCentre (0, kNumStations) : (double) paramDefaults[i]);
            s.setValue (instrument.params[(size_t) i].load(), juce::dontSendNotification);
            s.onValueChange = [this, i] { instrument.params[(size_t) i] = (float) knobs[(size_t) i].getValue(); };
            s.onDragStart = [this, i] { if (learn.getToggleState()) instrument.learnTarget = i; };
            s.setTitle (paramNames[i]);
            addAndMakeVisible (s);
            names[(size_t) i].setJustificationType (juce::Justification::centred);
            names[(size_t) i].setFont (juce::FontOptions (i == kTune ? 15.0f : 12.0f, juce::Font::bold));
            addAndMakeVisible (names[(size_t) i]);
        }
        knobs[kTune].getProperties().set ("rendered", true);

        static const char* modeNames[] = { "ENGINE", "DRY", "REFERENCE" };
        for (int m = 0; m < 3; ++m)
        {
            modes[(size_t) m].setButtonText (modeNames[m]);
            modes[(size_t) m].setClickingTogglesState (true);
            modes[(size_t) m].setRadioGroupId (1);
            modes[(size_t) m].setColour (juce::TextButton::buttonOnColourId, kOrange);
            modes[(size_t) m].setColour (juce::TextButton::textColourOnId, kBack);
            modes[(size_t) m].onClick = [this, m] { if (modes[(size_t) m].getToggleState()) instrument.mode = m; };
            addAndMakeVisible (modes[(size_t) m]);
        }
        modes[0].setToggleState (true, juce::dontSendNotification);
        modes[1].setTooltip ("The source alone, for comparison");
        modes[2].setTooltip ("An ordinary resonant filter and feedback delay on the same knobs, for comparison");

        roomButton.setButtonText ("ROOM (microphone)");
        roomButton.onClick = [this] { setRoom (roomButton.getToggleState()); };
        learn.setButtonText ("MIDI LEARN");
        learn.onClick = [this] { if (! learn.getToggleState()) instrument.learnTarget = -1; };
        audioButton.setButtonText ("AUDIO...");
        audioButton.onClick = [this] { showAudioSettings(); };
        labButton.setButtonText ("LAB");
        labButton.setTooltip ("Temporary comparisons for listening tests. Not part of the instrument's panel.");
        labButton.onClick = [this] { showLab(); };
        addAndMakeVisible (labButton);
        for (int i = 0; i < kNumModels; ++i) models.addItem (juce::String (modelNames[i]).toUpperCase(), i + 1);      // (names provisional)
        models.setTooltip ("The resonator's model: PITCH = note, SHAPE = structure, TONE = brightness, FEEDBACK = decay, DRIFT = position");
        models.setSelectedId (instrument.model.load() + 1, juce::dontSendNotification);
        models.onChange = [this] { instrument.model = models.getSelectedId() - 1; settingsDirty = true; };
        addAndMakeVisible (models);
        auto offer = [this] (juce::ComboBox& box, const juce::String& what, const char* const* texts, int count, std::atomic<int>& value, const juce::String& tip)      // temporary controls (docs/p1/RINGS-R8.md)
        {
            for (int k = 0; k < count; ++k) box.addItem (what + ": " + texts[k], k + 1);
            box.setSelectedId (value.load() + 1, juce::dontSendNotification);
            box.onChange = [this, &box, &value] { value = box.getSelectedId() - 1; settingsDirty = true; };
            box.setTooltip (tip);
            addAndMakeVisible (box);
        };
        offer (places, "DISSOLVE", dissolveNames, kNumDissolves, instrument.dissolve, "Where DISSOLVE is (PITCH = time, SHAPE = echo to cloud, DRIFT = spray, FEEDBACK = regeneration, TONE = damping)");
        offer (feedbackModes, "FEEDBACK", feedbackModeNames, kNumModes, instrument.decay, "In the sympathetic strings: they ring about 10 s wherever FEEDBACK is, as upstream; or FEEDBACK damps them. The damping is on their output: the strings' own decay is as it was");
        offer (driftModes, "DRIFT", driftModeNames, kNumModes, instrument.drift, "In the resonator: a position that stays; or a movement around a fixed position, DRIFT being how wide and how fast");
        panicButton.setButtonText ("PANIC");
        panicButton.setTooltip ("Silences the resonators at once");
        panicButton.onClick = [this] { instrument.panic = true; };
        for (int i = 0; i < 2; ++i)
        {
            nav[(size_t) i].setTooltip (i == 0 ? "Previous station" : "Next station");
            nav[(size_t) i].onClick = [this, i] { navigate (Instrument::kActionPrev + i, ((tuned + (i == 0 ? -1 : 1)) % kNumStations + kNumStations) % kNumStations); };
            addAndMakeVisible (nav[(size_t) i]);
        }
        dialView.onPick = [this] (int slot) { navigate (Instrument::kActionPreset + slot, slot); };
        setUrl.setButtonText ("SET");
        setUrl.onClick = [this] { applyUrl(); };
        urlEditor.onReturnKey = [this] { applyUrl(); };
        urlEditor.setTextToShowWhenEmpty ("stream address (http/https, MP3 or AAC)", kText.withAlpha (0.4f));
        for (auto* c : std::initializer_list<juce::Component*> { &roomButton, &learn, &audioButton, &panicButton, &setUrl, &urlEditor, &dialView, &status, &hint, &patch, &title })
            addAndMakeVisible (c);
        title.setText ("WILDBAND  P0", juce::dontSendNotification);
        title.setTooltip ("Build " WILDBAND_BUILD_COMMIT "\nSettings profile: " + settingsProfile + "  (WILDBAND-" + settingsProfile + ".settings)");
        title.setFont (juce::FontOptions (20.0f, juce::Font::bold));
        title.setColour (juce::Label::textColourId, kOrange);
        status.setFont (juce::FontOptions (13.0f));
        hint.setFont (juce::FontOptions (12.0f));
        hint.setColour (juce::Label::textColourId, kText.withAlpha (0.7f));

        patch.valueOf = [this] (int port)
        {
            const float couple = instrument.params[kCouple].load();
            switch (port)
            {
                case kRadioAudioOut:     return instrument.radio.state() == Radio::State::Playing ? 0.3f + 0.7f * instrument.engine.meterRadioLevel.load() : 0.0f;
                case kLocalAudioOut:     return 0.5f;
                case kRadioLevelOut:     return couple * instrument.engine.meterRadioLevel.load();
                case kRadioActivityOut:  return couple * instrument.engine.meterRadioActivity.load();
                case kRoomLevelOut:      return couple * instrument.roomLevel.load();
                case kRoomActivityOut:   return couple * instrument.roomActivity.load();
                case kRoomBrightnessOut: return couple * instrument.roomBrightness.load();
                default:                 return 0.0f;
            }
        };
        patch.onChange = [this] { instrument.plans.publish (RoutingPlan::fromGraph (patch.graph)); settingsDirty = true; };
        patch.onSelect = [this] { showDepthFor (patch.selected); };

        depth.setSliderStyle (juce::Slider::LinearHorizontal);
        depth.setRange (-100.0, 100.0, 1.0);
        depth.setTextBoxStyle (juce::Slider::TextBoxRight, false, 58, 22);
        depth.setTextValueSuffix (" %");
        depth.setDoubleClickReturnValue (true, 0.0);          // centre: no influence
        depth.getProperties().set ("bipolar", true);
        depth.setTitle ("DEPTH");
        depth.setTooltip ("How strongly, and which way, the selected cable acts. Double-click for 0; +100 is the original behaviour.");
        depth.onValueChange = [this]
        {
            const int to = patch.selected, from = patch.graph.cableInto (to);
            if (from < 0) return;
            patch.graph.setDepth (from, to, (float) depth.getValue() / 100.0f);      // validated and clamped by Graph
            patch.onChange();
            patch.repaint();
        };
        addChildComponent (depth);
        addChildComponent (depthRoute);
        depthRoute.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        depthRoute.setJustificationType (juce::Justification::centredRight);
        patch.onMessage = [this] (const juce::String& m) { flash (m); };
        patch.onChange();

        openMidiInputs();
        midiList = juce::MidiDeviceListConnection::make ([this] { openMidiInputs(); });

        setSize (980, kDefaultHeight);
        startTimerHz (30);
    }

    void openAudio()
    {
        // Output only, always. This app declares no microphone use, so macOS never asks on its behalf; any input left
        // in a saved setup is dropped anyway.
        auto saved = settings.getUserSettings()->getXmlValue ("audio");
        if (saved != nullptr) { saved->removeAttribute ("audioInputDeviceName"); saved->removeAttribute ("audioDeviceInChans"); }
        juce::AudioDeviceManager::AudioDeviceSetup preferred;
        preferred.outputDeviceName = outputOverride;
        devices.initialise (0, 2, outputOverride.isEmpty() ? saved.get() : nullptr, true, {}, outputOverride.isEmpty() ? nullptr : &preferred);
        devices.addAudioCallback (&instrument);
        if (measurePath.isNotEmpty()) beginMeasure();
    }

    ~MainComponent() override
    {
        stopTimer();
        saveSettings();
        stopRoomHelper();
        devices.removeAudioCallback (&instrument);
        devices.removeMidiInputDeviceCallback ({}, &instrument);
        devices.closeAudioDevice();
        setLookAndFeel (nullptr);
    }

    void paint (juce::Graphics& g) override { g.fillAll (kBack); }

    void resized() override
    {
        auto area = getLocalBounds().reduced (12);
        auto top = area.removeFromTop (30);
        title.setBounds (top.removeFromLeft (170));
        panicButton.setBounds (top.removeFromRight (70));
        top.removeFromRight (6);
        audioButton.setBounds (top.removeFromRight (80));
        top.removeFromRight (6);
        labButton.setBounds (top.removeFromRight (56));
        top.removeFromRight (6);
        models.setBounds (top.removeFromRight (190));
        status.setBounds (top.reduced (8, 0));

        area.removeFromTop (4);
        auto choices = area.removeFromTop (24);
        places.setBounds (choices.removeFromLeft (300));
        choices.removeFromLeft (6);
        feedbackModes.setBounds (choices.removeFromLeft (250));
        choices.removeFromLeft (6);
        driftModes.setBounds (choices.removeFromLeft (170));
        area.removeFromTop (4);
        auto row = area.removeFromTop (190);
        auto tuneArea = row.removeFromLeft (190);
        names[kTune].setBounds (tuneArea.removeFromBottom (20));
        knobs[kTune].setBounds (tuneArea);
        const int w = row.getWidth() / (kNumParams - 1);
        auto small = row.withTrimmedTop (30).withTrimmedBottom (30);
        for (int i = 1; i < kNumParams; ++i)
        {
            auto cell = small.removeFromLeft (w);
            names[(size_t) i].setBounds (cell.removeFromBottom (34));
            knobs[(size_t) i].setBounds (cell);
        }

        area.removeFromTop (4);
        auto strip = area.removeFromTop (44);
        nav[0].setBounds (strip.removeFromLeft (52).reduced (0, 4));
        nav[1].setBounds (strip.removeFromRight (52).reduced (0, 4));
        dialView.setBounds (strip.reduced (4, 0));
        area.removeFromTop (6);
        auto urlRow = area.removeFromTop (26);
        setUrl.setBounds (urlRow.removeFromRight (60));
        urlRow.removeFromRight (6);
        urlEditor.setBounds (urlRow);

        area.removeFromTop (8);
        auto buttons = area.removeFromTop (28);
        for (auto& m : modes) { m.setBounds (buttons.removeFromLeft (110)); buttons.removeFromLeft (4); }
        buttons.removeFromLeft (20);
        roomButton.setBounds (buttons.removeFromLeft (165));
        learn.setBounds (buttons.removeFromLeft (115));

        area.removeFromTop (6);
        auto line = area.removeFromTop (26);            // the hint, or the DEPTH strip in its place while a cable is selected: a row of its own, beside the cables
        hint.setBounds (line);
        depthRoute.setBounds (line.removeFromLeft (250));
        depth.setBounds (line.reduced (4, 0));

        area.removeFromTop (8);
        patch.setBounds (area);
    }

private:
    // ---- periodic UI work: follow MIDI, drive the tuner, show state. Nothing here touches the audio thread.
    void timerCallback() override
    {
        pollRoom();
        if (++ticks == 4 && snapshotPath.isNotEmpty())   // --snapshot=FILE (test aid): draw the UI to a PNG and quit; audio is never opened
        {
            juce::FileOutputStream out { juce::File (snapshotPath) };
            out.setPosition (0);
            out.truncate();
            juce::PNGImageFormat().writeImageToStream (createComponentSnapshot (getLocalBounds(), true, 2.0f), out);
            patch.graph.setDepth (patch.graph.cableInto (kResFeedbackIn), kResFeedbackIn, -0.35f);   // and once more with a cable selected and inverted
            patch.graph.setDepth (patch.graph.cableInto (kResDriftIn), kResDriftIn, 0.5f);
            patch.select (kResFeedbackIn);
            juce::FileOutputStream out3 { juce::File (snapshotPath).getSiblingFile (juce::File (snapshotPath).getFileNameWithoutExtension() + "-depth.png") };
            out3.setPosition (0);
            out3.truncate();
            juce::PNGImageFormat().writeImageToStream (createComponentSnapshot (getLocalBounds(), true, 2.0f), out3);
            AudioSettings dialog (*this);                    // and the audio settings dialog, beside it
            dialog.setLookAndFeel (&look);
            juce::FileOutputStream out2 { juce::File (snapshotPath).getSiblingFile (juce::File (snapshotPath).getFileNameWithoutExtension() + "-audio.png") };
            out2.setPosition (0);
            out2.truncate();
            juce::PNGImageFormat().writeImageToStream (dialog.createComponentSnapshot (dialog.getLocalBounds(), true, 2.0f), out2);
            dialog.setLookAndFeel (nullptr);
            juce::JUCEApplication::quit();
            return;
        }
        if (ticks == 8) openAudio();            // a quarter of a second after the window appears
        if (ticks == 150 && roomAtStart) { roomButton.setToggleState (true, juce::dontSendNotification); setRoom (true); }   // --room (test aid): press ROOM after 5 s
        if (roomAtStart && measurePath.isEmpty() && statusLogPath.isEmpty() && instrument.roomEnabled.load() && roomListeningSince != 0 && juce::Time::getMillisecondCounter() - roomListeningSince > 10000)
        {
            roomAtStart = false;                                                 // ...and switch it off again 10 s after it starts listening
            roomButton.setToggleState (false, juce::dontSendNotification);
            setRoom (false);
            roomMessage = "ROOM switched off by the --room test.";
        }

        for (int i = 0; i < kNumParams; ++i)
        {
            auto& s = knobs[(size_t) i];
            const float v = instrument.params[(size_t) i].load();
            if (! s.isMouseButtonDown() && std::abs ((float) s.getValue() - v) > 1.0e-4f) { s.setValue (v, juce::dontSendNotification); settingsDirty = true; }
            int cc = -1;
            for (int n = 0; n < 128; ++n) if (instrument.ccMap[(size_t) n].load() == i) cc = n;
            const bool waiting = instrument.learnTarget.load() == i;
            waiting ? (void) s.getProperties().set ("learn", true) : (void) s.getProperties().remove ("learn");
            names[(size_t) i].setText (juce::String (paramNames[i]) + (i == kTune ? "" : "\n") + (waiting ? " move a control" : cc >= 0 ? " cc " + juce::String (cc) : ""), juce::dontSendNotification);
        }

        // TUNE: the knob lands in a station's arc; once it has rested there for a moment, that station is fetched.
        const auto d = dial (instrument.params[kTune].load(), kNumStations);
        const auto now = juce::Time::getMillisecondCounter();
        if (d.station != wanted) { wanted = d.station; wantedSince = now; }
        if (wanted != tuned && now - wantedSince > 250) { tuned = wanted; instrument.radio.tune (stations[(size_t) tuned].url); urlEditor.setText (stations[(size_t) tuned].url, false); settingsDirty = true; }

        // PREVIOUS / NEXT / presets from MIDI (the buttons and the dial strip call selectStation directly)
        if (const int steps = instrument.navSteps.exchange (0); steps != 0) selectStation (((tuned + steps) % kNumStations + kNumStations) % kNumStations);
        if (const int slot = instrument.presetRequest.exchange (-1); slot >= 0) selectStation (slot);
        for (int i = 0; i < 2; ++i)
        {
            const int target = Instrument::kActionPrev + i;
            int cc = -1, note = -1;
            for (int n = 0; n < 128; ++n) { if (instrument.ccMap[(size_t) n].load() == target) cc = n; if (instrument.noteMap[(size_t) n].load() == target) note = n; }
            nav[(size_t) i].setButtonText (juce::String (i == 0 ? "<" : ">") + (instrument.learnTarget.load() == target ? " ?" : cc >= 0 ? " cc" + juce::String (cc) : note >= 0 ? " n" + juce::String (note) : ""));
        }

        const auto state = instrument.radio.state();
        dialView.stations = stations;
        dialView.tune = instrument.params[kTune].load();
        dialView.tuned = tuned;
        dialView.state = state;
        dialView.repaint();
        patch.repaint();

        juce::String text = juce::String (wanted != tuned ? "TUNING" : Radio::name (state)) + "  " + stations[(size_t) (wanted != tuned ? wanted : tuned)].name;
        if (instrument.engine.meterStatic.load() > 0.01f) text << "  |  static (synthesized)";
        for (const auto& l : labs()) if (l.value->load() != l.values[0]) text << "  |  LAB " << l.name << ": " << l.options[l.values.indexOf (l.value->load())].upToFirstOccurrenceOf (" (", false, false);
        if (instrument.strikeResponse.load() != 0) text << "  |  LAB strike: " << (instrument.strikeResponse.load() == 1 ? "B Fast" : "C Organic");
        if (state == Radio::State::Playing || state == Radio::State::Buffering) text << "  |  " << instrument.radio.detail().upToFirstOccurrenceOf (" - ", false, false) << "  |  buffer " << juce::String (instrument.radio.bufferedSeconds(), 1) << " s";
        else if (instrument.radio.detail().isNotEmpty()) text << "  |  " << instrument.radio.detail();
        if (d.offCentre > 0.0f) text << "  |  off-centre " << juce::roundToInt (d.offCentre * 100.0f) << " %";
        if (const double fs = instrument.sampleRate.load(); fs > 0) text << "  |  " << juce::String (fs / 1000.0, 1) << " kHz / " << instrument.blockSize.load();
        else text << "  |  NO AUDIO DEVICE";
        if (instrument.engine.faults.load() > 0) text << "  |  ENGINE FAULTS " << instrument.engine.faults.load();
        status.setText (text, juce::dontSendNotification);
        status.setColour (juce::Label::textColourId, state == Radio::State::Playing ? kRadio : state == Radio::State::Failed ? juce::Colours::orangered : kText);

        if (now > flashUntil)
        {
            juce::String h;
            if (learn.getToggleState()) h = "Touch a knob on screen, then move a control on your controller.";
            else if (patch.graph.cableInto (kResAudioIn) < 0) h = "Nothing is patched into RESONATOR IN: drag a cable from an AUDIO output.";
            else if (patch.graph.cableInto (kResAudioIn) == kLocalAudioOut) h = "LOCAL TEST SOURCE is playing. It is not live radio.";
            else if (roomMessage.isNotEmpty()) h = roomMessage;
            else h = "MIDI: " + juce::String (midiInputs) + " input(s), " + juce::String (instrument.midiEvents.load()) + " events";
            hint.setText (h, juce::dontSendNotification);
        }

        if (instrument.mapDirty.exchange (false)) { settingsDirty = true; learn.setToggleState (false, juce::dontSendNotification); }
        if (settingsDirty && now - lastSave > 2000) saveSettings();
        if (measurePath.isNotEmpty() && ticks > 8) stepMeasure();
        if (navTest)
        {
            if (ticks == 360 || ticks == 960) instrument.navSteps.fetch_add (ticks == 360 ? 1 : -1);            // exactly what a mapped MIDI button does
            if (ticks >= 660 && ticks < 670 && ticks % 2 == 0) instrument.navSteps.fetch_add (1);                // five presses in a third of a second
        }
        if (statusLogPath.isNotEmpty() && (ticks % 150 == 0 || (navTest && ticks % 6 == 0 && instrument.radio.state() != Radio::State::Playing)))
        {
            auto* device = devices.getCurrentAudioDevice();
            juce::File (statusLogPath).appendText (juce::String (ticks / 30.0, 1) + " s | " + (device != nullptr ? device->getName() : juce::String ("no device")) + " | " + Radio::name (instrument.radio.state())
                + " | buffer " + juce::String (instrument.radio.bufferedSeconds(), 1) + " s | underruns " + juce::String (instrument.radio.underruns.load()) + " | reconnects " + juce::String (instrument.radio.reconnects.load())
                + " | callbacks " + juce::String ((juce::int64) instrument.perf.callbacks.load()) + " | late " + juce::String ((juce::int64) instrument.perf.lateCallbacks.load()) + " | max gap ms " + juce::String (instrument.perf.maxGapMs.load(), 1)
                + " | faults " + juce::String (instrument.engine.faults.load())
                + " | " + stations[(size_t) tuned].name + " | gap " + juce::String (instrument.radio.tuneGap.load(), 2) + " | static " + juce::String (instrument.engine.meterStatic.load(), 2) + " | connects " + juce::String (instrument.radio.connects.load()) + " | ROOM " + (instrument.roomEnabled.load() ? "on" : "off") + " | " + roomMessage.upToFirstOccurrenceOf (".", false, false) + "\n");
        }
        if (switchTest && (ticks == 450 || ticks == 900))          // at 15 s and 30 s: the same call the AUDIO dialog makes
        {
            auto setup = devices.getAudioDeviceSetup();
            const auto before = setup.outputDeviceName;
            if (ticks == 450) switchBack = before;
            setup.outputDeviceName = ticks == 450 ? juce::String ("MacBook Pro Speakers") : switchBack;
            const auto error = devices.setAudioDeviceSetup (setup, true);
            if (statusLogPath.isNotEmpty()) juce::File (statusLogPath).appendText ("-- output " + before + " -> " + setup.outputDeviceName + (error.isEmpty() ? " ok" : " FAILED: " + error) + "\n");
        }
    }

    /** Shows the DEPTH strip for the cable into `input` (a control input), or hides it. */
    void showDepthFor (int input)
    {
        const int from = input >= 0 ? patch.graph.cableInto (input) : -1;
        const bool control = from >= 0 && ports[input].type == PortType::CV;
        depth.setVisible (control);
        depthRoute.setVisible (control);
        hint.setVisible (! control);
        if (control)
        {
            depth.setValue (std::round (patch.graph.depthInto (input) * 100.0f), juce::dontSendNotification);
            depthRoute.setText (juce::String ("DEPTH  ") + moduleNames[ports[from].module] + " " + ports[from].label + " > " + ports[input].label, juce::dontSendNotification);
            depthRoute.setColour (juce::Label::textColourId, moduleColour (ports[from].module));
        }
        else if (from >= 0) flash ("Audio cables have no depth. Select a round (control) cable.");
    }

    /** NEXT / PREVIOUS / a preset: jump straight to a station. The knob follows; the request goes out at once (the
        receiver itself coalesces a quick run of them into the last one). In MIDI LEARN the control is armed instead. */
    void selectStation (int slot)
    {
        instrument.params[kTune] = dialCentre (slot, kNumStations);
        wanted = tuned = slot;
        instrument.radio.tune (stations[(size_t) slot].url);
        urlEditor.setText (stations[(size_t) slot].url, false);
        settingsDirty = true;
    }
    void navigate (int target, int slot)
    {
        if (learn.getToggleState()) { instrument.learnTarget = target; return flash ("Now press the button or pad on your controller for this."); }
        selectStation (slot);
    }

    /** Comparisons for R8's review (docs/p1/R8-LISTENING.md): the first option is what is played. Never saved. */
    struct Lab { juce::String name, title; juce::StringArray options; juce::Array<int> values; std::atomic<int>* value; };
    std::vector<Lab> labs()
    {
        return { { "DISSOLVE levels", "DISSOLVE's loop after the resonator", { "R8 (saturates lower; stations as at R6)", "As at R6" }, { 1, 0 }, &instrument.staging },
                 { "modal centre", "Modal model with DRIFT centred (its right output vanishes there)", { "Step over the silent place", "As upstream while it moves, stepped over where it rests" }, { Controls::kPlayedStereo, 3 }, &instrument.stereo } };
    }

    /** LAB: alternatives the owner is comparing by ear. A menu, on purpose: nothing here has earned a place on the panel. */
    void showLab()
    {
        juce::PopupMenu menu;
        menu.addSectionHeader ("STRIKE response (how long the steady excitation stays backed off)");
        static const char* responses[] = { "A  Held - existing: full for ~4.6 s, gone by ~14 s", "B  Fast - breathes between hits, gone in ~1.5 s", "C  Organic - swells in over ~0.6 s, eases out over ~8 s" };
        for (int i = 0; i < 3; ++i) menu.addItem (100 + i, responses[i], true, instrument.strikeResponse.load() == i);
        const auto all = labs();
        for (int k = 0; k < (int) all.size(); ++k)
        {
            menu.addSeparator();
            menu.addSectionHeader (all[(size_t) k].title);
            for (int i = 0; i < all[(size_t) k].options.size(); ++i) menu.addItem (1000 + 100 * k + i, all[(size_t) k].options[i], true, all[(size_t) k].value->load() == all[(size_t) k].values[i]);
        }
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (labButton), [this] (int result)
        {
            if (result >= 1000) { const auto l = labs()[(size_t) (result - 1000) / 100]; *l.value = l.values[(result - 1000) % 100]; flash ("LAB: " + l.name + ": " + l.options[(result - 1000) % 100]); }
            if (result >= 100 && result < 103) { instrument.strikeResponse = result - 100; settingsDirty = true; flash (juce::String ("LAB: STRIKE response ") + "ABC"[result - 100]); }
        });
    }

    void flash (const juce::String& m) { hint.setText (m, juce::dontSendNotification); flashUntil = juce::Time::getMillisecondCounter() + 3000; }

    void applyUrl()
    {
        const auto url = urlEditor.getText().trim();
        if (! (url.startsWithIgnoreCase ("http://") || url.startsWithIgnoreCase ("https://"))) return flash ("A stream address starts with http:// or https://");
        stations[(size_t) tuned] = { juce::URL (url).getDomain(), url };
        instrument.radio.tune (url);
        settingsDirty = true;
    }

    // ---- ROOM. The microphone belongs to a separate helper app ("WILDBAND Room", src/RoomHelper.mm) with its own
    // macOS permission; this app never touches an input. The button starts and stops that helper, and the audio output
    // is not involved either way. The helper reports three control values over loopback UDP.
    void setRoom (bool on)
    {
        stopRoomHelper();
        instrument.roomEnabled = false;
        instrument.withdrawRoom();
        roomMessage.clear();
        roomDevice.clear();
        if (! on) return;

        const auto helper = juce::File::getSpecialLocation (juce::File::currentApplicationFile).getSiblingFile ("WILDBAND Room.app");   // beside this app, not inside it
        roomSocket = std::make_unique<juce::DatagramSocket>();
        if (! helper.exists() || ! roomSocket->bindToPort (0, "127.0.0.1"))
        {
            roomSocket.reset();
            roomButton.setToggleState (false, juce::dontSendNotification);
            roomMessage = "ROOM is unavailable (WILDBAND Room.app must sit beside WILDBAND.app). Playback is unaffected.";
            return;
        }
        // Started through LaunchServices ("open"), not as a child process, so that macOS holds the helper - not this
        // app - responsible for the microphone. Not in the background ("-g"): macOS then denies without asking (observed).
        juce::ChildProcess().start (juce::StringArray { "/usr/bin/open", "-n", "-a", helper.getFullPathName(), "--args",
                                                        "--port", juce::String (roomSocket->getBoundPort()), "--parent", juce::String (getpid()),
                                                        "--device", roomInputUid() }, 0);
        roomStarted = roomHeard = juce::Time::getMillisecondCounter();
        roomMessage = "Starting ROOM...";
    }

    void stopRoomHelper()
    {
        if (roomPid > 0) ::kill (roomPid, SIGTERM);      // capture stops with the process
        roomPid = 0;
        roomSocket.reset();
    }

    void roomOff (const juce::String& why)
    {
        stopRoomHelper();
        instrument.roomEnabled = false;
        instrument.withdrawRoom();
        roomButton.setToggleState (false, juce::dontSendNotification);
        roomDevice.clear();
        roomMessage = why;
    }

    /** Timer: read what the helper has sent. ponytail: polled at 30 Hz on the message thread, so room values reach the
        engine up to ~35 ms late; move to a socket thread if claps feel late. */
    void pollRoom()
    {
        if (roomSocket == nullptr) return;
        const auto now = juce::Time::getMillisecondCounter();
        char data[512];
        while (roomSocket != nullptr && roomSocket->waitUntilReady (true, 0) == 1)
        {
            const int n = roomSocket->read (data, (int) sizeof (data) - 1, false);
            if (n <= 0) break;
            const auto words = juce::StringArray::fromTokens (juce::String::fromUTF8 (data, n), " ", "");
            roomHeard = now;
            if (words[0] == "room" && words.size() >= 4)
            {
                instrument.publishRoom ({ words[1].getFloatValue(), words[2].getFloatValue(), words[3].getFloatValue() });   // clamped by EnvBus
                if (roomDevice.isNotEmpty())
                    roomMessage = "ROOM is listening on " + roomDevice + " (never played or stored).  level " + words[1].substring (0, 4) + "  hits " + words[2].substring (0, 4) + "  bright " + words[3].substring (0, 4) + "  (" + words[4] + " dBFS" + (words[5] == "0" ? ", NO AUDIO ARRIVING" : "") + ")";
            }
            else if (words[0] == "asking")
            {
                roomPid = words[1].getIntValue();
                roomMessage = "macOS is asking whether WILDBAND Room may use the microphone. The radio keeps playing either way.";
            }
            else if (words[0] == "listening")
            {
                roomPid = words[1].getIntValue();
                instrument.roomEnabled = true;
                roomListeningSince = now;
                juce::Process::makeForegroundProcess();      // the helper was launched in front; take the keyboard back
                roomDevice = words.joinIntoString (" ", 2);
                roomMessage = "ROOM is listening on " + roomDevice + " (never played or stored).";
            }
            else if (words[0] == "denied")
            {
                juce::Process::makeForegroundProcess();
                roomOff ("Microphone access is off, so ROOM stays neutral. To allow it: System Settings > Privacy & Security > Microphone > WILDBAND Room.");
            }
            else if (words[0] == "error")
                roomOff ("ROOM could not open the microphone (" + words.joinIntoString (" ", 1) + "). Playback is unaffected.");
        }
        // no word from the helper: it never started, or it has gone (a pending macOS prompt keeps it silent, so only
        // give up once it had begun listening, or if it never even reported in)
        if (roomSocket != nullptr && ((instrument.roomEnabled.load() && now - roomHeard > 3000) || (roomPid == 0 && now - roomStarted > 8000)))
            roomOff ("ROOM stopped (the WILDBAND Room helper is not running). Playback is unaffected.");
    }

    void openMidiInputs()
    {
        const auto inputs = juce::MidiInput::getAvailableDevices();
        for (const auto& d : inputs) devices.setMidiInputDeviceEnabled (d.identifier, true);
        devices.removeMidiInputDeviceCallback ({}, &instrument);
        devices.addMidiInputDeviceCallback ({}, &instrument);
        midiInputs = inputs.size();
    }

    /** The input ROOM listens to: the saved choice if it is connected; otherwise the interface being played through, if
        it has inputs; otherwise the system default input (an empty UID). */
    juce::String roomInputUid()
    {
        const auto saved = settings.getUserSettings()->getValue ("roomInput", "auto");
        const auto all = audioDevices();
        if (saved == "default") return {};
        for (const auto& d : all) if (saved == juce::String (d.uid) && d.inputChannels > 0) return saved;
        if (auto* output = devices.getCurrentAudioDevice())
            for (const auto& d : all) if (output->getName() == juce::String (d.name) && d.inputChannels > 0) return d.uid;
        return {};
    }

    /** Audio settings dialog: the output device (JUCE's selector) and, below it, which input ROOM listens to. */
    struct AudioSettings final : juce::Component
    {
        AudioSettings (MainComponent& m) : owner (m), selector (m.devices, 0, 0, 2, 2, false, false, true, false)
        {
            addAndMakeVisible (selector);
            addAndMakeVisible (label);
            addAndMakeVisible (input);
            addAndMakeVisible (note);
            label.setText ("ROOM input", juce::dontSendNotification);
            note.setText ("Used only while ROOM is on. It is analysed, never played or recorded.", juce::dontSendNotification);
            note.setFont (juce::FontOptions (12.0f));
            const auto current = owner.roomInputUid();
            input.addItem ("System default input", 1);
            uids.add ({});
            for (const auto& d : audioDevices())
                if (d.inputChannels > 0)
                {
                    uids.add (d.uid);
                    input.addItem (juce::String (d.name) + "  (" + juce::String (d.inputChannels) + " in)", uids.size());
                    if (current == juce::String (d.uid)) input.setSelectedId (uids.size(), juce::dontSendNotification);
                }
            if (input.getSelectedId() == 0) input.setSelectedId (1, juce::dontSendNotification);
            input.onChange = [this]
            {
                const auto uid = uids[input.getSelectedId() - 1];
                owner.settings.getUserSettings()->setValue ("roomInput", uid.isEmpty() ? juce::String ("default") : uid);
                owner.settingsDirty = true;
                if (owner.roomButton.getToggleState()) owner.setRoom (true);      // restart the helper on the new input; the output is untouched
            };
            setSize (480, 440);
        }
        void paint (juce::Graphics& g) override { g.fillAll (kPanel); }
        void resized() override
        {
            auto area = getLocalBounds().reduced (10);
            note.setBounds (area.removeFromBottom (22));
            auto row = area.removeFromBottom (28);
            label.setBounds (row.removeFromLeft (110));
            input.setBounds (row);
            area.removeFromBottom (8);
            selector.setBounds (area);
        }
        MainComponent& owner;
        juce::AudioDeviceSelectorComponent selector;
        juce::Label label, note;
        juce::ComboBox input;
        juce::StringArray uids;
    };

    void showAudioSettings()
    {
        juce::DialogWindow::LaunchOptions o;
        o.content.setOwned (new AudioSettings (*this));
        o.dialogTitle = "Audio settings";
        o.dialogBackgroundColour = kPanel;
        o.launchAsync();
    }

    // ---- settings: knob positions, stations, patch, controller map, output device. No audio, no observations.
    void loadSettings()
    {
        auto& p = *settings.getUserSettings();
        for (int i = 0; i < kNumStations; ++i)
            stations[(size_t) i] = { p.getValue ("station" + juce::String (i) + "name", kDefaultStations[i].name), p.getValue ("station" + juce::String (i) + "url", kDefaultStations[i].url) };
        for (int i = 0; i < kNumParams; ++i)
        {
            instrument.params[(size_t) i] = clamp01 ((float) p.getDoubleValue (juce::String ("param") + paramNames[i], instrument.params[(size_t) i].load()));
            if (p.containsKey (juce::String ("cc") + paramNames[i]))
            {
                for (auto& c : instrument.ccMap) if (c.load() == i) c = -1;
                if (const int cc = p.getIntValue (juce::String ("cc") + paramNames[i]); cc >= 0 && cc < 128) instrument.ccMap[(size_t) cc] = (int8_t) i;
            }
        }
        for (int target = kNumParams; target < Instrument::kNumTargets; ++target)
        {
            if (const int cc = p.getIntValue ("ccAction" + juce::String (target - kNumParams), -1); cc >= 0 && cc < 128) instrument.ccMap[(size_t) cc] = (int8_t) target;
            if (const int note = p.getIntValue ("noteAction" + juce::String (target - kNumParams), -1); note >= 0 && note < 128) instrument.noteMap[(size_t) note] = (int8_t) target;
        }
        instrument.strikeResponse = juce::jlimit (0, 2, p.getIntValue ("labStrikeResponse", 0));
        // Settings from before P1-R name the model and DISSOLVE's place in labVoice, which is left as it is, so that an older build still reads it. A file with
        // nothing in it is a new instrument. FEEDBACK's and DRIFT's modes absent: as they always were. R7's LAB keys were comparisons: not read (docs/p1/RINGS-R8.md)
        const auto before = fromLabVoice (p.getIntValue ("labVoice", 0));
        const bool fresh = p.getAllProperties().size() == 0;
        instrument.model = choiceOr (0, p.getIntValue ("model", before.model), kNumModels);
        instrument.dissolve = choiceOr (0, p.getIntValue ("dissolve", fresh ? Controls::kPlayedDissolve : before.dissolve), kNumDissolves);
        instrument.decay = choiceOr (0, p.getIntValue ("feedbackMode", 0), kNumModes);
        instrument.drift = choiceOr (0, p.getIntValue ("driftMode", 0), kNumModes);
        instrument.params[kLevel] = juce::jmin (instrument.params[kLevel].load(), paramDefaults[kLevel]);   // never start loud
        // "cables" stays in P0's format so both builds can share one settings file; depths live under their own key
        if (p.containsKey ("cables")) patch.graph = loadPatch (p.getValue ("cables").toStdString(), p.getValue ("cableDepths").toStdString());
        wanted = tuned = dial (instrument.params[kTune].load(), kNumStations).station;
        instrument.radio.tune (stations[(size_t) tuned].url);
        urlEditor.setText (stations[(size_t) tuned].url, false);
    }

    void saveSettings()
    {
        if (transient) return;                                        // a muted or measurement run leaves the owner's settings alone
        auto& p = *settings.getUserSettings();
        for (int i = 0; i < kNumStations; ++i) { p.setValue ("station" + juce::String (i) + "name", stations[(size_t) i].name); p.setValue ("station" + juce::String (i) + "url", stations[(size_t) i].url); }
        for (int i = 0; i < kNumParams; ++i)
        {
            p.setValue (juce::String ("param") + paramNames[i], (double) instrument.params[(size_t) i].load());
            int cc = -1;
            for (int n = 0; n < 128; ++n) if (instrument.ccMap[(size_t) n].load() == i) cc = n;
            p.setValue (juce::String ("cc") + paramNames[i], cc);
        }
        for (int target = kNumParams; target < Instrument::kNumTargets; ++target)
        {
            int cc = -1, note = -1;
            for (int n = 0; n < 128; ++n) { if (instrument.ccMap[(size_t) n].load() == target) cc = n; if (instrument.noteMap[(size_t) n].load() == target) note = n; }
            p.setValue ("ccAction" + juce::String (target - kNumParams), cc);
            p.setValue ("noteAction" + juce::String (target - kNumParams), note);
        }
        p.setValue ("labStrikeResponse", instrument.strikeResponse.load());
        p.setValue ("model", instrument.model.load());
        p.setValue ("dissolve", instrument.dissolve.load());
        p.setValue ("feedbackMode", instrument.decay.load());
        p.setValue ("driftMode", instrument.drift.load());
        p.setValue ("cables", juce::String (savePatch (patch.graph)));
        p.setValue ("cableDepths", juce::String (savePatch (patch.graph, true)));
        if (auto xml = devices.createStateXml()) p.setValue ("audio", xml.get());
        p.saveIfNeeded();
        settingsDirty = false;
        lastSave = juce::Time::getMillisecondCounter();
    }

    // ---- --measure: real CoreAudio callback timing at several rates and buffer sizes, engine working hard
    struct MeasureStep { double rate; int buffer, model, dissolve; bool switching; };      // switching: to the next model every second, so that a tail rings all the time (two engines)
    void beginMeasure()
    {
        instrument.params[kFeedback] = 0.85f; instrument.params[kDrift] = 0.7f; instrument.params[kCouple] = 0.8f;
        for (double rate : { 44100.0, 48000.0, 96000.0 }) for (int buffer : { 32, 64, 128, 512 }) measureSteps.add ({ rate, buffer, 1, 0, false });
        for (double rate : { 48000.0, 96000.0 })      // RP-16
        {
            for (int model = 0; model < kNumModels; ++model) for (int dissolve : { 0, 4 }) measureSteps.add ({ rate, 32, model, dissolve, false });
            for (int dissolve : { 0, 4 }) measureSteps.add ({ rate, 32, 0, dissolve, true });
        }
        auto* device = devices.getCurrentAudioDevice();
        measureLog << "Device: " << (device != nullptr ? device->getName() : "none") << ", " << juce::SystemStats::getOperatingSystemName() << ", " << juce::SystemStats::getDeviceDescription()
                   << ", " << juce::Time::getCurrentTime().toISO8601 (true) << "\n\n"
                   << "| model | DISSOLVE | rate | buffer (asked/got) | period ms | callbacks | mean us | p99.9 us | max us | max % of period | late callbacks | max host-time gap ms | radio underruns | reconnects | engine faults | radio LIVE % of window | mean radio level 0..1 | ROOM on % of window | mean room level 0..1 |\n|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|\n";
        measureOriginal = devices.getAudioDeviceSetup();
        measureIndex = -1;
        measureNext = juce::Time::getMillisecondCounter() + 6000;      // let the stream start first
    }
    void stepMeasure()
    {
        const auto now = juce::Time::getMillisecondCounter();
        if (measureIndex >= 0 && measureIndex < measureSteps.size() && measureSteps.getReference (measureIndex).switching) instrument.model = (int) (now / 1000) % kNumModels;
        if (! measureSettling)      // what the engine was actually fed during the window, sampled 30 times a second
        {
            ++measureTicks;
            measureLive += instrument.radio.state() == Radio::State::Playing;
            measureRadioLevel += instrument.engine.meterRadioLevel.load();
            measureRoom += instrument.roomEnabled.load();
            measureRoomLevel += instrument.roomLevel.load();
        }
        if (now < measureNext) return;
        if (measureStalling)
        {
            measureLog << "\nPositive control (one callback deliberately held for three buffer periods at the last setting): late callbacks counted = "
                       << (juce::int64) instrument.perf.lateCallbacks.load() << ", max host-time gap " << juce::String (instrument.perf.maxGapMs.load(), 2) << " ms. "
                       << (instrument.perf.lateCallbacks.load() > 0 ? "The late-callback counter responds to an overrun." : "The late-callback counter did NOT respond: the zeros above are NOT evidence of no dropouts.") << "\n";
            devices.setAudioDeviceSetup (measureOriginal, true);         // put the interface back as it was found
            juce::File (measurePath).replaceWithText (measureLog);
            measurePath.clear();
            juce::JUCEApplication::quit();
            return;
        }
        if (measureSettling) { measureTicks = measureLive = measureRoom = 0; measureRadioLevel = measureRoomLevel = 0; instrument.perf.reset(); underruns0 = instrument.radio.underruns.load(); reconnects0 = instrument.radio.reconnects.load(); measureSettling = false; measureNext = now + 20000; return; }
        if (measureIndex >= 0)
        {
            const auto& step = measureSteps.getReference (measureIndex);
            const auto& perf = instrument.perf;
            const double fs = instrument.sampleRate.load(), period = fs > 0 ? 1000.0 * instrument.blockSize.load() / fs : 0, n = (double) juce::jmax<uint64_t> (1, perf.callbacks.load());
            measureLog << "| " << (step.switching ? "switched every second" : modelNames[step.model]) << " | " << dissolveNames[step.dissolve] << " | " << step.rate << " (" << fs << ") | " << step.buffer << " / " << instrument.blockSize.load() << " | " << juce::String (period, 3) << " | " << (juce::int64) perf.callbacks.load()
                       << " | " << juce::String (perf.sumUs.load() / n, 1) << " | " << juce::roundToInt (perf.percentileUs (0.999)) << " | " << juce::roundToInt (perf.maxUs.load())
                       << " | " << juce::String (period > 0 ? perf.maxUs.load() / (period * 10.0) : 0.0, 1) << " | " << (juce::int64) perf.lateCallbacks.load() << " | " << juce::String (perf.maxGapMs.load(), 2)
                       << " | " << instrument.radio.underruns.load() - underruns0 << " | " << instrument.radio.reconnects.load() - reconnects0 << " | " << instrument.engine.faults.load()
                       << " | " << juce::roundToInt (100.0 * measureLive / juce::jmax (1, measureTicks)) << " | " << juce::String (measureRadioLevel / juce::jmax (1, measureTicks), 2)
                       << " | " << juce::roundToInt (100.0 * measureRoom / juce::jmax (1, measureTicks)) << " | " << juce::String (measureRoomLevel / juce::jmax (1, measureTicks), 2) << " |\n";
        }
        if (++measureIndex >= measureSteps.size())
        {
            instrument.perf.reset();
            instrument.stallOnce = true;
            measureStalling = true;
            measureNext = now + 2000;
            return;
        }
        auto setup = devices.getAudioDeviceSetup();
        setup.sampleRate = measureSteps.getReference (measureIndex).rate;
        setup.bufferSize = measureSteps.getReference (measureIndex).buffer;
        instrument.model = measureSteps.getReference (measureIndex).model;
        instrument.dissolve = measureSteps.getReference (measureIndex).dissolve;
        devices.setAudioDeviceSetup (setup, true);
        measureSettling = true;
        measureNext = now + 5000;                                       // the stream restarts at the new rate; let it settle
    }

    Instrument instrument;
    juce::AudioDeviceManager devices;
    juce::ApplicationProperties settings;
    juce::MidiDeviceListConnection midiList;
    Look look;
    juce::TooltipWindow tooltips { this };

    std::array<juce::Slider, kNumParams> knobs;
    std::array<juce::Label, kNumParams> names;
    std::array<juce::TextButton, 3> modes;
    juce::ToggleButton roomButton, learn;
    juce::TextButton audioButton, panicButton, setUrl, labButton;
    juce::ComboBox models, places, feedbackModes, driftModes;
    std::array<juce::TextButton, 2> nav;
    juce::TextEditor urlEditor;
    juce::Label title, status, hint, depthRoute;
    juce::Slider depth;
    StationDial dialView;
    PatchBay patch;

    std::array<Station, kNumStations> stations;
    int wanted = 0, tuned = 0, midiInputs = 0;
    juce::uint32 wantedSince = 0, flashUntil = 0, lastSave = 0;
    bool settingsDirty = false;
    int ticks = 0;
    juce::String roomMessage, roomDevice, outputOverride, snapshotPath, switchBack;
    std::unique_ptr<juce::DatagramSocket> roomSocket;
    int roomPid = 0;
    juce::uint32 roomStarted = 0, roomHeard = 0, roomListeningSince = 0;

    juce::String measurePath, measureLog;
    const bool transient;
    juce::Array<MeasureStep> measureSteps;
    juce::AudioDeviceManager::AudioDeviceSetup measureOriginal;
    int measureIndex = -1, underruns0 = 0, reconnects0 = 0;
    bool measureSettling = false, measureStalling = false;
    int measureTicks = 0, measureLive = 0, measureRoom = 0;
    double measureRadioLevel = 0, measureRoomLevel = 0;
    juce::uint32 measureNext = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};

class App final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "WILDBAND"; }
    const juce::String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }
    bool moreThanOneInstanceAllowed() override { return false; }

    void initialise (const juce::String& commandLine) override
    {
        for (const auto& arg : juce::StringArray::fromTokens (commandLine, true))
            if (arg.startsWith ("--probe="))       // diagnostic: which CoreAudio operation makes macOS ask for the microphone
            {
                probeMicrophoneTrigger (arg.fromFirstOccurrenceOf ("=", false, false).unquoted().toStdString(), []
                {
                    const auto a = microphoneAccess();
                    return a == MicAccess::Granted ? "granted" : a == MicAccess::Denied ? "denied" : "undetermined";
                });
                return quit();
            }

        roomAtStart = commandLine.contains ("--room");
        for (const auto& arg : juce::StringArray::fromTokens (commandLine, true))
            if (arg.startsWith ("--profile=")) settingsProfile = juce::File::createLegalFileName (arg.fromFirstOccurrenceOf ("=", false, false).unquoted()).replaceCharacter (' ', '-');
        switchTest = commandLine.contains ("--switch-test");
        navTest = commandLine.contains ("--nav-test");
        for (const auto& arg : juce::StringArray::fromTokens (commandLine, true))
            if (arg.startsWith ("--log=")) statusLogPath = arg.fromFirstOccurrenceOf ("=", false, false).unquoted();
        juce::String measure;
        for (const auto& arg : juce::StringArray::fromTokens (commandLine, true))
            if (arg.startsWith ("--measure=")) measure = arg.fromFirstOccurrenceOf ("=", false, false).unquoted();
        int station = -1;
        for (const auto& arg : juce::StringArray::fromTokens (commandLine, true))
            if (arg.startsWith ("--station=")) station = arg.fromFirstOccurrenceOf ("=", false, false).getIntValue();
        juce::String output;                                  // --output=NAME (test aid): use this output device, ignore the saved one
        for (const auto& arg : juce::StringArray::fromTokens (commandLine, true))
            if (arg.startsWith ("--output=")) output = arg.fromFirstOccurrenceOf ("=", false, false).unquoted();
            else if (arg.startsWith ("--snapshot=")) output = "snapshot:" + arg.fromFirstOccurrenceOf ("=", false, false).unquoted();
        window = std::make_unique<Window> (measure, commandLine.contains ("--mute") || output.startsWith ("snapshot:"), station, output);
    }
    void shutdown() override { window = nullptr; }
    void systemRequestedQuit() override { quit(); }

private:
    struct Window final : juce::DocumentWindow
    {
        Window (const juce::String& measure, bool muted, int station, const juce::String& output) : DocumentWindow ("WILDBAND   build " WILDBAND_BUILD_SHORT, kBack, DocumentWindow::closeButton | DocumentWindow::minimiseButton)
        {
            setUsingNativeTitleBar (true);
            setContentOwned (new MainComponent (measure, muted, station, output), true);
            setResizable (true, false);
            setResizeLimits (860, kMinHeight, 1600, 1000);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
        }
        void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
    };
    std::unique_ptr<Window> window;
};
} // namespace

START_JUCE_APPLICATION (App)
