/*******************************************************************************
 PIP metadata block for JUCE 8 CMake pipeline.
 This block is required for the PIP (Plugin In Project) system to generate
 Main.cpp with createPluginFilter().

 BEGIN_JUCE_PIP_METADATA

 name:             ChordGen
 version:          0.0.1
 vendor:           ChordGen Audio
 website:          https://chordgen.audio
 description:      MIDI Chord and Melody Generator plugin.

 dependencies:     juce_audio_basics, juce_audio_devices, juce_audio_formats,
                   juce_audio_processors, juce_audio_utils, juce_core,
                   juce_data_structures, juce_dsp, juce_events,
                   juce_graphics, juce_gui_basics, juce_gui_extra

 exporters:        cmake

 type:             AudioProcessor
 mainClass:        ChordGenAudioProcessor

 useLocalCopy:     1

 END_JUCE_PIP_METADATA

*******************************************************************************/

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

#include "MusicTheoryEngine.h"
#include "PatternSyncEngine.h"
#include "ChordGenerator.h"
#include "MelodyGenerator.h"

//==============================================================================
/**
    ChordGenAudioProcessor — A JUCE 8 MIDI effect plugin that generates
    diatonic chords and complementary single-note melodies within a
    user-selected key and scale, visualized in a custom piano-roll component.

    This is a **MIDI effect** (not an audio synthesizer). It:
      - Accepts incoming MIDI messages (passed through unchanged).
      - Generates chord and melody MIDI notes based on selected parameters.
      - Outputs all generated notes as real MIDI messages.
      - Visualizes the generated data in a piano-roll component.

    Parameters exposed to host:
      - use_host_bpm   : Toggle (0/1) — use host transport BPM or local
      - bpm            : Float 30-300, default 120 — local BPM
      - key_root       : Choice C-B — root note (0-11)
      - scale_type     : Choice Major/Minor/Chromatic
      - bar_length     : Choice 4/8/16/32 Bars
      - chord_density  : Float 0.0-1.0 — controls chord trigger frequency
      - melody_density : Float 0.0-1.0 — controls melody note probability
      - humanize       : Float 0.0-1.0 — timing/velocity randomization

    Thread model:
      - Audio thread: processBlock generates MIDI events and adds them
        to the output buffer. Must be realtime-safe.
      - Message thread: parameter changes and regeneration trigger the
        generation engine. Results are stored in a thread-safe struct
        and polled by the PianoRollComponent.
*/
class ChordGenAudioProcessor  : public juce::AudioProcessor,
                              public juce::AudioProcessorValueTreeState::Listener
{
public:
    //==========================================================================
    /** Data structure produced by the generation engine. All members are
        read-only after construction, allowing safe sharing between threads. */
    struct GeneratedData
    {
        /** A single chord: array of MIDI note numbers (pitches), plus the
            rhythmic slicing for the bar (how many slice events, and where
            they sit within the bar). */
        struct ChordBlock
        {
            int barIndex{};
            std::array<int, 24> pitches{};  // unused entries are -1
            int numNotes{};                 // notes in the chord voicing
            int slicesPerBar{1};             // rhythmic slices per bar (1 = whole bar)
            double slicePosition{0.0};      // phase offset (0-1) of the slice pattern

            /** Onset fraction (0-1) of slice `slice` within its bar. */
            double sliceOnsetFraction (int slice) const noexcept
            {
                const int s = slicesPerBar > 0 ? slicesPerBar : 1;
                return std::fmod (static_cast<double> (slice) / static_cast<double> (s)
                                  + slicePosition, 1.0);
            }

            /** Onset in beats (from track start) of slice `slice` within the bar. */
            double sliceOnsetBeat (int slice, double beatsPerBar) const noexcept
            {
                return static_cast<double> (barIndex) * beatsPerBar
                     + sliceOnsetFraction (slice) * beatsPerBar;
            }

            /** Note duration in beats for a sliced chord event. */
            double sliceDurationBeats (double beatsPerBar) const noexcept
            {
                const int s = slicesPerBar > 0 ? slicesPerBar : 1;
                return s >= 2 ? (beatsPerBar / static_cast<double> (s)) * 0.75 : beatsPerBar;
            }
        };

        /** A single melody note: pitch + start beat (within bar) + duration (in beats). */
        struct MelodyNote
        {
            int pitch{};
            double startBeat{};  // beat index within the entire track
            double duration{};   // in beats
        };

        std::vector<ChordBlock> chords;
        std::vector<MelodyNote> melody;
    };

    //==========================================================================
    ChordGenAudioProcessor ();
    ~ChordGenAudioProcessor () override;

    //-- Non-realtime callbacks ------------------------------------------------
    void prepareToPlay (double sampleRate, int maximumBlockSize) override;
    void releaseResources () override;

    //-- Realtime audio/MIDI callback ------------------------------------------
    /** Generates chord and melody MIDI notes, adds them to the output buffer,
        and passes through all incoming MIDI messages unchanged. */
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlock (juce::AudioBuffer<double>&, juce::MidiBuffer&) override;

    //-- Editor ---------------------------------------------------------------
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    //-- Naming ---------------------------------------------------------------
    const juce::String getName() const override;
    bool acceptsMidi()    const override { return true;  }
    bool producesMidi()   const override { return true;  }
    double getTailLengthSeconds() const override { return 0; }

    //-- MIDI effect support --------------------------------------------------
    /** This plugin is a MIDI effect — it processes incoming MIDI and generates
        new MIDI output. */
    bool isMidiEffect() const override { return true; }

    //-- Program management ---------------------------------------------------
    int getNumPrograms()        override { return 1; }
    int getCurrentProgram()     override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    //-- State persistence ----------------------------------------------------
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //-- Bus layout -----------------------------------------------------------
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    //==========================================================================
    /** Accessor for the latest generated data (for the piano roll). */
    std::shared_ptr<GeneratedData> getGeneratedData() const;

    /** Trigger regeneration with current parameters (uses stored seed if set). */
    void regenerate();

    /** Trigger regeneration of chords AND melody with a fresh random seed
        (for the Generate All button). */
    void regenerateWithNewSeed();

    /** Regenerate only the chords with a fresh random seed, keeping the
        current melody unchanged (for the Generate Chords button). */
    void regenerateChordsWithNewSeed();

    /** Regenerate only the melody with a fresh random seed, keeping the
        current chords unchanged (for the Generate Melody button). */
    void regenerateMelodyWithNewSeed();

    /** Generate data with an explicit seed (0 = default deterministic). */
    std::shared_ptr<GeneratedData> generate (juce::uint32 seed);

    /** Access the APVTS for UI attachments. */
    juce::AudioProcessorValueTreeState* getAPVTS() const { return apvts.get(); }

    //----- APVTS::Listener interface -----
    void parameterChanged (const juce::String& parameterID, float newValue) override;

    //----- Public accessors for Tests -----
    juce::AudioProcessorParameter* getParamUseHostBPM()  const { return useHostBPMParam; }
    juce::AudioProcessorParameter* getParamBPM()         const { return bpmParam; }
    juce::AudioProcessorParameter* getParamKeyRoot()     const { return keyRootParam; }
    juce::AudioProcessorParameter* getParamScaleType()   const { return scaleTypeParam; }
    juce::AudioProcessorParameter* getParamBarLength()   const { return barLengthParam; }
    juce::AudioProcessorParameter* getParamChordSize()   const { return chordSizeParam; }
    juce::AudioProcessorParameter* getParamChordDensity()const { return chordDensityParam; }
    juce::AudioProcessorParameter* getParamSlicePosition()const { return slicePositionParam; }
    juce::AudioProcessorParameter* getParamMelodyDensity()const { return melodyDensityParam; }
    juce::AudioProcessorParameter* getParamHumanize()    const { return humanizeParam; }

    /** Generate data (public for testing). */
    std::shared_ptr<GeneratedData> generatePublic() { return generate(0); }

    /** Export the currently generated chords + melody as a two-track MIDI file
        (track 1: chords, track 2: melody, with tempo + time-signature meta).
        Returns true on success. */
    bool exportMidiToFile (const juce::File& destination) const;

    //----- Public static data for Editor -----
    /** Root note names for display. */
    static inline const juce::StringArray rootNoteNames
    {
        "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
    };

    /** Scale name strings. */
    static inline const juce::StringArray scaleNames
    {
        "Major", "Minor", "Chromatic"
    };

    /** Bar length names. */
    static inline const juce::StringArray barLengthNames
    {
        "4 Bars", "8 Bars", "16 Bars", "32 Bars"
    };

    /** Chord voicing (notes per chord) names. */
    static inline const juce::StringArray chordSizeNames
    {
        "3 Notes", "4 Notes", "5 Notes"
    };

    //----- Public accessors for Editor -----
    bool getUseHostBPM()  const { float n = useHostBPMParam->getValue(); return static_cast<bool> (std::round (n)); }
    void setUseHostBPM (bool val) { useHostBPMParam->setValueNotifyingHost (static_cast<float> (val)); }
    
    // AudioProcessorParameter::getValue()/setValueNotifyingHost() operate on the
    // normalised 0-1 domain (JUCE contract: "host will expect the value returned
    // to be between 0 and 1.0"), so convert to/from the actual 30-300 BPM range.
    float getBPM() const { return bpmRange.convertFrom0to1 (bpmParam->getValue()); }
    void setBPMValue (float val) { bpmParam->setValueNotifyingHost (bpmRange.convertTo0to1 (val)); }
    
    int  getKeyRootIndex()    const { float n = keyRootParam->getValue(); return static_cast<int> (std::round (n * 11.f)); }
    void setKeyRootValue (float val)
    {
        cachedKeyRoot = static_cast<int> (std::round (val * 11.f));
        keyRootParam->setValueNotifyingHost (val);
    }
    
    int  getScaleTypeIndex()   const { float n = scaleTypeParam->getValue(); return static_cast<int> (std::round (n * 2.f)); }
    void setScaleTypeValue (float val)
    {
        cachedScaleType = static_cast<int> (std::round (val * 2.f));
        scaleTypeParam->setValueNotifyingHost (val);
    }
    
    int  getBarLengthIndex()   const { float n = barLengthParam->getValue(); return static_cast<int> (std::round (n * 3.f)); }
    void setBarLengthValue (float val)
    {
        cachedBarLength = static_cast<int> (std::round (val * 3.f));
        barLengthParam->setValueNotifyingHost (val);
    }

    /** Chord voicing index: 0 = 3 notes (triad), 1 = 4 notes (7th), 2 = 5 notes (9th). */
    int  getChordSizeIndex()   const { float n = chordSizeParam->getValue(); return static_cast<int> (std::round (n * 2.f)); }
    void setChordSizeValue (float val)
    {
        cachedChordSize = static_cast<int> (std::round (val * 2.f));
        chordSizeParam->setValueNotifyingHost (val);
    }
    
    float getChordDensity()  const { return chordDensityParam->getValue(); }
    void setChordDensityValue (float val) { chordDensityParam->setValueNotifyingHost (val); }

    float getSlicePosition() const { return slicePositionParam->getValue(); }
    void setSlicePositionValue (float val)
    {
        cachedSlicePosition = val;
        slicePositionParam->setValueNotifyingHost (val);
    }
    
    float getMelodyDensity() const { return melodyDensityParam->getValue(); }
    void setMelodyDensityValue (float val) { melodyDensityParam->setValueNotifyingHost (val); }
    
    float getHumanize() const { return humanizeParam->getValue(); }
    void setHumanizeValue (float val) { humanizeParam->setValueNotifyingHost (val); }

    //----- Engine accessors -----
    const PatternSyncEngine& getSyncEngine() const noexcept { return syncEngine_; }
    PatternSyncEngine& getSyncEngine() noexcept { return syncEngine_; }

    //----- Cached setter methods for tests (bypass async message queue) -----
    void setCachedBarLength    (int val) { cachedBarLength = val; }
    void setCachedChordSize    (int val) { cachedChordSize = val; }
    void setCachedDensityChords(float val) { cachedChordDensity = val; }
    void setCachedSlicePosition  (double val) { cachedSlicePosition = val; }
    void setCachedDensityMelody(float val) { cachedMelodyDensity = val; }
    void setCachedKeyRoot      (int val) { cachedKeyRoot = val; }
    void setCachedScaleType    (int val) { cachedScaleType = val; }
    void setCachedHumanize     (float val) { cachedHumanize = val; }

private:
    //==========================================================================
    // Parameter handles (raw pointers from APVTS — JUCE 8 API)
    juce::AudioProcessorParameter*  useHostBPMParam  = nullptr;
    juce::AudioProcessorParameter*  bpmParam         = nullptr;
    juce::NormalisableRange<float>  bpmRange         { 30.f, 300.f, 1.f };
    juce::AudioProcessorParameter*  keyRootParam     = nullptr;
    juce::AudioProcessorParameter*  scaleTypeParam   = nullptr;
    juce::AudioProcessorParameter*  barLengthParam   = nullptr;
    juce::AudioProcessorParameter*  chordSizeParam   = nullptr;
    juce::AudioProcessorParameter*  chordDensityParam= nullptr;
    juce::AudioProcessorParameter*  slicePositionParam= nullptr;
    juce::AudioProcessorParameter*  melodyDensityParam= nullptr;
    juce::AudioProcessorParameter*  humanizeParam    = nullptr;

    // Value Tree State (owns all parameters)
    std::unique_ptr<juce::AudioProcessorValueTreeState> apvts;

    // Pattern synchronization engine (manages loop timing, BPM, bar length).
    PatternSyncEngine syncEngine_;

    // Latest generated data (shared_ptr for thread-safe sharing)
    std::shared_ptr<GeneratedData> lastGeneratedData;

    // Flag to trigger regeneration from message thread
    std::atomic<bool> regenerateFlag{ false };

    /** Cached raw parameter values — updated synchronously by parameterChanged(). */
    bool   cachedUseHostBPM  { false };

    /** Seed for deterministic regeneration (set by Generate buttons). 0 = default. */
    juce::uint32 regenerateSeed{ 0 };

    /** Monotonic counter so consecutive Generate clicks always get distinct seeds. */
    juce::uint32 seedCounter{ 0 };
    int    cachedKeyRoot     { 0 };   // 0-11
    int    cachedScaleType   { 0 };   // 0-2 (Major, Minor, Chromatic)
    int    cachedBarLength   { 0 };   // 0-3 (4, 8, 16, 32)
    int    cachedChordSize   { 0 };   // 0-2 (3, 4, 5 notes per chord)
    float  cachedChordDensity{ 0.5f }; // 0.0-1.0
    double cachedSlicePosition { 0.0 }; // 0.0-1.0 phase of the slice pattern
    float  cachedMelodyDensity{ 0.5f }; // 0.0-1.0
    float  cachedHumanize    { 0.0f }; // 0.0-1.0

    /** Generate chord blocks for the current parameters using the given RNG. */
    std::vector<GeneratedData::ChordBlock> generateChords (juce::Random& rng);

    /** Generate melody notes for the current parameters using the given RNG. */
    std::vector<GeneratedData::MelodyNote> generateMelody (juce::Random& rng);

    /** Create a fresh, guaranteed-unique random seed. */
    juce::uint32 makeNewSeed();

    /** Convert GeneratedData into MIDI messages and add to buffer. */
    void addGeneratedMidiToBuffer (const GeneratedData& data,
                                   juce::MidiBuffer& outputBuffer,
                                   int sampleRate, int blockSize) const;

    /** Query host transport position and update BPM if host BPM is enabled. */
    void queryHostTransport (juce::AudioPlayHead* playHead);

    // PianoRollComponent and Editor need access to parameter getters.
    friend class PianoRollComponent;
    friend class ChordGenAudioEditor;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChordGenAudioProcessor)
};
