#include "ChordGenerator.h"
#include "PatternSyncEngine.h"

//==============================================================================
int ChordGenerator::densityToSlicesPerBar (float density) noexcept
{
    // Map density 0.0-1.0 to rhythmic slice counts per bar:
    // 1 (whole bar), 2 (halves), 3 (triplet feel), 4 (quarters),
    // 6 (eighths), 8 (sixteenths).
    static const int sliceCounts[] = { 1, 2, 3, 4, 6, 8 };
    int idx = juce::jlimit (0, 5, static_cast<int> (std::round (density * 5.f)));
    return sliceCounts[idx];
}

ChordGenerator::ChordBlock ChordGenerator::generateSingleBar (
    int barIndex, int /*totalBars*/, int rootMidi,
    MusicTheoryEngine::ScaleType scale, float density,
    int chordSize, juce::Random& rng) noexcept
{
    ChordBlock block;
    std::fill (std::begin (block.pitches), std::end (block.pitches), -1);

    block.slicesPerBar = densityToSlicesPerBar (density);
    block.slicePosition = 0.0;  // stamped by the processor from its parameter

    auto const& scaleIntervals = MusicTheoryEngine::getScaleIntervals (scale);
    auto harmonySequence = MusicTheoryEngine::getFunctionalHarmonySequence (scale);
    const int seqSize = static_cast<int> (harmonySequence.size());

    // One chord per bar, sliced rhythmically into slicesPerBar events.
    {
        int harmonyIdx = barIndex % seqSize;

        // Occasional "surprise" chord: substitute a random diatonic degree
        // from the functional sequence so each seed produces a distinct
        // (but still diatonic) progression.
        if (rng.nextInt (10) < 3)
            harmonyIdx = rng.nextInt (seqSize);

        int scaleDegree = harmonySequence[static_cast<size_t> (harmonyIdx)];
        scaleDegree = juce::jlimit (0, static_cast<int> (scaleIntervals.size()) - 1,
                                   scaleDegree);

        // The scale intervals array already holds cumulative semitone
        // offsets from the scale root, so the chord root for a given degree
        // is simply intervals[scaleDegree] (summing the cumulative values
        // would place the root at the wrong pitch for degrees >= 2).
        int semitoneOffset = scaleIntervals[static_cast<size_t> (scaleDegree)];

        int chordRoot = rootMidi + semitoneOffset;
        chordRoot = juce::jlimit (0, 127, chordRoot);

        // Determine chord quality (major vs minor third).
        int thirdSemitone = 4;  // default major
        if (scale == MusicTheoryEngine::ScaleType::Major)
        {
            static const int minorDegrees[] = { 1, 2, 5, 6 };
            for (int d : minorDegrees) { if (scaleDegree == d) { thirdSemitone = 3; break; } }
        }
        else if (scale == MusicTheoryEngine::ScaleType::Minor)
        {
            // Natural minor: i, ii and vi are minor; III, V and VII major.
            thirdSemitone = 3;
            static const int majorDegrees[] = { 2, 5, 6 };
            for (int d : majorDegrees) { if (scaleDegree == d) { thirdSemitone = 4; break; } }
        }
        else  // Chromatic: random quality
        {
            thirdSemitone = rng.nextBool() ? 4 : 3;
        }

        //----- Chord voicing: 3 notes (triad), 4 notes (7th) or 5 notes (9th).
        int voicing = juce::jlimit (3, 5, chordSize);

        int pitch3 = chordRoot + thirdSemitone;
        int pitch5 = chordRoot + 7;  // perfect fifth (always)

        // The 7th and 9th stack thirds above the chord root. In the diatonic
        // scales a chord's 7th sits 6 scale degrees above the root degree and
        // its 9th 8 degrees above (degrees wrap within the 7-degree scale),
        // which yields the correct diatonic quality for each chord function.
        // The chromatic scale has no diatonic thirds, so fixed minor-7th /
        // minor-9th stacking (+10 / +14 semitones) is used instead.
        const int scaleSize = static_cast<int> (scaleIntervals.size());
        int pitch7 = -1, pitch9 = -1;

        if (voicing >= 4)
        {
            int seventhOffset = 10;  // minor 7th (chromatic default)
            if (scale != MusicTheoryEngine::ScaleType::Chromatic)
            {
                int rootOffset = scaleIntervals[static_cast<size_t> (scaleDegree)];
                int seventhDegree = (scaleDegree + 6) % scaleSize;
                seventhOffset = scaleIntervals[static_cast<size_t> (seventhDegree)] - rootOffset;
                if (seventhOffset < 0)
                    seventhOffset += 12;
            }
            pitch7 = chordRoot + seventhOffset;
        }

        if (voicing >= 5)
        {
            int ninthOffset = 14;  // minor 9th (chromatic default)
            if (scale != MusicTheoryEngine::ScaleType::Chromatic)
            {
                int rootOffset = scaleIntervals[static_cast<size_t> (scaleDegree)];
                int ninthDegree = (scaleDegree + 8) % scaleSize;
                ninthOffset = scaleIntervals[static_cast<size_t> (ninthDegree)] - rootOffset;
                if (ninthOffset < 0)
                    ninthOffset += 12;
            }
            pitch9 = chordRoot + ninthOffset;
        }

        pitch3 = juce::jlimit (0, 127, pitch3);
        pitch5 = juce::jlimit (0, 127, pitch5);

        int idx = 0;
        if (idx < 24) block.pitches[idx++] = chordRoot;
        if (idx < 24) block.pitches[idx++] = pitch3;
        if (idx < 24) block.pitches[idx++] = pitch5;
        if (pitch7 >= 0 && idx < 24) block.pitches[idx++] = pitch7;
        if (pitch9 >= 0 && idx < 24) block.pitches[idx++] = pitch9;
        block.numNotes = idx;
    }

    block.barIndex = barIndex;
    return block;
}

juce::Array<ChordGenerator::ChordBlock> ChordGenerator::generate (
    const PatternSyncEngine& syncEngine, int rootMidi,
    MusicTheoryEngine::ScaleType scale, float density,
    int chordSize, juce::Random& rng) noexcept
{
    juce::Array<ChordBlock> result;
    int totalBars = syncEngine.getBarCount();

    for (int bar = 0; bar < totalBars; ++bar)
    {
        result.add (generateSingleBar (bar, totalBars, rootMidi, scale, density, chordSize, rng));
    }

    return result;
}
