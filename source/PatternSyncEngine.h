#pragma once

#include <juce_core/juce_core.h>

//==============================================================================
/**
    PatternSyncEngine — Manages loop timing and bar-based pattern synchronization.
    
    Handles:
      - Loop length configuration (4, 8, 16, or 32 bars).
      - Quarter-note PPQ (Pulses Per Quarter Note) calculation.
      - Bar/wrap-around logic for MIDI generation locked to the bar loop.
      - BPM and transport position tracking.
*/
class PatternSyncEngine final
{
public:
    /** Loop length options (in bars). */
    enum class BarLength : int
    {
        Four   = 0,
        Eight  = 1,
        Sixteen= 2,
        ThirtyTwo = 3
    };

    /** Display names for bar length options. */
    static inline const juce::StringArray barLengthNames
    {
        "4 Bars", "8 Bars", "16 Bars", "32 Bars"
    };

    /**
        Convert bar length enum to actual bar count.
    */
    static int barCount (BarLength length) noexcept
    {
        static const int counts[] = { 4, 8, 16, 32 };
        return counts[static_cast<int> (length)];
    }

    /**
        Convert bar length index (0-3) to actual bar count.
    */
    static int barCountFromIndex (int index) noexcept
    {
        static const int counts[] = { 4, 8, 16, 32 };
        int clamped = juce::jlimit (0, 3, index);
        return counts[static_cast<size_t> (clamped)];
    }

    //==========================================================================
    PatternSyncEngine () noexcept = default;
    ~PatternSyncEngine () = default;
    PatternSyncEngine (const PatternSyncEngine&) = default;
    PatternSyncEngine& operator= (const PatternSyncEngine&) = default;

    /**
        Set the loop length in bars.
        @param length  BarLength enum (4, 8, 16, or 32 bars).
    */
    void setBarLength (BarLength length) noexcept { barLength_ = length; }

    /**
        Get the current loop length.
    */
    BarLength getBarLength() const noexcept { return barLength_; }

    /**
        Get the current loop length as an index (0-3).
    */
    int getBarLengthIndex() const noexcept
    {
        return static_cast<int> (barLength_);
    }

    /**
        Get the actual bar count for the current loop length.
    */
    int getBarCount() const noexcept { return barCount (barLength_); }

    /**
        Set the BPM (beats per minute).
        @param bpm  Tempo in beats per minute (typically quarter notes).
    */
    void setBPM (float bpm) noexcept { bpm_ = bpm; }

    /**
        Get the current BPM.
    */
    float getBPM() const noexcept { return bpm_; }

    /**
        Set whether to use host transport BPM.
        @param useHost  true to query host transport, false to use local BPM.
    */
    void setUseHostBPM (bool useHost) noexcept { useHostBPM_ = useHost; }

    /**
        Get whether host transport BPM is enabled.
    */
    bool getUseHostBPM() const noexcept { return useHostBPM_; }

    /**
        Get the effective BPM — returns host BPM if useHostBPM_ is true
        and a valid host position is available, otherwise returns local BPM.
    */
    float getEffectiveBPM() const noexcept { return bpm_; }

    /**
        Update the host BPM from a transport position query.
        Call this from processBlock when useHostBPM_ is true.
        @param hostBPM  BPM obtained from AudioPlayHead::getPosition().
    */
    void updateHostBPM (float hostBPM) noexcept
    {
        if (useHostBPM_ && hostBPM > 0.f)
        {
            bpm_ = hostBPM;
        }
    }

    /**
        Set the time signature numerator (denominator is fixed at 4).
        @param numerator  Beats per bar (typically 3-7).
    */
    void setTimeSignatureNumerator (int numerator) noexcept
    {
        timeSigNum_ = juce::jlimit (3, 7, numerator);
    }

    /**
        Get the time signature numerator.
    */
    int getTimeSignatureNumerator() const noexcept { return timeSigNum_; }

    /**
        Calculate the total number of quarter-note pulses (PPQ) in one loop.
        
        PPQ = barCount × timeSigNum (since denominator is 4, each beat = 1 quarter note).
    */
    int getTotalPPQ() const noexcept
    {
        return getBarCount() * timeSigNum_;
    }

    /**
        Calculate the PPQ position for a given bar and beat index.
        
        @param barIndex    Zero-based bar index within the loop.
        @param beatIndex   Zero-based beat index within the bar.
        @return Absolute PPQ position (0-based, from loop start).
    */
    int getPPQPosition (int barIndex, int beatIndex) const noexcept
    {
        return (barIndex * timeSigNum_) + beatIndex;
    }

    /**
        Wrap a PPQ position back into the current loop.
        This ensures MIDI generation stays locked to the bar loop.
        
        @param ppqPosition  Absolute PPQ position (may exceed loop bounds).
        @return Wrapped PPQ position within current loop.
    */
    int wrapPPQ (int ppqPosition) const noexcept
    {
        int totalPPQ = getTotalPPQ();
        if (totalPPQ <= 0) return 0;
        return ppqPosition % totalPPQ;
    }

    /**
        Convert a PPQ position back to bar and beat indices.
        
        @param ppqPosition  Absolute PPQ position within the loop.
        @param barIndex     Output: zero-based bar index.
        @param beatIndex    Output: zero-based beat index within bar.
    */
    void ppqToBarBeat (int ppqPosition, int& barIndex, int& beatIndex) const noexcept
    {
        barIndex  = ppqPosition / timeSigNum_;
        beatIndex = ppqPosition % timeSigNum_;
    }

    /**
        Calculate the sample offset for a given PPQ position at the current BPM and sample rate.
        
        @param ppqPosition  Absolute PPQ position.
        @param sampleRate   Current sample rate.
        @return Sample offset from loop start.
    */
    int ppqToSampleOffset (int ppqPosition, int sampleRate) const noexcept
    {
        // Time per quarter note in seconds = 60.0 / BPM
        // Samples per quarter note = sampleRate * 60.0 / BPM
        if (bpm_ <= 0.f) return 0;
        double samplesPerQuarter = static_cast<double> (sampleRate) * 60.0 / static_cast<double> (bpm_);
        return static_cast<int> (ppqPosition * samplesPerQuarter);
    }

    /**
        Calculate the sample duration for a given number of beats.
        
        @param beatCount  Number of beats (quarter notes).
        @param sampleRate Current sample rate.
        @return Duration in samples.
    */
    int beatToSampleOffset (int beatCount, int sampleRate) const noexcept
    {
        return ppqToSampleOffset (beatCount, sampleRate);
    }

    /**
        Get the duration of one bar in samples at current BPM and sample rate.
    */
    int barToSampleOffset (int sampleRate) const noexcept
    {
        return ppqToSampleOffset (timeSigNum_, sampleRate);
    }

    //----- Mutable state -----
    /** Current bar index within the loop (0 to barCount-1). */
    int currentBar{ 0 };

    /** Current beat index within the current bar (0 to timeSigNum-1). */
    int currentBeat{ 0 };

    /** Advance the internal beat counter by one beat. Wraps within the bar. */
    void advanceBeat() noexcept
    {
        ++currentBeat;
        if (currentBeat >= timeSigNum_)
        {
            currentBeat = 0;
            advanceBar();
        }
    }

    /** Advance the internal bar counter. Wraps at barCount. */
    void advanceBar() noexcept
    {
        ++currentBar;
        if (currentBar >= getBarCount())
        {
            currentBar = 0;
        }
    }

    /** Reset the loop position to the start. */
    void reset() noexcept
    {
        currentBar  = 0;
        currentBeat = 0;
    }

private:
    BarLength    barLength_  { BarLength::Four };
    float        bpm_        { 120.f };
    bool         useHostBPM_ { false };
    int          timeSigNum_ { 4 };
};
