/*
  ==============================================================================

    Main.cpp — Entry point for the ChordGen audio plugin.

    This file provides the createPluginFilter() function required by JUCE's
    plugin client wrappers (VST3, AU, Standalone, CLAP, etc.).

  ==============================================================================
*/

#include "PluginProcessor.h"

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ChordGenAudioProcessor();
}
