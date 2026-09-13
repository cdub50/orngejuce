#pragma once

#include <juce_core/juce_core.h>
#include "MusicTheoryEngine.h"

// Forward declaration.
class PatternSyncEngine;

//==============================================================================
/**
    MelodyGenerator — Algorithmic melody generator bound strictly to the
    selected scale (Major, Minor, Chromatic).
    
    Modulated by melody_density parameter (0.0 to 1.0) controlling
    note probability, rest frequency, and octave jumps.
*/
class MelodyGenerator final
{
public:
    /**
        Data structure for a single generated melody note.
    */
    struct MelodyNote
    {
        int  pitch       { -1 };     ///< MIDI note number.
        double startBeat { 0.0 };    ///< Start beat index within the entire track.
        double duration  { 0.0 };    ///< Duration in beats (quarter notes).
    };

    /**
        Generate melody notes for the entire loop.
    */
    static juce::Array<MelodyNote> generate (const PatternSyncEngine& syncEngine,
                                             int rootMidi,
                                             MusicTheoryEngine::ScaleType scale,
                                             float density,
                                             juce::Random& rng) noexcept;

    /**
        Generate melody notes for a single bar.
    */
    static juce::Array<MelodyNote> generateSingleBar (int barIndex, int totalBars,
                                                      int rootMidi,
                                                      MusicTheoryEngine::ScaleType scale,
                                                      float density,
                                                      juce::Random& rng) noexcept;

    /**
        Convert melody density (0.0-1.0) to notes per bar (1-6).
    */
    static int densityToNotesPerBar (float density) noexcept;

    MelodyGenerator () = delete;
    ~MelodyGenerator () = delete;
    MelodyGenerator (const MelodyGenerator&) = delete;
    MelodyGenerator& operator= (const MelodyGenerator&) = delete;
};
