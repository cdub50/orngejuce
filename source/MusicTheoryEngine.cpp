#include "MusicTheoryEngine.h"

//==============================================================================
const std::vector<int>& MusicTheoryEngine::getScaleIntervals (ScaleType scale) noexcept
{
    // Major:  W  W  H  W  W  W  H  (degrees 0-6)
    // Minor:  W  H  W  W  H  W  W  (degrees 0-6)
    // Chrom:  every semitone       (degrees 0-11)
    static const std::vector<int> majorIntervals  { 0, 2, 4, 5, 7, 9, 11 };
    static const std::vector<int> minorIntervals  { 0, 2, 3, 5, 7, 8, 10 };
    static const std::vector<int> chromaIntervals { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 };

    switch (scale)
    {
        case ScaleType::Major:   return majorIntervals;
        case ScaleType::Minor:   return minorIntervals;
        case ScaleType::Chromatic: return chromaIntervals;
    }
    return majorIntervals;  // fallback
}

std::vector<int> MusicTheoryEngine::getScaleDegrees (ScaleType scale) noexcept
{
    auto const& intervals = getScaleIntervals (scale);
    return std::vector<int> (intervals.begin(), intervals.end());
}

int MusicTheoryEngine::getMidiNoteForScaleDegree (int rootMidi, int degree,
                                                  ScaleType scale,
                                                  int octaveOffset) noexcept
{
    auto const& intervals = getScaleIntervals (scale);
    
    // Clamp degree to valid range
    int clampedDegree = juce::jlimit (0, static_cast<int> (intervals.size()) - 1, degree);
    
    // Look up the semitone offset for this degree
    int semitoneOffset = intervals[static_cast<size_t> (clampedDegree)];
    
    // Add root + semitone offset + octave shift
    int midiNote = rootMidi + semitoneOffset + (octaveOffset * 12);
    
    // Clamp to valid MIDI range
    return juce::jlimit (0, 127, midiNote);
}

juce::Array<int> MusicTheoryEngine::buildDiatonicChord (int rootMidi, int degree,
                                                        ScaleType scale,
                                                        int numNotes) noexcept
{
    juce::Array<int> pitches;
    auto const& intervals = getScaleIntervals (scale);
    
    // Validate numNotes: at least 3 (triad), up to 6 (9th chord)
    numNotes = juce::jlimit (3, 6, numNotes);
    
    // Get the chord root (scale degree's semitone offset from key root)
    int clampedDegree = juce::jlimit (0, static_cast<int> (intervals.size()) - 1, degree);
    int chordRootOffset = intervals[static_cast<size_t> (clampedDegree)];
    
    // Stack thirds within the scale
    pitches.add (rootMidi + chordRootOffset);  // Root
    
    for (int i = 1; i < numNotes; ++i)
    {
        // Stack thirds: skip every other scale degree
        int thirdIdx = i * 2;
        if (thirdIdx < static_cast<int> (intervals.size()))
        {
            // Calculate the actual semitone offset by summing scale intervals
            int semitoneOffset = intervals[0];  // base root offset
            for (int j = 1; j <= thirdIdx; ++j)
            {
                semitoneOffset += intervals[static_cast<size_t> (j)];
            }
            pitches.add (rootMidi + semitoneOffset);
        }
    }
    
    // Clamp all pitches to valid MIDI range
    for (auto& p : pitches)
    {
        p = juce::jlimit (0, 127, p);
    }
    
    return pitches;
}

juce::String MusicTheoryEngine::getRomanNumeral (int degree, ScaleType scale) noexcept
{
    // Roman numeral names for diatonic harmony
    // Major: I ii iii IV V vi vii°
    // Minor: i ii° III IV V iv° VI
    // UTF-8 escapes: \xc2\xb0 = U+00B0 (degree sign). Kept as byte escapes so the
    // source stays pure ASCII; decode with String::fromUTF8 (the plain char* ctor
    // asserts on non-ASCII in Debug).
    static const char* majorNumerals[]  = { "I", "ii", "iii", "IV", "V", "vi", "vii\xc2\xb0" };
    static const char* minorNumerals[]  = { "i", "ii\xc2\xb0", "III", "IV", "V", "iv\xc2\xb0", "VI" };
    static const char* chromaNumerals[] = { "1", "b2", "2", "#2/b3", "b3", "3", "#4/b5",
                                            "b6", "6", "#6/b7", "7", "b7" };
    
    if (scale == ScaleType::Chromatic)
    {
        int clamped = juce::jlimit (0, 11, degree);
        return juce::String (chromaNumerals[static_cast<size_t> (clamped)]);
    }
    
    auto const& intervals = getScaleIntervals (scale);
    int clampedDegree = juce::jlimit (0, static_cast<int> (intervals.size()) - 1, degree);
    
    if (scale == ScaleType::Major)
    {
        return juce::String::fromUTF8 (majorNumerals[static_cast<size_t> (clampedDegree)]);
    }
    
    // Minor scale
    return juce::String::fromUTF8 (minorNumerals[static_cast<size_t> (clampedDegree)]);
}

std::vector<int> MusicTheoryEngine::getFunctionalHarmonySequence (ScaleType scale) noexcept
{
    // Functional harmony progression for coherent chord progressions:
    // I, IV, V, vi, iii, ii, vii° (rotates across bars)
    // Minor: i, iv°, III, VI, v, VI, IV (rotates across bars)
    (void) scale;  // Use same sequence for all scales for now
    
    static const std::vector<int> sequence { 0, 3, 4, 5, 2, 1, 6 };
    return sequence;
}
