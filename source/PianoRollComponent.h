#pragma once

#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_data_structures/juce_data_structures.h>
#include <juce_dsp/juce_dsp.h>
#include <juce_events/juce_events.h>
#include <juce_graphics/juce_graphics.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include "PluginProcessor.h"

//==============================================================================
/**
    A custom Component that renders a piano roll visualization of generated
    chord and melody notes. Features:
      - Scrollable horizontal view (mouse drag or arrow keys).
      - Zoomable pitch axis (mouse wheel).
      - Background grid with white/black key bands and bar/beat lines.
      - Chord notes rendered as blue blocks, melody notes as green blocks.
      - Current playback position indicator.
*/
class PianoRollComponent final : public juce::Component
{
public:
    explicit PianoRollComponent (ChordGenAudioProcessor& proc)
        : processor (proc)
    {
        // Set up the component to fill its parent.
        setOpaque (true);
        setColour (juce::ResizableWindow::backgroundColourId, bgColour);

        // Enable mouse interaction for scrolling.
        setInterceptsMouseClicks (false, true);  // intercept mouse events for scrolling
    }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag  (const juce::MouseEvent&) override;
    void mouseUp    (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&,
                         const juce::MouseWheelDetails&) override;
    bool keyStateChanged (bool) override;

    // Called when generated data or display parameters change
    void refreshDisplay ();

private:
    //----- Configuration constants -----
    static constexpr int totalMidiNotes = 128;      // C0 (MIDI 0) to B7 (MIDI 127)
    static constexpr int pixelsPerOctaveDefault = 48;
    static constexpr int barWidthDefault = 120;     // pixels per bar at 4/4
    static constexpr int labelColumnWidth = 60;     // left-side info column

    //----- Color scheme (static const, not constexpr — JUCE Colour is not constexpr) -----
    static const juce::Colour chordColour;
    static const juce::Colour melodyColour;
    static const juce::Colour chordOutlineColour;
    static const juce::Colour melodyOutlineColour;
    static const juce::Colour whiteKeyColour;
    static const juce::Colour blackKeyColour;
    static const juce::Colour gridColour;
    static const juce::Colour barlineColour;
    static const juce::Colour bgColour;
    static const juce::Colour cursorColour;

    ChordGenAudioProcessor& processor;

    //----- Scrolling state -----
    /** Horizontal scroll offset (pixels). */
    float scrollOffset{ 0.f };

    /** Whether the user is currently dragging to scroll. */
    bool isDragging{ false };

    /** Last mouse X position for scroll delta calculation. */
    float lastMouseX{ 0.f };

    //----- Zoom state -----
    /** Pixels per octave (zoom level). Default 48, range 16-96. */
    int pixelsPerOctave{ pixelsPerOctaveDefault };

    /** Viewport dimensions (updated in resized). */
    int viewWidth{ 0 };
    int viewHeight{ 0 };

    //----- Drawing helpers -----

    /** Return the Y pixel coordinate for a given MIDI note number. */
    int noteToY (int midiNote) const;

    /** Return the current pixels per note at the current zoom level. */
    double getPixelsPerNote() const;

    /** Draw the background grid (keys, bar lines, beat lines). */
    void drawGrid (juce::Graphics& g);

    /** Draw a single chord block. */
    void drawChord (juce::Graphics& g,
                    const ChordGenAudioProcessor::GeneratedData::ChordBlock& chord);

    /** Draw a single melody note. */
    void drawMelodyNote (juce::Graphics& g,
                         const ChordGenAudioProcessor::GeneratedData::MelodyNote& note);

    /** Draw the control labels (key, scale, density, etc.) on the left side. */
    void drawLabels (juce::Graphics& g);

    /** Draw the current playback position cursor. */
    void drawPlaybackCursor (juce::Graphics& g);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PianoRollComponent)
};
