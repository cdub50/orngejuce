#pragma once

#include <juce_core/juce_core.h>
#include "MusicTheoryEngine.h"

// Forward declaration.
class PatternSyncEngine;

//==============================================================================
/**
    ChordGenerator — Generates diatonic chords (triads, 7ths, extensions)
    populated directly into JUCE MIDI structures.
    
    Modulated by chord_density parameter (0.0 to 1.0) to control
    trigger frequency and rhythm subdivisions.
*/
class ChordGenerator final
{
public:
    /**
        Data structure for a single generated chord block.
    */
    struct ChordBlock
    {
        int barIndex  { -1 };
        int pitches[24] { -1, -1, -1, -1, -1, -1,
                          -1, -1, -1, -1, -1, -1,
                          -1, -1, -1, -1, -1, -1,
                          -1, -1, -1, -1, -1, -1 };  ///< MIDI note numbers (unused = -1).
        int numNotes  { 0 };
        int slicesPerBar { 1 };   ///< Rhythmic slices per bar (1 = whole-bar chord).
        double slicePosition { 0.0 };  ///< Phase offset (0-1) of the slice pattern within the bar.
    };

    /**
        Generate chord blocks for the entire loop.

        @param chordSize  Notes per chord: 3 = triad, 4 = 7th chord, 5 = 9th chord.
    */
    static juce::Array<ChordBlock> generate (const PatternSyncEngine& syncEngine,
                                             int rootMidi,
                                             MusicTheoryEngine::ScaleType scale,
                                             float density,
                                             int chordSize,
                                             juce::Random& rng) noexcept;

    /**
        Generate a single chord block for one bar.

        @param chordSize  Notes per chord: 3 = triad, 4 = 7th chord, 5 = 9th chord.
    */
    static ChordBlock generateSingleBar (int barIndex, int totalBars,
                                         int rootMidi,
                                         MusicTheoryEngine::ScaleType scale,
                                         float density,
                                         int chordSize,
                                         juce::Random& rng) noexcept;

    /**
        Convert chord density (0.0-1.0) to rhythmic slices per bar:
        {1, 2, 3, 4, 6, 8} — whole bar, halves, triplet feel, quarters,
        eighths, sixteenths.
    */
    static int densityToSlicesPerBar (float density) noexcept;

    ChordGenerator () = delete;
    ~ChordGenerator () = delete;
    ChordGenerator (const ChordGenerator&) = delete;
    ChordGenerator& operator= (const ChordGenerator&) = delete;
};
