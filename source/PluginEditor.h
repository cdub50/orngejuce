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
    ChordGenAudioEditor — The user interface for the ChordGen MIDI effect plugin.
    Contains:
      - ComboBoxes for key root, scale type, bar length, and chord voicing.
      - Sliders for BPM, chord density, melody density, and humanize.
      - Toggle button for host BPM enable/disable.
      - Generate All / Generate Chords / Generate Melody buttons + Export MIDI.
      - The PianoRollComponent for visualization.
*/
class ChordGenAudioEditor  : public juce::AudioProcessorEditor
{
public:
    explicit ChordGenAudioEditor (ChordGenAudioProcessor&);
    ~ChordGenAudioEditor () override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    //----- Parameter references (raw pointers from APVTS) -----
    ChordGenAudioProcessor& audioProcessor;

    //----- UI Controls -----

    // Key root selector (12 chromatic notes).
    juce::ComboBox keyRootComboBox;

    // Scale type selector (Major, Minor, Chromatic).
    juce::ComboBox scaleTypeComboBox;

    // Bar length selector (4, 8, 16, 32).
    juce::ComboBox barLengthComboBox;

    // Chord voicing selector (3, 4 or 5 notes per chord).
    juce::ComboBox chordSizeComboBox;

    // BPM slider (30-300).
    juce::Slider bpmSlider;

    // Chord slices slider (0.0-1.0 → 1,2,3,4,6,8 slices per bar).
    juce::Slider chordDensitySlider;

    // Slice position slider (0.0-1.0 phase of the slice pattern within a bar).
    juce::Slider slicePositionSlider;

    // Melody density slider (0.0-1.0).
    juce::Slider melodyDensitySlider;

    // Humanize slider (0.0-1.0).
    juce::Slider humanizeSlider;

    // Host BPM toggle.
    juce::TextButton hostBPMToggle;

    // Generate All button — fresh random seed for both chords and melody.
    juce::TextButton generateButton;

    // Generate Chords button — regenerates only the chord pattern.
    juce::TextButton generateChordsButton;

    // Generate Melody button — regenerates only the melody line.
    juce::TextButton generateMelodyButton;

    // Export MIDI button — saves the generated chords + melody as a .mid file.
    juce::TextButton exportMidiButton;

    // Labels for left-panel controls.
    std::unique_ptr<juce::Label> keyRootLabel;
    std::unique_ptr<juce::Label> scaleTypeLabel;
    std::unique_ptr<juce::Label> barLengthLabel;
    std::unique_ptr<juce::Label> chordSizeLabel;
    std::unique_ptr<juce::Label> bpmLabel;
    std::unique_ptr<juce::Label> chordDensityLabel;
    std::unique_ptr<juce::Label> slicePositionLabel;
    std::unique_ptr<juce::Label> melodyDensityLabel;
    std::unique_ptr<juce::Label> humanizeLabel;
    std::unique_ptr<juce::Label> hostBPMLabel;

    // Piano roll display.
    std::unique_ptr<juce::Component> pianoRoll;

    //----- Layout constants -----
    static constexpr int labelHeight  = 18;
    static constexpr int controlHeight = 28;
    static constexpr int gapBetweenControls = 6;
    static constexpr int leftPanelWidth  = 240;

    /** Initialize all UI controls with labels and callbacks. */
    void setupControls();

    /** Layout controls in the left panel and piano roll on the right. */
    void layoutControls();

    /** Callback when any parameter changes — trigger regeneration. */
    void onParameterChange();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChordGenAudioEditor)
};
