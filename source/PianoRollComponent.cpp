#include "PianoRollComponent.h"
#include "PluginProcessor.h"

// Static const colour definitions (JUCE Colour is not constexpr).
const juce::Colour PianoRollComponent::chordColour       { 0xFF4488FF };  // Blue fill
const juce::Colour PianoRollComponent::melodyColour      { 0xFF44CC88 };  // Green fill
const juce::Colour PianoRollComponent::chordOutlineColour{ 0xFF2266DD };  // Darker blue outline
const juce::Colour PianoRollComponent::melodyOutlineColour{ 0xFF22AA66 };  // Darker green outline
const juce::Colour PianoRollComponent::whiteKeyColour    { 0xFFF5F5F5 };
const juce::Colour PianoRollComponent::blackKeyColour    { 0xFF333333 };
const juce::Colour PianoRollComponent::gridColour        { 0xFFCCCCCC };
const juce::Colour PianoRollComponent::barlineColour     { 0xFF888888 };
const juce::Colour PianoRollComponent::bgColour          { 0xFF1E1E2E };
const juce::Colour PianoRollComponent::cursorColour      { 0xFFFF4444 };

//==============================================================================
void PianoRollComponent::paint (juce::Graphics& g)
{
    // Background.
    g.fillAll (bgColour);

    // Get the latest generated data.
    auto dataPtr = processor.getGeneratedData();

    // Draw labels on the left side (key, scale, bar length info).
    drawLabels (g);

    // Draw the piano roll grid and notes.
    drawGrid (g);

    // Draw chords and melody notes.
    if (dataPtr && !dataPtr->chords.empty())
    {
        for (const auto& chord : dataPtr->chords)
        {
            drawChord (g, chord);
        }
    }

    if (dataPtr && !dataPtr->melody.empty())
    {
        for (const auto& note : dataPtr->melody)
        {
            drawMelodyNote (g, note);
        }
    }

    // Draw playback cursor (always at bar 0, beat 0 for visualization).
    drawPlaybackCursor (g);
}

void PianoRollComponent::resized()
{
    // No child components — we do all drawing in paint().
    viewWidth  = getWidth();
    viewHeight = getHeight();
}

void PianoRollComponent::refreshDisplay ()
{
    // Force a repaint to pick up new data.
    repaint();
}

//==============================================================================
void PianoRollComponent::mouseDown (const juce::MouseEvent& event)
{
    // Start drag scrolling when clicking in the piano roll area (not labels).
    if (event.x > labelColumnWidth)
    {
        isDragging = true;
        lastMouseX = static_cast<float> (event.x);
    }
}

void PianoRollComponent::mouseDrag (const juce::MouseEvent& event)
{
    if (isDragging)
    {
        float deltaX = static_cast<float> (event.x) - lastMouseX;
        scrollOffset -= deltaX;  // Drag right → scroll left

        // Clamp scroll offset.
        int barLengthIdx = processor.getBarLengthIndex();
        int barLengths[] = { 4, 8, 16, 32 };
        int totalBars = barLengths[barLengthIdx];
        int totalWidth = totalBars * barWidthDefault;
        int maxScroll = std::max (0, totalWidth - viewWidth);
        scrollOffset = std::max (0.f, std::min (static_cast<float> (maxScroll), scrollOffset));

        lastMouseX = static_cast<float> (event.x);
        repaint();
    }
}

void PianoRollComponent::mouseUp (const juce::MouseEvent&)
{
    isDragging = false;
}

void PianoRollComponent::mouseWheelMove (const juce::MouseEvent&,
                                         const juce::MouseWheelDetails& wheel)
{
    // Scroll wheel zooms the pitch axis.
    float delta = wheel.deltaY;
    if (delta != 0.f)
    {
        pixelsPerOctave += static_cast<int> (delta * 12);
        // Clamp zoom range.
        pixelsPerOctave = std::max (16, std::min (96, pixelsPerOctave));
        repaint();
    }
}

bool PianoRollComponent::keyStateChanged (bool)
{
    // Arrow keys for horizontal scrolling.
    int barLengthIdx = processor.getBarLengthIndex();
    int barLengths[] = { 4, 8, 16, 32 };
    int totalBars = barLengths[barLengthIdx];
    int totalWidth = totalBars * barWidthDefault;
    int maxScroll = std::max (0, totalWidth - viewWidth);
    bool handled = false;

    // Check for left arrow key.
    if (keyPressed (juce::KeyPress (juce::KeyPress::leftKey)))
    {
        scrollOffset -= 20.f;
        scrollOffset = std::max (0.f, std::min (static_cast<float> (maxScroll), scrollOffset));
        repaint();
        handled = true;
    }
    // Check for right arrow key.
    else if (keyPressed (juce::KeyPress (juce::KeyPress::rightKey)))
    {
        scrollOffset += 20.f;
        scrollOffset = std::max (0.f, std::min (static_cast<float> (maxScroll), scrollOffset));
        repaint();
        handled = true;
    }

    return handled;
}

//==============================================================================
int PianoRollComponent::noteToY (int midiNote) const
{
    // Map MIDI note (0-127) to Y pixel coordinate.
    // C0 (MIDI 0) at the bottom (Y = viewHeight), B7 (MIDI 127) at the top (Y = 0).
    double pixelsPerNote = getPixelsPerNote();
    return static_cast<int> (viewHeight - (midiNote + 1) * pixelsPerNote);
}

double PianoRollComponent::getPixelsPerNote() const
{
    return static_cast<double> (pixelsPerOctave) / 12.0;
}

//==============================================================================
void PianoRollComponent::drawGrid (juce::Graphics& g)
{
    // Get parameters from processor for grid configuration.
    int barLengthIdx = processor.getBarLengthIndex();
    int barLengths[] = { 4, 8, 16, 32 };
    int totalBars = barLengths[barLengthIdx];
    int timeSigNum = processor.getSyncEngine().getTimeSignatureNumerator();

    // Calculate total width needed.
    int totalWidth = totalBars * barWidthDefault;

    // Ensure the view can display all bars (auto-scroll if needed).
    if (scrollOffset < 0.f) scrollOffset = 0.f;
    int maxScroll = std::max (0, totalWidth - viewWidth);
    if (scrollOffset > static_cast<float> (maxScroll))
        scrollOffset = static_cast<float> (maxScroll);

    //----- Draw white and black key bands -----
    double pixelsPerNote = getPixelsPerNote();

    for (int midi = 0; midi < totalMidiNotes; ++midi)
    {
        int octave = midi / 12;
        int semitone = midi % 12;
        int y = noteToY (midi);

        // Determine if this is a black key.
        bool isBlack = (semitone == 1 || semitone == 3 || semitone == 6
                     || semitone == 8 || semitone == 10);

        // Draw key band.
        g.setColour (isBlack ? blackKeyColour : whiteKeyColour);
        g.fillRect (0, y, static_cast<int> (labelColumnWidth),
                    static_cast<int> (pixelsPerNote) + 1);

        // Draw note label for every C (semitone 0).
        if (semitone == 0)
        {
            g.setColour (juce::Colours::grey);
            g.setFont (10.f);
            juce::String label = "C" + juce::String (octave);
            g.drawText (label, 2, y, static_cast<int> (labelColumnWidth) - 4,
                        static_cast<int> (pixelsPerNote),
                        juce::Justification::centredLeft, true);
        }
    }

    //----- Draw bar lines (thicker) and beat lines (thinner) -----
    // Bar lines.
    g.setColour (barlineColour);
    for (int bar = 0; bar <= totalBars; ++bar)
    {
        int x = bar * barWidthDefault - static_cast<int> (scrollOffset);

        if (x >= 0 && x <= viewWidth)
        {
            // Use Line<float> (JUCE 8 API).
            g.drawLine (juce::Line<float> { static_cast<float> (x), 60.f,
                                           static_cast<float> (x),
                                           static_cast<float> (viewHeight - 60.f) },
                       2.f);
        }
    }

    // Beat lines (thinner, within each bar).
    g.setColour (gridColour);
    for (int bar = 0; bar < totalBars; ++bar)
    {
        for (int beat = 1; beat < timeSigNum; ++beat)
        {
            double xDouble = (static_cast<double> (bar) * barWidthDefault)
                           + (static_cast<double> (beat) * (barWidthDefault / static_cast<double> (timeSigNum)))
                           - static_cast<double> (scrollOffset);
            int x = static_cast<int> (xDouble);

            if (x > 0 && x < viewWidth)
            {
                g.drawLine (juce::Line<float> { static_cast<float> (x), 60.f,
                                               static_cast<float> (x),
                                               static_cast<float> (viewHeight - 60.f) },
                           0.5f);
            }
        }
    }
}

void PianoRollComponent::drawChord (juce::Graphics& g,
                                    const ChordGenAudioProcessor::GeneratedData::ChordBlock& chord)
{
    // X position: start of the bar.
    int barX = chord.barIndex * barWidthDefault - static_cast<int> (scrollOffset);

    // Only draw if visible in viewport.
    if (barX + barWidthDefault < 0 || barX > viewWidth) return;

    // Draw each note in the chord as a horizontal bar. Sliced chords draw
    // one stack per slice, positioned by the slice onset fraction.
    double pixelsPerNote = getPixelsPerNote();

    const int slices = chord.slicesPerBar > 0 ? chord.slicesPerBar : 1;
    // Width of one sliced chord event (0.75 of a slice when sliced, so the
    // rhythmic gaps are visible); whole-bar width when slices == 1.
    const double eventWidthPx = slices >= 2
        ? (static_cast<double> (barWidthDefault) / static_cast<double> (slices)) * 0.75
        : static_cast<double> (barWidthDefault);

    for (int k = 0; k < slices; ++k)
    {
        const double sliceX = static_cast<double> (barX)
                            + chord.sliceOnsetFraction (k) * static_cast<double> (barWidthDefault);

        for (int i = 0; i < chord.numNotes; ++i)
        {
            int pitch = chord.pitches[static_cast<size_t> (i)];
            if (pitch < 0 || pitch >= totalMidiNotes) continue;

            int y = noteToY (pitch);
            int noteHeight = static_cast<int> (pixelsPerNote);

            // Chord note: a rectangle with rounded corners at the slice position.
            float radius = static_cast<float> (std::min (noteHeight, 10)) / 2.f;
            float chordX = static_cast<float> (sliceX) + 2.f;
            float chordW = std::max (static_cast<float> (eventWidthPx) - 4.f, 2.f);
            float chordH = static_cast<float> (std::max (noteHeight - 2, 3));
            float chordY = static_cast<float> (y + 1);

            // Draw outline first (slightly darker).
            g.setColour (chordOutlineColour);
            g.drawRoundedRectangle (chordX, chordY, chordW, chordH, radius, 1.5f);

            // Draw fill.
            g.setColour (chordColour);
            g.fillRoundedRectangle (chordX, chordY, chordW, chordH, radius);

            // Draw note number (MIDI) for small chords.
            if (chord.numNotes <= 3)
            {
                g.setColour (juce::Colours::white);
                g.setFont (8.f);
                juce::String pitchLabel = juce::String (pitch);
                g.drawText (pitchLabel, static_cast<int> (sliceX) + 4, y + 1, 30, noteHeight,
                           juce::Justification::centredLeft, true);
            }
        }
    }
}

void PianoRollComponent::drawMelodyNote (juce::Graphics& g,
                                         const ChordGenAudioProcessor::GeneratedData::MelodyNote& note)
{
    // Get parameters.
    int barLengthIdx = processor.getBarLengthIndex();
    int barLengths[] = { 4, 8, 16, 32 };
    int totalBars = barLengths[barLengthIdx];
    int timeSigNum = processor.getSyncEngine().getTimeSignatureNumerator();

    // Calculate total track length in beats.
    double totalBeats = static_cast<double> (totalBars) * timeSigNum;

    // Calculate total width of the track.
    double totalTrackWidth = static_cast<double> (totalBars) * barWidthDefault;

    // X position: map beat position to X coordinate.
    double noteX = (note.startBeat / totalBeats) * totalTrackWidth
                 - static_cast<double> (scrollOffset);

    // Only draw if visible.
    double noteEndX = noteX + (note.duration / totalBeats) * totalTrackWidth;
    if (noteEndX < 0.0 || noteX > static_cast<double> (viewWidth)) return;

    int y = noteToY (note.pitch);

    double pixelsPerNote = getPixelsPerNote();
    int noteHeight = static_cast<int> (pixelsPerNote);

    // Melody note: draw as a filled rectangle with rounded corners.
    float radius = static_cast<float> (std::min (noteHeight, 8)) / 2.f;
    float x = static_cast<float> (std::max (0, static_cast<int> (noteX)));
    float w = static_cast<float> (std::min (noteEndX, static_cast<double> (viewWidth))) - x;
    float h = static_cast<float> (std::max (noteHeight - 2, 3));
    float yPos = static_cast<float> (y + 1);

    // Draw outline first (slightly darker).
    g.setColour (melodyOutlineColour);
    g.drawRoundedRectangle (x, yPos, w, h, radius, 1.5f);

    // Draw fill.
    g.setColour (melodyColour);
    g.fillRoundedRectangle (x, yPos, w, h, radius);

    // Draw pitch label.
    g.setColour (juce::Colours::white);
    g.setFont (7.f);
    juce::String pitchLabel = juce::String (note.pitch);
    g.drawText (pitchLabel, static_cast<int> (x) + 2, static_cast<int> (yPos) + 1,
               static_cast<int> (std::max (w - 4.f, 10.f)), static_cast<int> (h),
               juce::Justification::centredLeft, true);
}

void PianoRollComponent::drawLabels (juce::Graphics& g)
{
    // Left-side label column (60 pixels wide).
    g.setColour (juce::Colours::white);
    g.setFont (11.f);

    int rootNoteIdx = processor.getKeyRootIndex();
    int scaleTypeIdx = processor.getScaleTypeIndex();
    int barLengthIdx = processor.getBarLengthIndex();
    int chordDensityInt = static_cast<int> (std::round (processor.getChordDensity() * 5.f + 3.f)) - 2;
    int melodyDensityInt = static_cast<int> (std::round (processor.getMelodyDensity() * 5.f + 1.f));
    float tempo = processor.getBPM();
    int timeSigNum = processor.getSyncEngine().getTimeSignatureNumerator();

    int barLengths[] = { 4, 8, 16, 32 };

    juce::StringArray labels;
    labels.add ("Key: " + ChordGenAudioProcessor::rootNoteNames[rootNoteIdx]);
    labels.add ("Scale: " + ChordGenAudioProcessor::scaleNames[scaleTypeIdx]);
    labels.add ("Bars: " + juce::String (barLengths[barLengthIdx]));
    labels.add ("Chord D: " + juce::String (chordDensityInt));
    labels.add ("Melo D: " + juce::String (melodyDensityInt));
    labels.add ("Tempo: " + juce::String ((int)tempo) + " BPM");
    labels.add ("Time: " + juce::String (timeSigNum) + "/4");

    double labelSpacing = (viewHeight - 60.0) / static_cast<double> (labels.size());

    for (int i = 0; i < labels.size(); ++i)
    {
        double y = 60.0 + i * labelSpacing + labelSpacing / 2.0;
        g.drawSingleLineText (labels[i], 4, static_cast<int> (y));
    }
}

void PianoRollComponent::drawPlaybackCursor (juce::Graphics& g)
{
    // Draw a red vertical line at the start of the first bar (beat 0).
    int cursorX = static_cast<int> (0 - scrollOffset);

    if (cursorX >= 0 && cursorX < viewWidth)
    {
        g.setColour (cursorColour);
        g.drawLine (juce::Line<float> { static_cast<float> (cursorX), 60.f,
                                       static_cast<float> (cursorX),
                                       static_cast<float> (viewHeight - 60.f) },
                   2.f);

        // Label.
        g.setColour (cursorColour);
        g.setFont (9.f);
        // UTF-8 escape: \xE2\x96\xB6 = U+25B6 (black right-pointing triangle).
        g.drawText (juce::String::fromUTF8 ("\xE2\x96\xB6"), cursorX - 8, 42, 16, 16,
                   juce::Justification::centred);
    }
}
