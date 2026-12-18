#include "helpers/test_helpers.h"
#include <PluginProcessor.h>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>
#include <set>
#include <cmath>

TEST_CASE ("one is equal to one", "[dummy]")
{
    REQUIRE (1 == 1);
}

TEST_CASE ("Plugin instance", "[instance]")
{
    ChordGenAudioProcessor testPlugin;

    SECTION ("name")
    {
        CHECK_THAT (testPlugin.getName().toStdString(),
            Catch::Matchers::Equals ("ChordGen"));
    }

    SECTION ("has editor")
    {
        CHECK (testPlugin.hasEditor());
    }

    SECTION ("buses layout supported")
    {
        auto layouts = testPlugin.getBusesLayout();
        CHECK (testPlugin.isBusesLayoutSupported (layouts));
    }
}

TEST_CASE ("generation produces valid data", "[generation]")
{
    ChordGenAudioProcessor plugin;

    // Use maximum density (1.0) to guarantee all bars generate chords.
    plugin.setCachedDensityChords (1.0f);
    plugin.setCachedDensityMelody (1.0f);

    auto data = plugin.generatePublic();

    REQUIRE (data != nullptr);
    REQUIRE (!data->chords.empty());
    REQUIRE (!data->melody.empty());

    SECTION ("chord blocks have valid pitches")
    {
        for (const auto& chord : data->chords)
        {
            CHECK (chord.barIndex >= 0);
            // At least one pitch should be valid (>= 0).
            bool hasValidPitch = false;
            for (int p : chord.pitches)
            {
                if (p >= 0) { hasValidPitch = true; break; }
            }
            CHECK (hasValidPitch);
        }
    }

    SECTION ("melody notes are in range")
    {
        for (const auto& note : data->melody)
        {
            CHECK ((note.pitch >= 0 && note.pitch < 128));
            CHECK (note.startBeat >= 0);
            CHECK (note.duration > 0);
        }
    }

    SECTION ("chord count matches bar length")
    {
        // Default: 4 bars (barLengthIdx=0 → 4 bars).
        CHECK (data->chords.size() == 4);
    }
}

TEST_CASE ("different root notes produce different root pitches", "[generation]")
{
    ChordGenAudioProcessor plugin;

    // Use cached setter to directly set the value (bypasses async message queue).
    plugin.setCachedKeyRoot (0);   // C
    auto dataC = plugin.generatePublic();

    plugin.setCachedKeyRoot (7);   // G
    auto dataG = plugin.generatePublic();

    // The first chord's root pitch should differ (C4=60 vs G4=67).
    CHECK (dataC->chords[0].pitches[0] != dataG->chords[0].pitches[0]);
}

TEST_CASE ("major vs minor scales produce different chords", "[generation]")
{
    ChordGenAudioProcessor plugin;

    // Set root to C (MIDI 60).
    plugin.setCachedKeyRoot (0);

    // Generate with Major scale.
    plugin.setCachedScaleType (0);  // Major
    auto dataMajor = plugin.generatePublic();

    // Generate with Minor scale.
    plugin.setCachedScaleType (1);  // Minor
    auto dataMinor = plugin.generatePublic();

    // The second note in the first chord should differ (E vs Eb).
    CHECK (dataMajor->chords[0].pitches[1] != dataMinor->chords[0].pitches[1]);
}

TEST_CASE ("bar length controls chord count", "[generation]")
{
    ChordGenAudioProcessor plugin;

    // Use the cached setter methods to directly update the cache (bypassing the async message queue).
    auto setBarLengthDirect = [&plugin] (int index)
    {
        plugin.setCachedBarLength (index);  // 0=4, 1=8, 2=16, 3=32
        plugin.regenerate();
    };

    // 4 bars (index 0).
    setBarLengthDirect (0);
    auto data4 = plugin.generatePublic();
    CHECK (data4->chords.size() == 4);

    // 8 bars (index 1).
    setBarLengthDirect (1);
    auto data8 = plugin.generatePublic();
    CHECK (data8->chords.size() == 8);

    // 16 bars (index 2).
    setBarLengthDirect (2);
    auto data16 = plugin.generatePublic();
    CHECK (data16->chords.size() == 16);

    // 32 bars (index 3).
    setBarLengthDirect (3);
    auto data32 = plugin.generatePublic();
    CHECK (data32->chords.size() == 32);
}

TEST_CASE ("chord density controls rhythmic slices per bar", "[generation]")
{
    ChordGenAudioProcessor plugin;

    // Density 0.0 → 1 slice per bar (whole-bar chord); density 1.0 → 8
    // slices (sixteenths). See ChordGenerator::densityToSlicesPerBar.
    plugin.setCachedDensityChords (0.0f);
    plugin.regenerate();
    auto dataMin = plugin.generatePublic();
    int maxSlicesMin = 0;
    int maxNotesMin = 0;
    for (const auto& c : dataMin->chords)
    {
        maxSlicesMin = std::max (maxSlicesMin, c.slicesPerBar);
        maxNotesMin = std::max (maxNotesMin, c.numNotes);
    }
    CHECK (maxSlicesMin == 1);   // Whole-bar chord
    CHECK (maxNotesMin == 3);    // Default triad voicing

    plugin.setCachedDensityChords (1.0f);
    plugin.regenerate();
    auto dataMax = plugin.generatePublic();
    int maxSlicesMax = 0;
    for (const auto& c : dataMax->chords)
        maxSlicesMax = std::max (maxSlicesMax, c.slicesPerBar);
    CHECK (maxSlicesMax == 8);   // Sixteenths
    CHECK (maxSlicesMax > maxSlicesMin);
}

TEST_CASE ("slice position shifts chord onsets", "[generation]")
{
    ChordGenAudioProcessor plugin;
    plugin.setCachedDensityChords (1.0f);  // 8 slices per bar
    plugin.setCachedSlicePosition (0.5);
    plugin.regenerate();

    auto data = plugin.generatePublic();
    REQUIRE (data != nullptr);
    REQUIRE (!data->chords.empty());

    const auto& c = data->chords[0];
    CHECK (c.slicesPerBar == 8);

    // Position 0.5 shifts every slice by half a bar: slice 0 lands at 0.5,
    // slice 4 wraps to 0.0 ((4/8 + 0.5) mod 1).
    CHECK (std::abs (c.sliceOnsetFraction (0) - 0.5) < 1e-9);
    CHECK (std::abs (c.sliceOnsetFraction (4) - 0.0) < 1e-9);

    // Position 0 puts the slices back on the bar grid.
    plugin.setCachedSlicePosition (0.0);
    plugin.regenerate();
    auto data2 = plugin.generatePublic();
    const auto& c2 = data2->chords[0];
    CHECK (std::abs (c2.sliceOnsetFraction (0) - 0.0) < 1e-9);
    CHECK (std::abs (c2.sliceOnsetFraction (4) - 0.5) < 1e-9);
}

TEST_CASE ("chord size controls notes per chord", "[generation]")
{
    ChordGenAudioProcessor plugin;

    // Chord size index 0-2 → 3/4/5 notes per chord (one chord per bar,
    // rhythmically sliced by the density control).
    plugin.setCachedDensityChords (1.0f);

    plugin.setCachedChordSize (0);  // 3 notes (triad)
    plugin.regenerate();
    auto dataTriad = plugin.generatePublic();
    int maxNotesTriad = 0;
    for (const auto& c : dataTriad->chords)
        maxNotesTriad = std::max (maxNotesTriad, c.numNotes);
    CHECK (maxNotesTriad == 3);  // One triad per bar

    plugin.setCachedChordSize (1);  // 4 notes (7th chords)
    plugin.regenerate();
    auto data7th = plugin.generatePublic();
    int maxNotes7th = 0;
    for (const auto& c : data7th->chords)
        maxNotes7th = std::max (maxNotes7th, c.numNotes);
    CHECK (maxNotes7th == 4);  // One 7th chord per bar

    plugin.setCachedChordSize (2);  // 5 notes (9th chords)
    plugin.regenerate();
    auto data9th = plugin.generatePublic();
    int maxNotes9th = 0;
    for (const auto& c : data9th->chords)
        maxNotes9th = std::max (maxNotes9th, c.numNotes);
    CHECK (maxNotes9th == 5);  // One 9th chord per bar
    CHECK (maxNotes9th > maxNotes7th);
    CHECK (maxNotes7th > maxNotesTriad);

    // The APVTS parameter exists and round-trips through the setter.
    CHECK (plugin.getParamChordSize() != nullptr);
    plugin.setChordSizeValue (1.0f);
    CHECK (plugin.getChordSizeIndex() == 2);
    plugin.setChordSizeValue (0.f);
    CHECK (plugin.getChordSizeIndex() == 0);
}

TEST_CASE ("midi export writes a valid two-track file", "[generation]")
{
    ChordGenAudioProcessor plugin;
    plugin.setCachedDensityChords (1.0f);  // 4 chords/bar → 12 notes/bar (triads)
    plugin.setCachedDensityMelody (1.0f);
    plugin.regenerate();

    auto data = plugin.getGeneratedData();
    REQUIRE (data != nullptr);

    int expectedChordNotes = 0;
    for (const auto& c : data->chords)
        expectedChordNotes += c.numNotes * c.slicesPerBar;
    int expectedMelodyNotes = static_cast<int> (data->melody.size());

    auto tempFile = juce::File::getSpecialLocation (juce::File::tempDirectory)
                          .getChildFile ("chordgen_export_test.mid");
    tempFile.deleteFile();

    SECTION ("export succeeds and the file reads back with the right note counts")
    {
        CHECK (plugin.exportMidiToFile (tempFile));
        REQUIRE (tempFile.existsAsFile());
        CHECK (tempFile.getSize() > 4);

        juce::MidiFile readBack;
        auto stream = tempFile.createInputStream();
        REQUIRE (stream != nullptr);
        CHECK (readBack.readFrom (*stream));
        CHECK (readBack.getNumTracks() == 2);

        int chordNoteOns = 0, melodyNoteOns = 0;
        auto* t0 = readBack.getTrack (0);
        auto* t1 = readBack.getTrack (1);
        REQUIRE (t0 != nullptr);
        REQUIRE (t1 != nullptr);

        for (int i = 0; i < t0->getNumEvents(); ++i)
            if (t0->getEventPointer (i)->message.isNoteOn())
                ++chordNoteOns;
        for (int i = 0; i < t1->getNumEvents(); ++i)
            if (t1->getEventPointer (i)->message.isNoteOn())
                ++melodyNoteOns;

        CHECK (chordNoteOns == expectedChordNotes);
        CHECK (melodyNoteOns == expectedMelodyNotes);
    }

    SECTION ("chord notes are scheduled at bar boundaries")
    {
        plugin.setCachedDensityChords (0.f);  // 1 slice → whole-bar chords
        plugin.regenerate();

        REQUIRE (plugin.exportMidiToFile (tempFile));

        juce::MidiFile readBack;
        auto stream = tempFile.createInputStream();
        REQUIRE (stream != nullptr);
        REQUIRE (readBack.readFrom (*stream));

        auto* chordTrack = readBack.getTrack (0);
        REQUIRE (chordTrack != nullptr);

        // Default bar length = 4 bars in 4/4 at 480 tpq → bar starts at
        // ticks {0, 1920, 3840, 5760}.
        std::set<double> chordNoteOnTicks;
        for (int i = 0; i < chordTrack->getNumEvents(); ++i)
        {
            auto& msg = chordTrack->getEventPointer (i)->message;
            if (msg.isNoteOn())
                chordNoteOnTicks.insert (msg.getTimeStamp());
        }

        const std::set<double> expected { 0.0, 1920.0, 3840.0, 5760.0 };
        CHECK (chordNoteOnTicks == expected);
    }

    tempFile.deleteFile();
}

TEST_CASE ("generated and exported pitches follow the selected key", "[generation]")
{
    ChordGenAudioProcessor plugin;
    plugin.setCachedKeyRoot (5);   // F
    plugin.setCachedScaleType (0); // Major
    plugin.setCachedDensityChords (1.0f);
    plugin.setCachedDensityMelody (1.0f);
    plugin.regenerate();

    auto data = plugin.getGeneratedData();
    REQUIRE (data != nullptr);

    // F major pitch classes: F G A Bb C D E = {5, 7, 9, 10, 0, 2, 4}
    const std::set<int> fMajor { 5, 7, 9, 10, 0, 2, 4 };

    for (const auto& c : data->chords)
        for (int i = 0; i < c.numNotes; ++i)
            CHECK (fMajor.count (c.pitches[static_cast<size_t> (i)] % 12) == 1);

    for (const auto& m : data->melody)
        CHECK (fMajor.count (m.pitch % 12) == 1);

    // The exported file must carry the same pitch classes.
    auto tempFile = juce::File::getSpecialLocation (juce::File::tempDirectory)
                          .getChildFile ("chordgen_key_test.mid");
    tempFile.deleteFile();
    REQUIRE (plugin.exportMidiToFile (tempFile));

    juce::MidiFile readBack;
    auto stream = tempFile.createInputStream();
    REQUIRE (stream != nullptr);
    REQUIRE (readBack.readFrom (*stream));

    for (int t = 0; t < readBack.getNumTracks(); ++t)
    {
        auto* track = readBack.getTrack (t);
        for (int i = 0; i < track->getNumEvents(); ++i)
        {
            auto& msg = track->getEventPointer (i)->message;
            if (msg.isNoteOn())
                CHECK (fMajor.count (msg.getNoteNumber() % 12) == 1);
        }
    }
    tempFile.deleteFile();
}

TEST_CASE ("processBlock schedules chord notes at bar positions", "[generation]")
{
    ChordGenAudioProcessor plugin;
    plugin.setCachedDensityChords (1.0f);  // 4 chords/bar → 12 notes/bar
    plugin.setCachedBarLength (0);          // 4 bars
    plugin.prepareToPlay (44100.0, 512);

    juce::AudioBuffer<float> audio (2, 512);
    juce::MidiBuffer midi;
    plugin.processBlock (audio, midi);

    const double samplesPerQuarter = 44100.0 * 60.0 / 120.0;  // 22050 at 120 BPM

    // A note-on must exist at every bar start (0, 4qp, 8qp, 12qp samples).
    // Before the bar-offset fix all chord notes sat at sample 0, so bars 1-3
    // would have no chord note-ons.
    for (int bar = 0; bar < 4; ++bar)
    {
        const double expectedSample = bar * 4.0 * samplesPerQuarter;
        bool found = false;
        for (const auto& md : midi)
        {
            if (md.getMessage().isNoteOn()
                && std::abs (static_cast<double> (md.samplePosition) - expectedSample) < 1.0)
            {
                found = true;
                break;
            }
        }
        CHECK (found);
    }
}

namespace
{
    bool melodiesEqual (const std::vector<ChordGenAudioProcessor::GeneratedData::MelodyNote>& a,
                        const std::vector<ChordGenAudioProcessor::GeneratedData::MelodyNote>& b)
    {
        if (a.size() != b.size()) return false;
        for (size_t i = 0; i < a.size(); ++i)
            if (a[i].pitch != b[i].pitch
                || !juce::approximatelyEqual (a[i].startBeat, b[i].startBeat)
                || !juce::approximatelyEqual (a[i].duration, b[i].duration))
                return false;
        return true;
    }

    bool chordsEqual (const std::vector<ChordGenAudioProcessor::GeneratedData::ChordBlock>& a,
                      const std::vector<ChordGenAudioProcessor::GeneratedData::ChordBlock>& b)
    {
        if (a.size() != b.size()) return false;
        for (size_t i = 0; i < a.size(); ++i)
            if (a[i].barIndex != b[i].barIndex
                || a[i].numNotes != b[i].numNotes
                || a[i].pitches != b[i].pitches)
                return false;
        return true;
    }
}

TEST_CASE ("regenerating chords keeps the melody", "[generation]")
{
    ChordGenAudioProcessor plugin;

    // Use maximum density (1.0) to guarantee all bars generate chords/notes.
    plugin.setCachedDensityChords (1.0f);
    plugin.setCachedDensityMelody (1.0f);

    // Baseline full generation.
    plugin.regenerate();
    auto base = plugin.getGeneratedData();
    REQUIRE (base != nullptr);
    REQUIRE (!base->chords.empty());
    REQUIRE (!base->melody.empty());

    auto baseMelody = base->melody;

    plugin.regenerateChordsWithNewSeed();
    auto after = plugin.getGeneratedData();
    REQUIRE (after != nullptr);

    // Melody must be unchanged.
    CHECK (melodiesEqual (after->melody, baseMelody));

    // Chords should be a fresh pattern (new seed vs baseline seed 0).
    CHECK (!chordsEqual (after->chords, base->chords));
}

TEST_CASE ("regenerating melody keeps the chords", "[generation]")
{
    ChordGenAudioProcessor plugin;

    // Use maximum density (1.0) to guarantee all bars generate chords/notes.
    plugin.setCachedDensityChords (1.0f);
    plugin.setCachedDensityMelody (1.0f);

    // Baseline full generation.
    plugin.regenerate();
    auto base = plugin.getGeneratedData();
    REQUIRE (base != nullptr);
    REQUIRE (!base->chords.empty());
    REQUIRE (!base->melody.empty());

    auto baseChords = base->chords;

    plugin.regenerateMelodyWithNewSeed();
    auto after = plugin.getGeneratedData();
    REQUIRE (after != nullptr);

    // Chords must be unchanged.
    CHECK (chordsEqual (after->chords, baseChords));

    // Melody should be a fresh line (new seed vs baseline seed 0).
    CHECK (!melodiesEqual (after->melody, base->melody));
}

TEST_CASE ("repeated partial regeneration produces new results", "[generation]")
{
    ChordGenAudioProcessor plugin;

    plugin.setCachedDensityChords (1.0f);
    plugin.setCachedDensityMelody (1.0f);

    // Baseline full generation.
    plugin.regenerate();
    auto base = plugin.getGeneratedData();
    REQUIRE (base != nullptr);

    // Two consecutive chord regenerations: melody stays fixed, chords change.
    plugin.regenerateChordsWithNewSeed();
    auto first = plugin.getGeneratedData();
    REQUIRE (first != nullptr);

    plugin.regenerateChordsWithNewSeed();
    auto second = plugin.getGeneratedData();
    REQUIRE (second != nullptr);

    CHECK (melodiesEqual (first->melody, base->melody));
    CHECK (melodiesEqual (second->melody, base->melody));
    CHECK (!chordsEqual (first->chords, second->chords));

    // Two consecutive melody regenerations: chords stay fixed, melody changes.
    plugin.regenerateMelodyWithNewSeed();
    auto firstM = plugin.getGeneratedData();
    REQUIRE (firstM != nullptr);

    plugin.regenerateMelodyWithNewSeed();
    auto secondM = plugin.getGeneratedData();
    REQUIRE (secondM != nullptr);

    CHECK (chordsEqual (firstM->chords, second->chords));
    CHECK (chordsEqual (secondM->chords, second->chords));
    CHECK (!melodiesEqual (firstM->melody, secondM->melody));
}

TEST_CASE ("partial regeneration on a fresh plugin", "[generation]")
{
    ChordGenAudioProcessor plugin;

    // No prior full generation: chords are generated, melody stays empty.
    plugin.regenerateChordsWithNewSeed();
    auto chordsOnly = plugin.getGeneratedData();
    REQUIRE (chordsOnly != nullptr);
    CHECK (!chordsOnly->chords.empty());
    CHECK (chordsOnly->melody.empty());

    // Melody regeneration now fills in the melody, keeping those chords.
    auto keptChords = chordsOnly->chords;
    plugin.regenerateMelodyWithNewSeed();
    auto both = plugin.getGeneratedData();
    REQUIRE (both != nullptr);
    CHECK (chordsEqual (both->chords, keptChords));
    CHECK (!both->melody.empty());
}

#ifdef PAMPLEJUCE_IPP
    #include <ipp.h>

TEST_CASE ("IPP version", "[ipp]")
{
    // GitHub runner images update IPP independently of this repo — pinning an
    // exact version string here breaks CI on every image refresh (this already
    // happened once: Linux moved 2026.0.0 -> 2026.1.0). Just verify the
    // library is present and reports a year-based version string.
    CHECK_THAT (ippsGetLibVersion()->Version, Catch::Matchers::StartsWith ("20"));
}
#endif
