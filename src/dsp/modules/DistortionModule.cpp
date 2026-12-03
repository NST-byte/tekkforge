#include "dsp/modules/DistortionModule.h"

namespace tekk
{
    DistortionCore::Kind DistortionModule::kindFor (int type) noexcept
    {
        switch (type)
        {
            case hardClip:   return { false, shape::Type::hardClip };
            case overdrive:  return { false, shape::Type::asymCubic };
            case foldback:   return { false, shape::Type::triangleFold };
            case wavefolder: return { false, shape::Type::sineFold };
            case rectify:    return { false, shape::Type::rectify };
            case bitcrush:   return { true,  shape::Type::tanhSoft };
            case softClip:
            default:         return { false, shape::Type::tanhSoft };
        }
    }

    double DistortionModule::crushBitsFor (float driveDb) noexcept
    {
        const double t = juce::jlimit (0.0, 1.0, static_cast<double> (driveDb) / maxDriveDb);
        return 16.0 - 13.0 * t;
    }

    double DistortionModule::crushRateFor (float driveDb) noexcept
    {
        const double t = juce::jlimit (0.0, 1.0, static_cast<double> (driveDb) / maxDriveDb);
        return 44100.0 * std::pow (0.04, t);
    }

    void DistortionModule::setType (int type) noexcept
    {
        core.setKind (kindFor (juce::jlimit (0, numTypes - 1, type)));
    }

    void DistortionModule::setDriveDb (float db) noexcept
    {
        driveDbTarget = juce::jlimit (0.0f, maxDriveDb, db);
        drive.setTargetValue (juce::Decibels::decibelsToGain (driveDbTarget));
        core.setCrush (crushBitsFor (driveDbTarget), crushRateFor (driveDbTarget));
    }

    void DistortionModule::setBias (float b) noexcept
    {
        bias.setTargetValue (juce::jlimit (-1.0f, 1.0f, b) * maxBias);
    }

    void DistortionModule::setPreTiltDb (float db) noexcept
    {
        preTilt.setTiltDb (juce::jlimit (-tiltRangeDb, tiltRangeDb, db));
    }

    void DistortionModule::setPostToneDb (float db) noexcept
    {
        postTone.setTiltDb (juce::jlimit (-tiltRangeDb, tiltRangeDb, db));
    }

    void DistortionModule::setMix (float m) noexcept { mixer.setMix (m); }

    void DistortionModule::snapParameters() noexcept
    {
        drive.setCurrentAndTargetValue (drive.getTargetValue());
        bias.setCurrentAndTargetValue (bias.getTargetValue());
        preTilt.snap();
        postTone.snap();
        mixer.snap();
    }

    void DistortionModule::prepareModule (int maxBlockSize, int numChannels)
    {
        mixer.prepare (maxBlockSize, numChannels);
    }

    void DistortionModule::sampleRateChanged (double sr) noexcept
    {
        core.setSampleRate (sr);
        core.setCrush (crushBitsFor (driveDbTarget), crushRateFor (driveDbTarget));
        preTilt.setSampleRate (sr, 1000.0);
        postTone.setSampleRate (sr, 1000.0);
        dc.setSampleRate (sr);
        mixer.setSampleRate (sr);
        drive.reset (sr, 0.02);
        bias.reset (sr, 0.02);
    }

    void DistortionModule::resetModule() noexcept
    {
        core.reset();
        preTilt.reset();
        postTone.reset();
        dc.reset();
        mixer.reset();
    }

    void DistortionModule::processBlock (juce::dsp::AudioBlock<float>& block) noexcept
    {
        const int numCh = juce::jmin (static_cast<int> (block.getNumChannels()), maxDspChannels);
        const int n = static_cast<int> (block.getNumSamples());

        mixer.storeDry (block);

        for (int i = 0; i < n; ++i)
        {
            const double g = drive.getNextValue();
            const double b = bias.getNextValue();
            core.advance();
            preTilt.advance();
            postTone.advance();

            for (int ch = 0; ch < numCh; ++ch)
            {
                float* d = block.getChannelPointer (static_cast<size_t> (ch));
                const float x = preTilt.process (ch, d[i]);
                float y = static_cast<float> (core.process (ch, x, g, b));
                y = dc.process (ch, y);
                d[i] = postTone.process (ch, y);
            }
        }

        mixer.applyMix (block);
    }
}
