#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <ctime>

//==============================================================================
ChordGenAudioProcessor::ChordGenAudioProcessor ()
    // ChordGen is a MIDI effect (MIDI in -> MIDI out), but hosts such as
    // Ableton Live refuse to load VST3 plugins that declare no audio I/O at
    // all. We therefore expose transparent stereo main input/output buses
    // (audio is passed through untouched in processBlock) so the plugin
    // loads in every host. MIDI I/O is declared via the
    // JucePlugin_WantsMidiInput / JucePlugin_ProducesMidiOutput macros (set
    // from NEEDS_MIDI_INPUT / NEEDS_MIDI_OUTPUT in CMakeLists.txt) and the
    // VST3 wrapper creates the MIDI event buses from those macros.
    : AudioProcessor (AudioProcessor::BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      lastGeneratedData (std::make_shared<GeneratedData>())
{
    // Create APVTS with all parameters (JUCE 8 API).
    using Parameter = juce::AudioProcessorValueTreeState::Parameter;

    apvts = std::make_unique<juce::AudioProcessorValueTreeState>
        (*this, nullptr, "Parameters",
         juce::AudioProcessorValueTreeState::ParameterLayout
         {
             // use_host_bpm: Toggle (0=off, 1=on), default off.
             std::make_unique<Parameter>
                 (juce::ParameterID { "use_host_bpm", 1 }, "Use Host BPM",
                  juce::NormalisableRange<float> (0.f, 1.f),
                  0.f),

             // bpm: Float 30-300, default 120.
             std::make_unique<Parameter>
                 (juce::ParameterID { "bpm", 1 }, "BPM",
                  bpmRange,
                  120.f),

             // key_root: Choice C-B (0-11), default C (0).
             std::make_unique<Parameter>
                 (juce::ParameterID { "key_root", 1 }, "Key Root",
                  juce::NormalisableRange<float> (0.f, 1.f, 1.f / 11.f),
                  0.f),

             // scale_type: Choice Major/Minor/Chromatic (0-2), default Major (0).
             std::make_unique<Parameter>
                 (juce::ParameterID { "scale_type", 1 }, "Scale Type",
                  juce::NormalisableRange<float> (0.f, 1.f, 0.5f),
                  0.f),

             // bar_length: Choice 4/8/16/32 Bars (0-3), default 4 Bars (0).
             std::make_unique<Parameter>
                 (juce::ParameterID { "bar_length", 1 }, "Bar Length",
                  juce::NormalisableRange<float> (0.f, 1.f, 0.333f),
                  0.f),

             // chord_size: Choice 3/4/5 notes per chord (0-2), default triad (0).
             std::make_unique<Parameter>
                 (juce::ParameterID { "chord_size", 1 }, "Chord Size",
                  juce::NormalisableRange<float> (0.f, 1.f, 0.5f),
                  0.f),

             // chord_density: Float 0.0-1.0, default 0.5.
             // Rhythmic slices per bar: maps to {1,2,3,4,6,8}.
             std::make_unique<Parameter>
                 (juce::ParameterID { "chord_density", 1 }, "Chord Slices",
                  juce::NormalisableRange<float> (0.f, 1.f),
                  0.5f),

             // slice_position: Float 0.0-1.0, default 0.0 — phase of the
             // chord-slice pattern within each bar.
             std::make_unique<Parameter>
                 (juce::ParameterID { "slice_position", 1 }, "Slice Position",
                  juce::NormalisableRange<float> (0.f, 1.f),
                  0.f),

             // melody_density: Float 0.0-1.0, default 0.5.
             std::make_unique<Parameter>
                 (juce::ParameterID { "melody_density", 1 }, "Melody Density",
                  juce::NormalisableRange<float> (0.f, 1.f),
                  0.5f),

             // humanize: Float 0.0-1.0, default 0.0.
             std::make_unique<Parameter>
                 (juce::ParameterID { "humanize", 1 }, "Humanize",
                  juce::NormalisableRange<float> (0.f, 1.f),
                  0.f),
         });

    // Short-hand references (raw pointers from APVTS).
    useHostBPMParam   = apvts->getParameter ("use_host_bpm");
    bpmParam          = apvts->getParameter ("bpm");
    keyRootParam      = apvts->getParameter ("key_root");
    scaleTypeParam    = apvts->getParameter ("scale_type");
    barLengthParam    = apvts->getParameter ("bar_length");
    chordSizeParam    = apvts->getParameter ("chord_size");
    chordDensityParam = apvts->getParameter ("chord_density");
    slicePositionParam= apvts->getParameter ("slice_position");
    melodyDensityParam= apvts->getParameter ("melody_density");
    humanizeParam     = apvts->getParameter ("humanize");

    // Initialize cached values.
    cachedUseHostBPM  = false;
    cachedKeyRoot     = 0;
    cachedScaleType   = 0;
    cachedBarLength   = 0;
    cachedChordSize   = 0;
    cachedChordDensity= 0.5f;
    cachedSlicePosition = 0.0;
    cachedMelodyDensity= 0.5f;
    cachedHumanize    = 0.0f;

    // Set up parameter listeners.
    apvts->addParameterListener ("use_host_bpm",  this);
    apvts->addParameterListener ("bpm",           this);
    apvts->addParameterListener ("key_root",      this);
    apvts->addParameterListener ("scale_type",    this);
    apvts->addParameterListener ("bar_length",    this);
    apvts->addParameterListener ("chord_size",    this);
    apvts->addParameterListener ("chord_density", this);
    apvts->addParameterListener ("slice_position", this);
    apvts->addParameterListener ("melody_density",this);
    apvts->addParameterListener ("humanize",      this);

    // Initialize the sync engine with defaults.
    syncEngine_.setBarLength (PatternSyncEngine::BarLength::Four);
    syncEngine_.setBPM (120.f);
    syncEngine_.setUseHostBPM (false);
}

ChordGenAudioProcessor::~ChordGenAudioProcessor ()
{
}

//==============================================================================
void ChordGenAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    // Record the rate/block details so getSampleRate() works (the host wrapper
    // normally does this, but doing it here keeps the processor correct even
    // when driven directly, e.g. from unit tests).
    setRateAndBufferSizeDetails (sampleRate, samplesPerBlock);

    // Sync the PatternSyncEngine with current parameter values.
    syncEngine_.setBPM (getBPM());
    syncEngine_.setUseHostBPM (getUseHostBPM());

    int barLengthIdx = static_cast<int> (std::round (barLengthParam->getValue() * 3.f));
    barLengthIdx = juce::jlimit (0, 3, barLengthIdx);
    PatternSyncEngine::BarLength bl;
    switch (barLengthIdx)
    {
        case 0: bl = PatternSyncEngine::BarLength::Four;   break;
        case 1: bl = PatternSyncEngine::BarLength::Eight;  break;
        case 2: bl = PatternSyncEngine::BarLength::Sixteen;break;
        case 3: bl = PatternSyncEngine::BarLength::ThirtyTwo;break;
        default: bl = PatternSyncEngine::BarLength::Four;  break;
    }
    syncEngine_.setBarLength (bl);
    syncEngine_.reset();

    // Generate initial data.
    regenerate();
}

void ChordGenAudioProcessor::releaseResources ()
{
}

//==============================================================================
void ChordGenAudioProcessor::queryHostTransport (juce::AudioPlayHead* inPlayHead)
{
    if (!syncEngine_.getUseHostBPM() || inPlayHead == nullptr)
        return;

    auto positionInfo = inPlayHead->getPosition();
    if (positionInfo.hasValue() && positionInfo->getIsPlaying())
    {
        double hostBPM = positionInfo->getBpm().orFallback (120.0);
        if (hostBPM > 0.f)
        {
            syncEngine_.updateHostBPM (static_cast<float> (hostBPM));
        }
    }
}

void ChordGenAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                          juce::MidiBuffer& midiBuffer)
{
    // Audio is passed through untouched (transparent) — see constructor note.
    queryHostTransport (getPlayHead());

    auto outMidi = midiBuffer;

    if (regenerateFlag.exchange (false))
    {
        regenerate();
    }

    auto dataPtr = lastGeneratedData;
    if (dataPtr == nullptr || dataPtr->chords.empty())
        return;

    addGeneratedMidiToBuffer (*dataPtr, outMidi,
                              (int) getSampleRate(), buffer.getNumSamples());

    midiBuffer = outMidi;
}

void ChordGenAudioProcessor::processBlock (juce::AudioBuffer<double>& buffer,
                                          juce::MidiBuffer& midiBuffer)
{
    // Audio is passed through untouched (transparent) — see constructor note.
    queryHostTransport (getPlayHead());

    auto outMidi = midiBuffer;

    if (regenerateFlag.exchange (false))
    {
        regenerate();
    }

    auto dataPtr = lastGeneratedData;
    if (dataPtr == nullptr || dataPtr->chords.empty())
        return;

    addGeneratedMidiToBuffer (*dataPtr, midiBuffer,
                              (int) getSampleRate(), buffer.getNumSamples());
}

//==============================================================================
juce::AudioProcessorEditor* ChordGenAudioProcessor::createEditor()
{
    return new ChordGenAudioEditor (*this);
}

bool ChordGenAudioProcessor::hasEditor() const
{
    return true;
}

const juce::String ChordGenAudioProcessor::getName() const
{
    return "ChordGen";
}

//==============================================================================
void ChordGenAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto xml = apvts->copyState().createXml();
    juce::MemoryOutputStream (destData, true).writeString (xml->toString());
}

void ChordGenAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xmlState = getXmlFromBinary (data, sizeInBytes))
    {
        apvts->replaceState (juce::ValueTree::fromXml (*xmlState));

        // Re-assign parameter pointers.
        useHostBPMParam   = apvts->getParameter ("use_host_bpm");
        bpmParam          = apvts->getParameter ("bpm");
        keyRootParam      = apvts->getParameter ("key_root");
        scaleTypeParam    = apvts->getParameter ("scale_type");
        barLengthParam    = apvts->getParameter ("bar_length");
        chordSizeParam    = apvts->getParameter ("chord_size");
        chordDensityParam = apvts->getParameter ("chord_density");
        slicePositionParam= apvts->getParameter ("slice_position");
        melodyDensityParam= apvts->getParameter ("melody_density");
        humanizeParam     = apvts->getParameter ("humanize");

        // Sync the PatternSyncEngine with restored parameters.
        syncEngine_.setBPM (getBPM());
        syncEngine_.setUseHostBPM (getUseHostBPM());

        int barLengthIdx = static_cast<int> (std::round (barLengthParam->getValue() * 3.f));
        barLengthIdx = juce::jlimit (0, 3, barLengthIdx);
        PatternSyncEngine::BarLength bl;
        switch (barLengthIdx)
        {
            case 0: bl = PatternSyncEngine::BarLength::Four;   break;
            case 1: bl = PatternSyncEngine::BarLength::Eight;  break;
            case 2: bl = PatternSyncEngine::BarLength::Sixteen;break;
            case 3: bl = PatternSyncEngine::BarLength::ThirtyTwo;break;
            default: bl = PatternSyncEngine::BarLength::Four;  break;
        }
        syncEngine_.setBarLength (bl);
        regenerate();
    }
}

//==============================================================================
bool ChordGenAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    auto const& mainOut = layouts.getMainOutputChannelSet();
    return mainOut == juce::AudioChannelSet::stereo()
        || mainOut == juce::AudioChannelSet::disabled();
}

//==============================================================================
std::shared_ptr<ChordGenAudioProcessor::GeneratedData>
ChordGenAudioProcessor::getGeneratedData() const
{
    return lastGeneratedData;
}

void ChordGenAudioProcessor::regenerate()
{
    lastGeneratedData = generate (regenerateSeed);
}

void ChordGenAudioProcessor::regenerateWithNewSeed()
{
    regenerateSeed = makeNewSeed();
    lastGeneratedData = generate (regenerateSeed);
}

void ChordGenAudioProcessor::regenerateChordsWithNewSeed()
{
    regenerateSeed = makeNewSeed();

    auto newData = std::make_shared<GeneratedData>();

    // Keep the existing melody; only chords are regenerated.
    if (lastGeneratedData != nullptr)
        newData->melody = lastGeneratedData->melody;

    juce::Random rng (regenerateSeed);
    newData->chords = generateChords (rng);

    lastGeneratedData = std::move (newData);
}

void ChordGenAudioProcessor::regenerateMelodyWithNewSeed()
{
    regenerateSeed = makeNewSeed();

    auto newData = std::make_shared<GeneratedData>();

    // Keep the existing chords; only melody is regenerated.
    if (lastGeneratedData != nullptr)
        newData->chords = lastGeneratedData->chords;

    juce::Random rng (regenerateSeed);
    // Advance the RNG past chord generation so this melody is identical to
    // what a full regeneration with the same seed would produce (chords are
    // always generated first in generate()).
    (void) generateChords (rng);
    newData->melody = generateMelody (rng);

    lastGeneratedData = std::move (newData);
}

juce::uint32 ChordGenAudioProcessor::makeNewSeed()
{
    // Millisecond counter plus a monotonic increment: strictly increasing, so
    // rapid clicks always produce distinct seeds (the ms counter alone can
    // repeat within the same millisecond).
    return static_cast<juce::uint32> (juce::Time::getMillisecondCounter()) + seedCounter++;
}

void ChordGenAudioProcessor::parameterChanged (const juce::String& parameterID, float normalizedValue)
{
    if (parameterID == "use_host_bpm")
    {
        cachedUseHostBPM = static_cast<bool> (std::round (normalizedValue));
        syncEngine_.setUseHostBPM (cachedUseHostBPM);
    }
    else if (parameterID == "bpm")
    {
        syncEngine_.setBPM (getBPM());
    }
    else if (parameterID == "key_root")
    {
        cachedKeyRoot = static_cast<int> (std::round (normalizedValue * 11.f));
    }
    else if (parameterID == "scale_type")
    {
        cachedScaleType = static_cast<int> (std::round (normalizedValue * 2.f));
    }
    else if (parameterID == "bar_length")
    {
        cachedBarLength = static_cast<int> (std::round (normalizedValue * 3.f));
        int idx = juce::jlimit (0, 3, cachedBarLength);
        PatternSyncEngine::BarLength bl;
        switch (idx)
        {
            case 0: bl = PatternSyncEngine::BarLength::Four;   break;
            case 1: bl = PatternSyncEngine::BarLength::Eight;  break;
            case 2: bl = PatternSyncEngine::BarLength::Sixteen;break;
            case 3: bl = PatternSyncEngine::BarLength::ThirtyTwo;break;
            default: bl = PatternSyncEngine::BarLength::Four;  break;
        }
        syncEngine_.setBarLength (bl);
        syncEngine_.reset();
    }
    else if (parameterID == "chord_size")
    {
        cachedChordSize = static_cast<int> (std::round (normalizedValue * 2.f));
    }
    else if (parameterID == "chord_density")
    {
        cachedChordDensity = chordDensityParam->getValue();
    }
    else if (parameterID == "slice_position")
    {
        cachedSlicePosition = slicePositionParam->getValue();
    }
    else if (parameterID == "melody_density")
    {
        cachedMelodyDensity = melodyDensityParam->getValue();
    }
    else if (parameterID == "humanize")
    {
        cachedHumanize = humanizeParam->getValue();
    }
}

//==============================================================================
std::shared_ptr<ChordGenAudioProcessor::GeneratedData>
ChordGenAudioProcessor::generate (juce::uint32 seed)
{
    auto result = std::make_shared<GeneratedData>();

    // Deterministic seed based on root note and scale (or explicit seed).
    juce::Random rng (seed == 0
                      ? (cachedKeyRoot * 31 + cachedScaleType * 17 + 42)
                      : seed);

    // Chords are generated first, then melody from the same RNG — this order
    // is relied upon by regenerateMelodyWithNewSeed().
    result->chords = generateChords (rng);
    result->melody = generateMelody (rng);

    return result;
}

std::vector<ChordGenAudioProcessor::GeneratedData::ChordBlock>
ChordGenAudioProcessor::generateChords (juce::Random& rng)
{
    // Key root MIDI pitch: C4 (60) + root note offset.
    int rootMidi = 60 + cachedKeyRoot;
    auto scale   = MusicTheoryEngine::intToScaleType (cachedScaleType);

    // Sync the PatternSyncEngine with current parameters.
    syncEngine_.setBarLength (PatternSyncEngine::BarLength (cachedBarLength));
    syncEngine_.setBPM (syncEngine_.getEffectiveBPM());

    //----- Generate chords using ChordGenerator -----
    // Voicing: cachedChordSize is an index 0-2 → 3, 4 or 5 notes per chord.
    auto chordBlocks = ChordGenerator::generate (
        syncEngine_, rootMidi, scale, cachedChordDensity,
        3 + cachedChordSize, rng);

    std::vector<GeneratedData::ChordBlock> chords;
    chords.reserve (static_cast<std::size_t> (chordBlocks.size()));

    for (const auto& chordBlock : chordBlocks)
    {
        GeneratedData::ChordBlock db;
        db.barIndex = chordBlock.barIndex;
        std::copy (std::begin (chordBlock.pitches),
                   std::begin (chordBlock.pitches) + chordBlock.numNotes,
                   std::begin (db.pitches));
        std::fill (std::begin (db.pitches) + chordBlock.numNotes,
                   std::end (db.pitches), -1);
        db.numNotes = chordBlock.numNotes;
        db.slicesPerBar = chordBlock.slicesPerBar;
        db.slicePosition = cachedSlicePosition;
        chords.push_back (std::move (db));
    }

    return chords;
}

std::vector<ChordGenAudioProcessor::GeneratedData::MelodyNote>
ChordGenAudioProcessor::generateMelody (juce::Random& rng)
{
    // Key root MIDI pitch: C4 (60) + root note offset.
    int rootMidi = 60 + cachedKeyRoot;
    auto scale   = MusicTheoryEngine::intToScaleType (cachedScaleType);

    // Sync the PatternSyncEngine with current parameters.
    syncEngine_.setBarLength (PatternSyncEngine::BarLength (cachedBarLength));
    syncEngine_.setBPM (syncEngine_.getEffectiveBPM());

    //----- Generate melody using MelodyGenerator -----
    auto melodyNotes = MelodyGenerator::generate (
        syncEngine_, rootMidi, scale, cachedMelodyDensity, rng);

    std::vector<GeneratedData::MelodyNote> melody;
    melody.reserve (static_cast<std::size_t> (melodyNotes.size()));

    for (const auto& mNote : melodyNotes)
    {
        GeneratedData::MelodyNote dn;
        dn.pitch       = mNote.pitch;
        dn.startBeat   = mNote.startBeat;
        dn.duration    = mNote.duration;
        melody.push_back (std::move (dn));
    }

    return melody;
}

//==============================================================================
void ChordGenAudioProcessor::addGeneratedMidiToBuffer (
    const GeneratedData& data, juce::MidiBuffer& outputBuffer,
    int sampleRate, int /*blockSize*/) const
{
    // Get the effective BPM from the sync engine (may be host BPM).
    float bpm = syncEngine_.getEffectiveBPM();
    if (bpm <= 0.f) bpm = 120.f;

    // Calculate samples per quarter note.
    double samplesPerQuarter = static_cast<double> (sampleRate) * 60.0 / static_cast<double> (bpm);

    // Get humanize value for timing randomization.
    float humanize = cachedHumanize;

    int beatsPerBar = syncEngine_.getTimeSignatureNumerator();
    if (beatsPerBar <= 0) beatsPerBar = 4;

    // Process chord notes (Note On → Note Off pairs). Each bar's chord is
    // sliced into slicesPerBar rhythmic events; slice onsets derive from the
    // block's slicePosition phase. With 1 slice the chord sustains the whole
    // bar (matching the piano-roll display).
    for (const auto& chord : data.chords)
    {
        const int slices = chord.slicesPerBar > 0 ? chord.slicesPerBar : 1;
        const double durSamples = chord.sliceDurationBeats (beatsPerBar) * samplesPerQuarter;

        for (int k = 0; k < slices; ++k)
        {
            const double sliceStartSample = chord.sliceOnsetBeat (k, beatsPerBar) * samplesPerQuarter;

            for (int i = 0; i < chord.numNotes; ++i)
            {
                int pitch = chord.pitches[static_cast<size_t> (i)];
                if (pitch < 0 || pitch >= 128) continue;

                // Apply humanization: slight random offset to note-on time.
                int sampleOffset = 0;
                if (humanize > 0.f)
                {
                    double maxOffset = samplesPerQuarter * humanize * 0.5;
                    int maxInt = static_cast<int> (maxOffset);
                    juce::Random rng;
                    sampleOffset = rng.nextInt (juce::Range<int> (-maxInt, maxInt));
                }

                // Note On at the slice onset (plus humanize offset).
                int noteOnSample = static_cast<int> (sliceStartSample) + sampleOffset;
                outputBuffer.addEvent (juce::MidiMessage::noteOn (1, static_cast<unsigned char> (pitch),
                                                                 static_cast<unsigned char> (100)),
                                      noteOnSample);

                // Note Off one slice duration later.
                int noteOffSample = noteOnSample + static_cast<int> (durSamples);
                outputBuffer.addEvent (juce::MidiMessage::noteOff (1, static_cast<unsigned char> (pitch),
                                                                  static_cast<unsigned char> (100)),
                                       noteOffSample);
            }
        }
    }

    // Process melody notes (Note On → Note Off pairs).
    for (const auto& melodyNote : data.melody)
    {
        int pitch = melodyNote.pitch;
        if (pitch < 0 || pitch >= 128) continue;

        int startSample = static_cast<int> (melodyNote.startBeat * samplesPerQuarter);

        int sampleOffset = 0;
        if (humanize > 0.f)
        {
            double maxOffset = samplesPerQuarter * humanize * 0.5;
            int maxInt = static_cast<int> (maxOffset);
            juce::Random rng;
            sampleOffset = rng.nextInt (juce::Range<int> (-maxInt, maxInt));
        }

        int noteOnSample = startSample + sampleOffset;
        outputBuffer.addEvent (juce::MidiMessage::noteOn (1, static_cast<unsigned char> (pitch),
                                                         static_cast<unsigned char> (80)),
                                      noteOnSample);

        int noteOffSample = static_cast<int> ((melodyNote.startBeat + melodyNote.duration) * samplesPerQuarter)
                            + sampleOffset;
        outputBuffer.addEvent (juce::MidiMessage::noteOff (1, static_cast<unsigned char> (pitch),
                                                          static_cast<unsigned char> (80)),
                               noteOffSample);
    }
}

//==============================================================================
bool ChordGenAudioProcessor::exportMidiToFile (const juce::File& destination) const
{
    auto data = getGeneratedData();
    if (data == nullptr)
        return false;

    constexpr int ticksPerQuarterNote = 480;

    juce::MidiFile midiFile;
    midiFile.setTicksPerQuarterNote (ticksPerQuarterNote);

    float bpm = syncEngine_.getEffectiveBPM();
    if (bpm <= 0.f) bpm = 120.f;
    int microsecondsPerQuarterNote = static_cast<int> (std::round (60000000.0 / static_cast<double> (bpm)));

    int beatsPerBar = syncEngine_.getTimeSignatureNumerator();
    if (beatsPerBar <= 0) beatsPerBar = 4;

    //----- Track 1: chords (tempo + time-signature meta, one bar per block) -----
    juce::MidiMessageSequence chordTrack;
    chordTrack.addEvent (juce::MidiMessage::tempoMetaEvent (microsecondsPerQuarterNote), 0.0);
    chordTrack.addEvent (juce::MidiMessage::timeSignatureMetaEvent (beatsPerBar, 4), 0.0);

    for (const auto& chord : data->chords)
    {
        const int slices = chord.slicesPerBar > 0 ? chord.slicesPerBar : 1;
        const double durTicks = chord.sliceDurationBeats (beatsPerBar) * ticksPerQuarterNote;

        for (int k = 0; k < slices; ++k)
        {
            const double sliceStart = chord.sliceOnsetBeat (k, beatsPerBar) * ticksPerQuarterNote;

            for (int i = 0; i < chord.numNotes; ++i)
            {
                int pitch = chord.pitches[static_cast<size_t> (i)];
                if (pitch < 0 || pitch >= 128) continue;

                chordTrack.addEvent (juce::MidiMessage::noteOn (1, pitch, static_cast<unsigned char> (100)), sliceStart);
                chordTrack.addEvent (juce::MidiMessage::noteOff (1, pitch, static_cast<unsigned char> (64)), sliceStart + durTicks);
            }
        }
    }

    midiFile.addTrack (chordTrack);

    //----- Track 2: melody (positioned by beat) -----
    juce::MidiMessageSequence melodyTrack;

    for (const auto& note : data->melody)
    {
        if (note.pitch < 0 || note.pitch >= 128) continue;

        double startTick = note.startBeat * ticksPerQuarterNote;
        double endTick = (note.startBeat + note.duration) * ticksPerQuarterNote;

        melodyTrack.addEvent (juce::MidiMessage::noteOn (2, note.pitch, static_cast<unsigned char> (80)), startTick);
        melodyTrack.addEvent (juce::MidiMessage::noteOff (2, note.pitch, static_cast<unsigned char> (64)), endTick);
    }

    midiFile.addTrack (melodyTrack);

    juce::FileOutputStream out (destination);
    if (out.failedToOpen())
        return false;

    return midiFile.writeTo (out);
}
