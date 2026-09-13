#pragma once

#include <juce_core/juce_core.h>
#include <vector>
#include <array>

//==============================================================================
/**
    MusicTheoryEngine — Core music theory utilities for ChordGen.
    
    Handles key/scale root, scale type selection, and pitch calculation
    using native JUCE types (juce::Array, juce::StringArray).
*/
class MusicTheoryEngine final
{
public:
    /** Key root note (0-11). C=0, C#=1, ..., B=11. */
    enum class KeyRoot : int
    {
        C   = 0,
        Cs  = 1,  // C#
        D   = 2,
        Ds  = 3,  // D#
        E   = 4,
        F   = 5,
        Fs  = 6,  // F#
        G   = 7,
        Gs  = 8,  // G#
        A   = 9,
        As  = 10, // A#
        B   = 11
    };

    /** Scale type: Major (diatonic), Minor (natural), or Chromatic (all 12). */
    enum class ScaleType : int
    {
        Major     = 0,
        Minor     = 1,
        Chromatic = 2
    };

    /** Root note display names for UI. */
    static inline const juce::StringArray rootNoteNames
    {
        "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
    };

    /** Scale type display names for UI. */
    static inline const juce::StringArray scaleTypeNames
    {
        "Major", "Minor", "Chromatic"
    };

    //==========================================================================
    /**
        Return the interval pattern (in semitones from root) for a given scale.
        Major:  {0, 2, 4, 5, 7, 9, 11}  (W W H W W W H)
        Minor:  {0, 2, 3, 5, 7, 8, 10}  (W H W W H W W)
        Chrom:  {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}  (all semitones)
    */
    static const std::vector<int>& getScaleIntervals (ScaleType scale) noexcept;

    /**
        Return the diatonic scale degrees (0-6) for Major/Minor, or all 12
        semitone offsets for Chromatic.
    */
    static std::vector<int> getScaleDegrees (ScaleType scale) noexcept;

    /**
        Calculate the MIDI note number for a given scale degree and root.
        
        @param rootMidi  MIDI note of the scale root (e.g. 60 for C4)
        @param degree    Scale degree (0 = tonic, 1 = supertonic, etc.)
        @param scale     The selected scale type
        @param octaveOffset  Additional octave offset (default 0)
        @return MIDI note number (0-127), clamped to valid range
    */
    static int getMidiNoteForScaleDegree (int rootMidi, int degree,
                                          ScaleType scale,
                                          int octaveOffset = 0) noexcept;

    /**
        Build a diatonic chord (triad, 7th, or extension) on a given scale degree.
        
        @param rootMidi  MIDI note of the key root (e.g. C4 = 60)
        @param degree    Scale degree to build chord on (0 = I, 1 = ii, etc.)
        @param scale     The selected scale type
        @param numNotes  Number of stacked thirds (3=triad, 4=7th, up to 6)
        @return Array of MIDI pitch numbers, clamped to 0-127
    */
    static juce::Array<int> buildDiatonicChord (int rootMidi, int degree,
                                                ScaleType scale,
                                                int numNotes) noexcept;

    /**
        Return the Roman numeral name for a given scale degree.
        E.g. degree 0 → "I", 3 → "IV", 5 → "V", 6 → "vii°".
    */
    static juce::String getRomanNumeral (int degree, ScaleType scale) noexcept;

    /**
        Return the functional harmony progression indices for a scale.
        These are the scale degrees used for chord root selection across bars.
    */
    static std::vector<int> getFunctionalHarmonySequence (ScaleType scale) noexcept;

    /**
        Convert a KeyRoot enum to its integer MIDI offset (0-11).
    */
    static int keyRootToInt (KeyRoot key) noexcept { return static_cast<int> (key); }

    /**
        Convert an integer (0-11) to a KeyRoot enum.
    */
    static KeyRoot intToKeyRoot (int value) noexcept
    {
        return static_cast<KeyRoot> (juce::jlimit (0, 11, value));
    }

    /**
        Convert a ScaleType enum to its integer index (0-2).
    */
    static int scaleTypeToInt (ScaleType scale) noexcept { return static_cast<int> (scale); }

    /**
        Convert an integer (0-2) to a ScaleType enum.
    */
    static ScaleType intToScaleType (int value) noexcept
    {
        return static_cast<ScaleType> (juce::jlimit (0, 2, value));
    }

    // No public construction/destruction — this is a static utility class.
    MusicTheoryEngine () = delete;
    ~MusicTheoryEngine () = delete;
    MusicTheoryEngine (const MusicTheoryEngine&) = delete;
    MusicTheoryEngine& operator= (const MusicTheoryEngine&) = delete;
};
