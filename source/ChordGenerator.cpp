#include "ChordGenerator.h"
#include "PatternSyncEngine.h"

//==============================================================================
int ChordGenerator::densityToNumChordsPerBar (float density) noexcept
{
    // Map density 0.0-1.0 to 1-4 chords per bar.
    // At 0.1 density → 1 chord/bar; at 1.0 density → 4 chords/bar.
    int chords = static_cast<int> (std::round (1.f + density * 3.f));
    return juce::jlimit (1, 4, chords);
}

ChordGenerator::ChordBlock ChordGenerator::generateSingleBar (
    int barIndex, int /*totalBars*/, int rootMidi,
    MusicTheoryEngine::ScaleType scale, float density,
    juce::Random& rng) noexcept
{
    ChordBlock block;
    std::fill (std::begin (block.pitches), std::end (block.pitches), -1);

    int numChords = densityToNumChordsPerBar (density);
    auto const& scaleIntervals = MusicTheoryEngine::getScaleIntervals (scale);
    auto harmonySequence = MusicTheoryEngine::getFunctionalHarmonySequence (scale);
    const int seqSize = static_cast<int> (harmonySequence.size());

    int totalChords = 0;

    for (int c = 0; c < numChords; ++c)
    {
        int harmonyIdx = (barIndex + c) % seqSize;

        // Occasional "surprise" chord: substitute a random diatonic degree
        // from the functional sequence so each seed produces a distinct
        // (but still diatonic) progression.
        if (rng.nextInt (10) < 3)
            harmonyIdx = rng.nextInt (seqSize);

        int scaleDegree = harmonySequence[static_cast<size_t> (harmonyIdx)];
        scaleDegree = juce::jlimit (0, static_cast<int> (scaleIntervals.size()) - 1,
                                   scaleDegree);

        // Calculate semitone offset for this scale degree.
        int semitoneOffset = scaleIntervals[0];
        for (int j = 1; j <= scaleDegree; ++j)
        {
            semitoneOffset += scaleIntervals[static_cast<size_t> (j)];
        }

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

        int pitch3 = chordRoot + thirdSemitone;
        int pitch5 = chordRoot + 7;  // perfect fifth (always)
        pitch3 = juce::jlimit (0, 127, pitch3);
        pitch5 = juce::jlimit (0, 127, pitch5);

        int idx = totalChords;
        if (idx < 24) block.pitches[idx++] = chordRoot;
        if (idx < 24) block.pitches[idx++] = pitch3;
        if (idx < 24) block.pitches[idx++] = pitch5;
        totalChords = idx;
    }

    block.numNotes = totalChords;
    block.barIndex = barIndex;
    return block;
}

juce::Array<ChordGenerator::ChordBlock> ChordGenerator::generate (
    const PatternSyncEngine& syncEngine, int rootMidi,
    MusicTheoryEngine::ScaleType scale, float density,
    juce::Random& rng) noexcept
{
    juce::Array<ChordBlock> result;
    int totalBars = syncEngine.getBarCount();

    for (int bar = 0; bar < totalBars; ++bar)
    {
        result.add (generateSingleBar (bar, totalBars, rootMidi, scale, density, rng));
    }

    return result;
}
