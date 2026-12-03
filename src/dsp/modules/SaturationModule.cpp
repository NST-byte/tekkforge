#include "dsp/modules/SaturationModule.h"

namespace tekk
{
    shape::Type SaturationModule::shapeFor (int type) noexcept
    {
        switch (type)
        {
            case tube:       return shape::Type::tubeAsym;
            case transistor: return shape::Type::cubic;
            case tape:
            default:         return shape::Type::tanhSoft;
        }
    }

    void SaturationModule::setType (int type) noexcept
    {
        core.setKind ({ false, shapeFor (juce::jlimit (0, numTypes - 1, type)) });
    }

    void SaturationModule::setDriveDb (float db) noexcept
    {
        drive.setTargetValue (juce::Decibels::decibelsToGain (juce::jlimit (0.0f, maxDriveDb, db)));
    }

    void SaturationModule::setTone (float t) noexcept
    {
        tone.setTiltDb (juce::jlimit (-1.0f, 1.0f, t) * toneRangeDb);
    }

    void SaturationModule::setMix (float m) noexcept { mixer.setMix (m); }

    void SaturationModule::snapParameters() noexcept
    {
        drive.setCurrentAndTargetValue (drive.getTargetValue());
        tone.snap();
        mixer.snap();
    }

    void SaturationModule::prepareModule (int maxBlockSize, int numChannels)
    {
        mixer.prepare (maxBlockSize, numChannels);
    }

    void SaturationModule::sampleRateChanged (double sr) noexcept
    {
        core.setSampleRate (sr);
        tone.setSampleRate (sr, 1000.0);
        dc.setSampleRate (sr);
        mixer.setSampleRate (sr);
        drive.reset (sr, 0.02);
    }

    void SaturationModule::resetModule() noexcept
    {
        core.reset();
        tone.reset();
        dc.reset();
        mixer.reset();
    }

    void SaturationModule::processBlock (juce::dsp::AudioBlock<float>& block) noexcept
    {
        const int numCh = juce::jmin (static_cast<int> (block.getNumChannels()), maxDspChannels);
        const int n = static_cast<int> (block.getNumSamples());

        mixer.storeDry (block);

        for (int i = 0; i < n; ++i)
        {
            const double g = drive.getNextValue();
            core.advance();
            tone.advance();

            for (int ch = 0; ch < numCh; ++ch)
            {
                float* d = block.getChannelPointer (static_cast<size_t> (ch));
                float y = static_cast<float> (core.process (ch, d[i], g, 0.0));
                y = dc.process (ch, y);
                d[i] = tone.process (ch, y);
            }
        }

        mixer.applyMix (block);
    }
}
