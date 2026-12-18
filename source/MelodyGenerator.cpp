#include "MelodyGenerator.h"
#include "PatternSyncEngine.h"

// Internal helper: generate a single melody note (not a class method).
static MelodyGenerator::MelodyNote generateSingleMelodyNote (
    int barIndex, int /*totalBars*/, int timeSigNum,
    int rootMidi, MusicTheoryEngine::ScaleType scale,
    int notesPerBar, int noteIndex,
    int currentScaleDegree,
    juce::Random& rng) noexcept
{
    MelodyGenerator::MelodyNote mNote;
    auto const& intervals = MusicTheoryEngine::getScaleIntervals (scale);
    
    // Position within the bar (in beats), with slight random offset.
    double beatSpacing = static_cast<double> (timeSigNum) / static_cast<double> (notesPerBar);
    double beatPos = noteIndex * beatSpacing + rng.nextFloat() * (beatSpacing * 0.3f);
    
    // Total beat index in the track.
    mNote.startBeat = static_cast<double> (barIndex) * timeSigNum + beatPos;
    
    // Duration: quarter note to half note, depending on density.
    double durBeats = beatSpacing * (0.5f + rng.nextFloat() * 0.5f);
    mNote.duration = std::min (durBeats, static_cast<double> (timeSigNum) - beatPos);
    if (mNote.duration <= 0.0)
        mNote.duration = 0.25;  // minimum quarter note
    
    // Pitch: stepwise melodic motion.
    // 70% chance of step (±1 scale degree), 30% chance of leap (±2-3 degrees).
    int step;
    if (rng.nextFloat() < 0.7f)
    {
        step = rng.nextBool() ? 1 : -1;
    }
    else
    {
        step = rng.nextInt (juce::Range<int> (-3, 4));
    }
    
    // Clamp to valid scale degree range.
    currentScaleDegree = juce::jlimit (0, static_cast<int> (intervals.size()) - 1,
                                      currentScaleDegree + step);
    
    // The intervals array already holds cumulative semitone offsets from the
    // scale root, so the offset for a degree is simply intervals[degree].
    // (Summing the cumulative values placed degrees >= 2 at wrong pitches,
    // which broke the selected key/scale in generated melodies.)
    int semitoneOffset = intervals[static_cast<size_t> (currentScaleDegree)];
    
    // Add octave jumps to keep melody in a comfortable range (C3=48 to E5=84).
    int melodyPitch = rootMidi + 12 + semitoneOffset;
    mNote.pitch = juce::jlimit (48, 84, melodyPitch);
    
    return mNote;
}

//==============================================================================
int MelodyGenerator::densityToNotesPerBar (float density) noexcept
{
    // Map density 0.0-1.0 to 1-6 notes per bar.
    int notes = static_cast<int> (std::round (1.f + density * 5.f));
    return juce::jlimit (1, 6, notes);
}

juce::Array<MelodyGenerator::MelodyNote> MelodyGenerator::generateSingleBar (
    int barIndex, int /*totalBars*/, int rootMidi,
    MusicTheoryEngine::ScaleType scale, float density,
    juce::Random& rng) noexcept
{
    juce::Array<MelodyGenerator::MelodyNote> notes;
    int timeSigNum = 4;  // default 4/4
    int notesPerBar = densityToNotesPerBar (density);
    
    // Use a deterministic scale degree starting point based on bar index.
    auto harmonySequence = MusicTheoryEngine::getFunctionalHarmonySequence (scale);
    int harmonyIdx = barIndex % static_cast<int> (harmonySequence.size());
    int startingDegree = harmonySequence[static_cast<size_t> (harmonyIdx)];
    startingDegree = juce::jlimit (0, static_cast<int> (MusicTheoryEngine::getScaleIntervals (scale).size()) - 1, startingDegree);
    
    // Generate notes for this bar.
    // Apply density-based probability: higher density = fewer rests.
    float triggerThreshold = 1.0f - (density * 0.8f);
    
    for (int n = 0; n < notesPerBar; ++n)
    {
        // Check if this note should be a rest (based on density).
        if (rng.nextFloat() < triggerThreshold)
            continue;  // skip this note (rest).
        
        MelodyGenerator::MelodyNote mNote = generateSingleMelodyNote (
            barIndex, 0, timeSigNum, rootMidi,
            scale, notesPerBar, n,
            startingDegree + n, rng);
        
        notes.add (mNote);
    }
    
    return notes;
}

juce::Array<MelodyGenerator::MelodyNote> MelodyGenerator::generate (
    const PatternSyncEngine& syncEngine, int rootMidi,
    MusicTheoryEngine::ScaleType scale, float density,
    juce::Random& rng) noexcept
{
    juce::Array<MelodyGenerator::MelodyNote> result;
    int totalBars = syncEngine.getBarCount();
    
    (void) syncEngine.getTimeSignatureNumerator();  // Used internally.
    
    for (int bar = 0; bar < totalBars; ++bar)
    {
        auto barNotes = generateSingleBar (bar, totalBars, rootMidi, scale, density, rng);
        // Insert each note individually to avoid JUCE Array insert API mismatch.
        for (const auto& note : barNotes)
        {
            result.add (note);
        }
    }
    
    return result;
}
