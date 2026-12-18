#include "PluginEditor.h"
#include "PianoRollComponent.h"

//==============================================================================
ChordGenAudioEditor::ChordGenAudioEditor (ChordGenAudioProcessor& proc)
    : AudioProcessorEditor (&proc),
      audioProcessor (proc)
{
    // Initialize all UI controls.
    setupControls();

    // Add the piano roll component.
    pianoRoll = std::make_unique<PianoRollComponent> (audioProcessor);
    addAndMakeVisible (*pianoRoll);

    // Set initial sizes (min height keeps all left-panel controls visible;
    // grown for the chord-size selector, export-MIDI button and slice-position rows).
    setSize (950, 850);
    setResizeLimits (700, 800, 1600, 1200);
}

ChordGenAudioEditor::~ChordGenAudioEditor ()
{
}

//==============================================================================
void ChordGenAudioEditor::setupControls()
{
    //----- Key Root Label -----
    keyRootLabel = std::make_unique<juce::Label> ("keyRootLabel", "Key Root");
    keyRootLabel->setFont (juce::Font (juce::FontOptions (13.f)).boldened());
    keyRootLabel->setColour (juce::Label::textColourId, juce::Colours::lightgrey);
    keyRootLabel->setJustificationType (juce::Justification::topLeft);
    addAndMakeVisible (*keyRootLabel);

    //----- Key Root ComboBox -----
    keyRootComboBox.addItemList (ChordGenAudioProcessor::rootNoteNames, 1);
    keyRootComboBox.setEditableText (false);
    keyRootComboBox.setTextWhenNothingSelected ("Select Key");
    keyRootComboBox.setSelectedId (audioProcessor.getKeyRootIndex() + 1);
    keyRootComboBox.onChange = [this]
    {
        int idx = keyRootComboBox.getSelectedId() - 1;
        if (idx >= 0 && idx <= 11)
        {
            audioProcessor.setKeyRootValue (static_cast<float> (idx) / 11.f);
            onParameterChange();
        }
    };
    addAndMakeVisible (keyRootComboBox);

    //----- Scale Type Label -----
    scaleTypeLabel = std::make_unique<juce::Label> ("scaleTypeLabel", "Scale");
    scaleTypeLabel->setFont (juce::Font (juce::FontOptions (13.f)).boldened());
    scaleTypeLabel->setColour (juce::Label::textColourId, juce::Colours::lightgrey);
    scaleTypeLabel->setJustificationType (juce::Justification::topLeft);
    addAndMakeVisible (*scaleTypeLabel);

    //----- Scale Type ComboBox -----
    scaleTypeComboBox.addItemList (ChordGenAudioProcessor::scaleNames, 1);
    scaleTypeComboBox.setEditableText (false);
    scaleTypeComboBox.setTextWhenNothingSelected ("Select Scale");
    scaleTypeComboBox.setSelectedId (audioProcessor.getScaleTypeIndex() + 1);
    scaleTypeComboBox.onChange = [this]
    {
        int idx = scaleTypeComboBox.getSelectedId() - 1;
        if (idx >= 0 && idx <= 2)
        {
            audioProcessor.setScaleTypeValue (static_cast<float> (idx) / 2.f);
            onParameterChange();
        }
    };
    addAndMakeVisible (scaleTypeComboBox);

    //----- Bar Length Label -----
    barLengthLabel = std::make_unique<juce::Label> ("barLengthLabel", "Bar Length");
    barLengthLabel->setFont (juce::Font (juce::FontOptions (13.f)).boldened());
    barLengthLabel->setColour (juce::Label::textColourId, juce::Colours::lightgrey);
    barLengthLabel->setJustificationType (juce::Justification::topLeft);
    addAndMakeVisible (*barLengthLabel);

    //----- Bar Length ComboBox -----
    barLengthComboBox.addItemList (ChordGenAudioProcessor::barLengthNames, 1);
    barLengthComboBox.setEditableText (false);
    barLengthComboBox.setTextWhenNothingSelected ("Select Bar Length");
    barLengthComboBox.setSelectedId (audioProcessor.getBarLengthIndex() + 1);
    barLengthComboBox.onChange = [this]
    {
        int idx = barLengthComboBox.getSelectedId() - 1;
        if (idx >= 0 && idx <= 3)
        {
            audioProcessor.setBarLengthValue (static_cast<float> (idx) / 3.f);
            onParameterChange();
        }
    };
    addAndMakeVisible (barLengthComboBox);

    //----- Chord Size Label -----
    chordSizeLabel = std::make_unique<juce::Label> ("chordSizeLabel", "Chord Size");
    chordSizeLabel->setFont (juce::Font (juce::FontOptions (13.f)).boldened());
    chordSizeLabel->setColour (juce::Label::textColourId, juce::Colours::lightgrey);
    chordSizeLabel->setJustificationType (juce::Justification::topLeft);
    addAndMakeVisible (*chordSizeLabel);

    //----- Chord Size ComboBox (3/4/5 notes per chord) -----
    chordSizeComboBox.addItemList (ChordGenAudioProcessor::chordSizeNames, 1);
    chordSizeComboBox.setEditableText (false);
    chordSizeComboBox.setTextWhenNothingSelected ("Select Chord Size");
    chordSizeComboBox.setSelectedId (audioProcessor.getChordSizeIndex() + 1);
    chordSizeComboBox.onChange = [this]
    {
        int idx = chordSizeComboBox.getSelectedId() - 1;
        if (idx >= 0 && idx <= 2)
        {
            audioProcessor.setChordSizeValue (static_cast<float> (idx) / 2.f);
            onParameterChange();
        }
    };
    addAndMakeVisible (chordSizeComboBox);

    //----- BPM Label -----
    bpmLabel = std::make_unique<juce::Label> ("bpmLabel", "BPM");
    bpmLabel->setFont (juce::Font (juce::FontOptions (13.f)).boldened());
    bpmLabel->setColour (juce::Label::textColourId, juce::Colours::lightgrey);
    bpmLabel->setJustificationType (juce::Justification::topLeft);
    addAndMakeVisible (*bpmLabel);

    //----- BPM Slider (30-300) -----
    bpmSlider.setRange (30.0, 300.0, 1.0);
    bpmSlider.setValue (audioProcessor.getBPM());
    bpmSlider.setSliderStyle (juce::Slider::LinearBar);
    bpmSlider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 60, 20);
    bpmSlider.onValueChange = [this]
    {
        audioProcessor.setBPMValue (static_cast<float> (bpmSlider.getValue()));
        onParameterChange();
    };
    bpmSlider.setColour (juce::Slider::thumbColourId,
                         juce::Colour { 0xFF88AACC });
    addAndMakeVisible (bpmSlider);

    //----- Chord Slices Label -----
    chordDensityLabel = std::make_unique<juce::Label> ("chordDensityLabel", "Chord Slices");
    chordDensityLabel->setFont (juce::Font (juce::FontOptions (13.f)).boldened());
    chordDensityLabel->setColour (juce::Label::textColourId, juce::Colours::lightgrey);
    chordDensityLabel->setJustificationType (juce::Justification::topLeft);
    addAndMakeVisible (*chordDensityLabel);

    //----- Chord Slices Slider (0.0-1.0 → 1,2,3,4,6,8 slices/bar) -----
    chordDensitySlider.setRange (0.0, 1.0, 0.01);
    chordDensitySlider.setValue (audioProcessor.getChordDensity());
    chordDensitySlider.setSliderStyle (juce::Slider::LinearBar);
    chordDensitySlider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 60, 20);
    chordDensitySlider.onValueChange = [this]
    {
        audioProcessor.setChordDensityValue (static_cast<float> (chordDensitySlider.getValue()));
        onParameterChange();
    };
    chordDensitySlider.setColour (juce::Slider::thumbColourId,
                                   juce::Colour { 0xFFDD8844 });
    addAndMakeVisible (chordDensitySlider);

    //----- Slice Position Label -----
    slicePositionLabel = std::make_unique<juce::Label> ("slicePositionLabel", "Slice Position");
    slicePositionLabel->setFont (juce::Font (juce::FontOptions (13.f)).boldened());
    slicePositionLabel->setColour (juce::Label::textColourId, juce::Colours::lightgrey);
    slicePositionLabel->setJustificationType (juce::Justification::topLeft);
    addAndMakeVisible (*slicePositionLabel);

    //----- Slice Position Slider (0.0-1.0 phase within the bar) -----
    slicePositionSlider.setRange (0.0, 1.0, 0.01);
    slicePositionSlider.setValue (audioProcessor.getSlicePosition());
    slicePositionSlider.setSliderStyle (juce::Slider::LinearBar);
    slicePositionSlider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 60, 20);
    slicePositionSlider.onValueChange = [this]
    {
        audioProcessor.setSlicePositionValue (static_cast<float> (slicePositionSlider.getValue()));
        onParameterChange();
    };
    slicePositionSlider.setColour (juce::Slider::thumbColourId,
                                   juce::Colour { 0xFFCC66AA });
    addAndMakeVisible (slicePositionSlider);

    //----- Melody Density Label -----
    melodyDensityLabel = std::make_unique<juce::Label> ("melodyDensityLabel", "Melody Density");
    melodyDensityLabel->setFont (juce::Font (juce::FontOptions (13.f)).boldened());
    melodyDensityLabel->setColour (juce::Label::textColourId, juce::Colours::lightgrey);
    melodyDensityLabel->setJustificationType (juce::Justification::topLeft);
    addAndMakeVisible (*melodyDensityLabel);

    //----- Melody Density Slider (0.0-1.0) -----
    melodyDensitySlider.setRange (0.0, 1.0, 0.01);
    melodyDensitySlider.setValue (audioProcessor.getMelodyDensity());
    melodyDensitySlider.setSliderStyle (juce::Slider::LinearBar);
    melodyDensitySlider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 60, 20);
    melodyDensitySlider.onValueChange = [this]
    {
        audioProcessor.setMelodyDensityValue (static_cast<float> (melodyDensitySlider.getValue()));
        onParameterChange();
    };
    melodyDensitySlider.setColour (juce::Slider::thumbColourId,
                                    juce::Colour { 0xFF44CC88 });
    addAndMakeVisible (melodyDensitySlider);

    //----- Humanize Label -----
    humanizeLabel = std::make_unique<juce::Label> ("humanizeLabel", "Humanize");
    humanizeLabel->setFont (juce::Font (juce::FontOptions (13.f)).boldened());
    humanizeLabel->setColour (juce::Label::textColourId, juce::Colours::lightgrey);
    humanizeLabel->setJustificationType (juce::Justification::topLeft);
    addAndMakeVisible (*humanizeLabel);

    //----- Humanize Slider (0.0-1.0) -----
    humanizeSlider.setRange (0.0, 1.0, 0.01);
    humanizeSlider.setValue (audioProcessor.getHumanize());
    humanizeSlider.setSliderStyle (juce::Slider::LinearBar);
    humanizeSlider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 60, 20);
    humanizeSlider.onValueChange = [this]
    {
        audioProcessor.setHumanizeValue (static_cast<float> (humanizeSlider.getValue()));
        onParameterChange();
    };
    humanizeSlider.setColour (juce::Slider::thumbColourId,
                               juce::Colour { 0xFFAA88CC });
    addAndMakeVisible (humanizeSlider);

    //----- Host BPM Label -----
    hostBPMLabel = std::make_unique<juce::Label> ("hostBPMLabel", "Transport");
    hostBPMLabel->setFont (juce::Font (juce::FontOptions (13.f)).boldened());
    hostBPMLabel->setColour (juce::Label::textColourId, juce::Colours::lightgrey);
    hostBPMLabel->setJustificationType (juce::Justification::topLeft);
    addAndMakeVisible (*hostBPMLabel);

    //----- Host BPM Toggle -----
    // Use a ButtonAttachment so the toggle state is always synced with the APVTS parameter.
    hostBPMToggle.setButtonText ("Use Host BPM");
    hostBPMToggle.setToggleable (true);

    // Bind the toggle to the APVTS parameter so changes from the processor
    // (e.g. state restoration) are reflected in the UI.
    new juce::AudioProcessorValueTreeState::ButtonAttachment (
        *audioProcessor.getAPVTS(), "use_host_bpm", hostBPMToggle);

    // Also set the initial state explicitly.
    hostBPMToggle.setToggleState (audioProcessor.getUseHostBPM(), juce::dontSendNotification);

    // Click handler: toggling the button will update the parameter via the attachment.
    hostBPMToggle.onClick = [this]
    {
        bool enabled = hostBPMToggle.getToggleState();
        audioProcessor.setUseHostBPM (enabled);
        hostBPMToggle.setButtonText (enabled ? "Host BPM: ON" : "Host BPM: OFF");
        hostBPMToggle.setColour (juce::TextButton::buttonColourId,
                                enabled ? juce::Colour { 0xFF44AA66 } : juce::Colour { 0xFFAA4444 });
    };
    hostBPMToggle.setColour (juce::TextButton::buttonColourId,
                            juce::Colour { 0xFF44AA66 });
    hostBPMToggle.setColour (juce::TextButton::textColourOffId,
                            juce::Colours::white);
    addAndMakeVisible (hostBPMToggle);

    //----- Generate All Button -----
    generateButton.setButtonText ("Generate All");
    generateButton.setToggleable (false);
    generateButton.onClick = [this]
    {
        // Set a fresh time-based seed and regenerate directly.
        // Do NOT call onParameterChange() — it would overwrite with default seed.
        audioProcessor.regenerateWithNewSeed();
        if (pianoRoll)
        {
            pianoRoll->repaint();
        }
    };
    generateButton.setColour (juce::TextButton::buttonColourId,
                             juce::Colour { 0xFFCC8844 });
    generateButton.setColour (juce::TextButton::textColourOnId,
                             juce::Colours::white);
    addAndMakeVisible (generateButton);

    //----- Generate Chords Button -----
    generateChordsButton.setButtonText ("Generate Chords");
    generateChordsButton.setToggleable (false);
    generateChordsButton.onClick = [this]
    {
        // Regenerate only the chords; the current melody is kept.
        audioProcessor.regenerateChordsWithNewSeed();
        if (pianoRoll)
        {
            pianoRoll->repaint();
        }
    };
    // Blue — matches the chord colour in the piano roll.
    generateChordsButton.setColour (juce::TextButton::buttonColourId,
                                    juce::Colour { 0xFF4488FF });
    generateChordsButton.setColour (juce::TextButton::textColourOnId,
                                    juce::Colours::white);
    addAndMakeVisible (generateChordsButton);

    //----- Generate Melody Button -----
    generateMelodyButton.setButtonText ("Generate Melody");
    generateMelodyButton.setToggleable (false);
    generateMelodyButton.onClick = [this]
    {
        // Regenerate only the melody; the current chords are kept.
        audioProcessor.regenerateMelodyWithNewSeed();
        if (pianoRoll)
        {
            pianoRoll->repaint();
        }
    };
    // Green — matches the melody colour in the piano roll.
    generateMelodyButton.setColour (juce::TextButton::buttonColourId,
                                    juce::Colour { 0xFF44CC88 });
    generateMelodyButton.setColour (juce::TextButton::textColourOnId,
                                    juce::Colours::white);
    addAndMakeVisible (generateMelodyButton);

    //----- Export MIDI Button -----
    exportMidiButton.setButtonText ("Export MIDI");
    exportMidiButton.setToggleable (false);
    exportMidiButton.onClick = [this]
    {
        if (! exportMidiButton.isEnabled())
            return;  // a save dialog is already open

        // Clear any previous feedback while the dialog is open.
        exportMidiButton.setButtonText ("Export MIDI");
        exportMidiButton.setEnabled (false);

        auto flags = juce::FileBrowserComponent::saveMode
                   | juce::FileBrowserComponent::warnAboutOverwriting;

        auto* chooser = new juce::FileChooser ("Choose where to save the MIDI file",
                                              juce::File::getSpecialLocation (juce::File::userMusicDirectory),
                                              "*.mid");

        chooser->launchAsync (flags, [this, chooser] (const juce::FileChooser& fc)
        {
            auto file = fc.getResult();

            // Delete the chooser on the next message-loop turn: destroying it
            // synchronously inside its own callback would run code on a
            // deleted object.
            juce::MessageManager::callAsync ([chooser] { delete chooser; });

            exportMidiButton.setEnabled (true);
            exportMidiButton.setButtonText ("Export MIDI");

            if (file == juce::File())
                return;  // the user cancelled

            bool ok = audioProcessor.exportMidiToFile (file);
            exportMidiButton.setButtonText (ok ? "Exported!" : "Export failed");
        });
    };
    // Purple — distinct from the generate buttons.
    exportMidiButton.setColour (juce::TextButton::buttonColourId,
                                 juce::Colour { 0xFF8866CC });
    exportMidiButton.setColour (juce::TextButton::textColourOnId,
                                 juce::Colours::white);
    addAndMakeVisible (exportMidiButton);
}

void ChordGenAudioEditor::onParameterChange()
{
    // Trigger regeneration and refresh the piano roll.
    audioProcessor.regenerate();
    if (pianoRoll)
    {
        pianoRoll->repaint();
    }
}

//==============================================================================
void ChordGenAudioEditor::paint (juce::Graphics& g)
{
    // Dark background.
    g.fillAll (juce::Colour { 0xFF2A2A3A });

    // Title.
    g.setColour (juce::Colours::white);
    g.setFont (juce::Font (juce::FontOptions (18.f)).boldened());
    g.drawText ("Chord & Melody MIDI Generator", 10, 5, 880, 25,
                juce::Justification::centred);

    // Separator line.
    g.setColour (juce::Colours::grey);
    g.drawLine (juce::Line<float> { 0.f, 35.f, 950.f, 35.f }, 1.f);
}

void ChordGenAudioEditor::resized()
{
    // Left panel: controls.
    int controlY = 40;  // below title + separator
    int controlX = 10;
    int controlW = leftPanelWidth - 20;
    int labelW = 120;

    // Layout each control vertically.
    auto makeRect = [controlX, controlW] (int y, int h)
    {
        return juce::Rectangle<int> (controlX, y, controlW, h);
    };
    auto makeLabelRect = [controlX, labelW] (int y, int h)
    {
        return juce::Rectangle<int> (controlX, y, labelW, h);
    };

    int y = controlY;

    // Label + control pairs.
    keyRootLabel->setBounds (makeLabelRect (y, labelHeight));
    y += labelHeight + gapBetweenControls;
    keyRootComboBox.setBounds (makeRect (y, controlHeight));
    y += controlHeight + gapBetweenControls;

    scaleTypeLabel->setBounds (makeLabelRect (y, labelHeight));
    y += labelHeight + gapBetweenControls;
    scaleTypeComboBox.setBounds (makeRect (y, controlHeight));
    y += controlHeight + gapBetweenControls;

    barLengthLabel->setBounds (makeLabelRect (y, labelHeight));
    y += labelHeight + gapBetweenControls;
    barLengthComboBox.setBounds (makeRect (y, controlHeight));
    y += controlHeight + gapBetweenControls;

    chordSizeLabel->setBounds (makeLabelRect (y, labelHeight));
    y += labelHeight + gapBetweenControls;
    chordSizeComboBox.setBounds (makeRect (y, controlHeight));
    y += controlHeight + gapBetweenControls;

    bpmLabel->setBounds (makeLabelRect (y, labelHeight));
    y += labelHeight + gapBetweenControls;
    bpmSlider.setBounds (makeRect (y, controlHeight));
    y += controlHeight + gapBetweenControls;

    chordDensityLabel->setBounds (makeLabelRect (y, labelHeight));
    y += labelHeight + gapBetweenControls;
    chordDensitySlider.setBounds (makeRect (y, controlHeight));
    y += controlHeight + gapBetweenControls;

    slicePositionLabel->setBounds (makeLabelRect (y, labelHeight));
    y += labelHeight + gapBetweenControls;
    slicePositionSlider.setBounds (makeRect (y, controlHeight));
    y += controlHeight + gapBetweenControls;

    melodyDensityLabel->setBounds (makeLabelRect (y, labelHeight));
    y += labelHeight + gapBetweenControls;
    melodyDensitySlider.setBounds (makeRect (y, controlHeight));
    y += controlHeight + gapBetweenControls;

    humanizeLabel->setBounds (makeLabelRect (y, labelHeight));
    y += labelHeight + gapBetweenControls;
    humanizeSlider.setBounds (makeRect (y, controlHeight));
    y += controlHeight + gapBetweenControls;

    // Host BPM label + toggle row.
    hostBPMLabel->setBounds (makeLabelRect (y, labelHeight));
    y += labelHeight + gapBetweenControls;
    hostBPMToggle.setBounds (makeRect (y, 28));
    y += 28 + 8;

    // Generate buttons (full width of left panel).
    generateButton.setBounds (makeRect (y, 32));
    y += 32 + gapBetweenControls;
    generateChordsButton.setBounds (makeRect (y, 28));
    y += 28 + gapBetweenControls;
    generateMelodyButton.setBounds (makeRect (y, 28));
    y += 28 + gapBetweenControls;
    exportMidiButton.setBounds (makeRect (y, 28));
    y += 28 + gapBetweenControls;

    // Piano roll: right side, taking remaining space.
    if (pianoRoll)
    {
        int pianoRollX = leftPanelWidth + 5;
        int pianoRollW = getWidth() - leftPanelWidth - 15;
        int pianoRollH = getHeight() - 40;
        pianoRoll->setBounds (pianoRollX, 35, pianoRollW, pianoRollH);
    }
}