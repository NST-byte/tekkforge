#include <juce_core/juce_core.h>
#include <juce_dsp/juce_dsp.h>

#include "dsp/TekkEngine.h"
#include "TestHelpers.h"

namespace tekk
{
    class ModuleTests final : public juce::UnitTest
    {
    public:
        ModuleTests() : juce::UnitTest ("Module", "TEKKFORGE") {}

        static void disableAll (TekkEngine& e)
        {
            e.getSaturation().setEnabled (false);
            e.getDistortionA().setEnabled (false);
            e.getDistortionB().setEnabled (false);
            e.getClipper().setEnabled (false);
        }

        static void runBlocks (TekkEngine& e, juce::AudioBuffer<float>& buf, int blockSize = 256)
        {
            for (int pos = 0; pos < buf.getNumSamples(); pos += blockSize)
            {
                const int n = juce::jmin (blockSize, buf.getNumSamples() - pos);
                juce::AudioBuffer<float> view (buf.getArrayOfWritePointers(), buf.getNumChannels(), pos, n);
                e.process (view);
            }
        }

        // Anteil der Energie ausserhalb der Harmonischen von f0 (= Aliasing), in dB relativ zur Gesamtenergie.
        static double aliasingDb (const juce::AudioBuffer<float>& buf, int start, double f0, double sr, double maxHz)
        {
            constexpr int order = 15;
            constexpr int n = 1 << order;
            juce::dsp::FFT fft (order);
            std::vector<float> data (2 * n, 0.0f);

            for (int i = 0; i < n; ++i)
            {
                // Blackman-Harris
                const double a = 2.0 * std::numbers::pi * i / (n - 1);
                const double w = 0.35875 - 0.48829 * std::cos (a) + 0.14128 * std::cos (2 * a) - 0.01168 * std::cos (3 * a);
                data[static_cast<size_t> (i)] = static_cast<float> (buf.getSample (0, start + i) * w);
            }

            fft.performFrequencyOnlyForwardTransform (data.data());

            double total = 0.0, alias = 0.0;
            const double binHz = sr / n;
            for (int k = 2; k < n / 2; ++k)
            {
                const double e = static_cast<double> (data[static_cast<size_t> (k)]) * data[static_cast<size_t> (k)];
                total += e;

                const double freq = k * binHz;
                const double harmonic = std::round (freq / f0);
                const bool nearHarmonic = harmonic >= 1.0 && std::abs (freq - harmonic * f0) < 6.0 * binHz;
                if (! nearHarmonic && freq <= maxHz)
                    alias += e;
            }
            return 10.0 * std::log10 (alias / total + 1.0e-30);
        }

        double measureHardClipAliasing (int osIndex, double maxHz = 18000.0)
        {
            const double sr = 44100.0;
            const double f0 = 2500.0 * 0 + (std::round (2500.0 / (sr / 32768.0))) * (sr / 32768.0); // bin-zentriert

            TekkEngine e;
            TekkEngine::Params p; p.osIndex = osIndex;
            e.setParams (p);
            disableAll (e);
            auto& d = e.getDistortionA();
            d.setEnabled (true);
            d.setType (DistortionModule::hardClip);
            d.setDriveDb (24.0f);
            e.prepare (sr, 512, 1);
            d.snapParameters();

            juce::AudioBuffer<float> buf (1, 8192 + 32768);
            test::fillSine (buf, f0, sr, 0.5f);
            runBlocks (e, buf);
            return aliasingDb (buf, 8192, f0, sr, maxHz);
        }

        void runTest() override
        {
            beginTest ("Aliasing Hard Clip (+24 dB Drive, 2,5 kHz): sinkt mit Oversampling, ab 4x unter -60 dB");
            {
                std::array<double, 4> a {};
                for (int os = 0; os < 4; ++os)
                {
                    a[static_cast<size_t> (os)] = measureHardClipAliasing (os);
                    logMessage ("  OS-Index " + juce::String (os) + ": Aliasing bis 18 kHz " + juce::String (a[static_cast<size_t> (os)], 1)
                                + " dB, bis 22 kHz " + juce::String (measureHardClipAliasing (os, 22050.0), 1) + " dB");
                }
                expectLessThan (a[1], a[0]);
                expectLessThan (a[2], a[1]);
                expectLessThan (a[2], -60.0);
                expectLessThan (a[3], -60.0);
            }

            beginTest ("Clipper: Ausgang bleibt bei jedem Oversampling unter Ceiling");
            for (int os = 0; os < 4; ++os)
            {
                const double sr = 48000.0;
                TekkEngine e;
                TekkEngine::Params p; p.osIndex = os; p.inputGainDb = 18.0f;
                e.setParams (p);
                disableAll (e);
                auto& c = e.getClipper();
                c.setEnabled (true);
                c.setCeilingDb (-3.0f);
                c.setSoftness (0.0f);
                c.setMix (1.0f);
                e.prepare (sr, 512, 2);
                c.snapParameters();

                juce::AudioBuffer<float> buf (2, 48000);
                juce::Random rng (42);
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < buf.getNumSamples(); ++i)
                        buf.setSample (ch, i, static_cast<float> (0.6 * std::sin (i * 0.013) + 0.4 * (rng.nextFloat() * 2.0f - 1.0f)));

                runBlocks (e, buf);
                const float ceiling = juce::Decibels::decibelsToGain (-3.0f);
                expectLessOrEqual (test::maxAbs (buf, 0, buf.getNumSamples()), ceiling + 1.0e-6f,
                                   "OS-Index " + juce::String (os));
                expectGreaterThan (c.fetchMaxOverDb(), 10.0f);
            }

            beginTest ("Saturation Mix 0 %: nur um ein halbes Sample verzoegertes Original");
            {
                TekkEngine e;
                TekkEngine::Params p; p.osIndex = 0;
                e.setParams (p);
                disableAll (e);
                auto& s = e.getSaturation();
                s.setEnabled (true);
                s.setDriveDb (24.0f);
                s.setMix (0.0f);
                e.prepare (44100.0, 512, 1);
                s.snapParameters();

                juce::AudioBuffer<float> in (1, 4096), out (1, 4096);
                test::fillSine (in, 200.0, 44100.0, 0.8f);
                out.makeCopyOf (in);
                runBlocks (e, out);

                float err = 0.0f;
                for (int i = 1; i < 4096; ++i)
                    err = juce::jmax (err, std::abs (out.getSample (0, i) - 0.5f * (in.getSample (0, i) + in.getSample (0, i - 1))));
                expectLessThan (err, 1.0e-5f);
            }

            beginTest ("Distortion: Typwechsel waehrend Wiedergabe ohne Klick");
            {
                const double sr = 48000.0;
                TekkEngine e;
                TekkEngine::Params p; p.osIndex = 1;
                e.setParams (p);
                disableAll (e);
                auto& d = e.getDistortionA();
                d.setEnabled (true);
                d.setType (DistortionModule::softClip);
                d.setDriveDb (0.0f);
                e.prepare (sr, 256, 1);
                d.snapParameters();

                juce::AudioBuffer<float> buf (1, 48000);
                test::fillSine (buf, 80.0, sr, 0.6f);

                int pos = 0, t = 0;
                while (pos < buf.getNumSamples())
                {
                    if (pos > 0 && pos % 4096 == 0)
                        d.setType ((++t) % DistortionModule::numTypes == DistortionModule::bitcrush ? DistortionModule::hardClip
                                                                                                   : t % DistortionModule::numTypes);
                    const int n = juce::jmin (256, buf.getNumSamples() - pos);
                    juce::AudioBuffer<float> view (buf.getArrayOfWritePointers(), 1, pos, n);
                    e.process (view);
                    pos += n;
                }

                // Bei Drive 0 dB aendert sich ein 80-Hz-Sinus mit 0.6 um max ~0.006 pro Sample.
                // Ein harter Kennlinienwechsel ohne Crossfade wuerde bei Rectify/Wavefolder um >0.3 springen.
                float maxStep = 0.0f;
                for (int i = 1000; i < buf.getNumSamples(); ++i)
                    maxStep = juce::jmax (maxStep, std::abs (buf.getSample (0, i) - buf.getSample (0, i - 1)));
                expectLessThan (maxStep, 0.05f);
            }

            beginTest ("Bitcrush bei Drive 0 dB ist praktisch transparent");
            {
                TekkEngine e;
                TekkEngine::Params p; p.osIndex = 0;
                e.setParams (p);
                disableAll (e);
                auto& d = e.getDistortionB();
                d.setEnabled (true);
                d.setType (DistortionModule::bitcrush);
                d.setDriveDb (0.0f);
                e.prepare (44100.0, 512, 1);
                d.snapParameters();

                juce::AudioBuffer<float> in (1, 8192), out (1, 8192);
                test::fillSine (in, 100.0, 44100.0, 0.5f);
                out.makeCopyOf (in);
                runBlocks (e, out);

                // DC-Blocker (10 Hz) dreht bei 100 Hz minimal die Phase -> kleine Toleranz
                expectLessThan (test::maxAbsDiff (in, out, 4000, 8192), 0.06f);
            }

            beginTest ("Alle Module an, extreme Werte: kein NaN/Inf, Ausgang begrenzt");
            {
                TekkEngine e;
                TekkEngine::Params p; p.osIndex = 2; p.inputGainDb = 24.0f;
                e.setParams (p);
                auto& s = e.getSaturation(); s.setEnabled (true); s.setDriveDb (24.0f); s.setType (SaturationModule::tube);
                auto& a = e.getDistortionA(); a.setEnabled (true); a.setType (DistortionModule::foldback); a.setDriveDb (36.0f); a.setBias (1.0f); a.setPreTiltDb (12.0f); a.setPostToneDb (12.0f);
                auto& b = e.getDistortionB(); b.setEnabled (true); b.setType (DistortionModule::wavefolder); b.setDriveDb (36.0f); b.setBias (-1.0f);
                auto& c = e.getClipper(); c.setEnabled (true); c.setCeilingDb (0.0f); c.setSoftness (0.5f);
                e.prepare (96000.0, 2048, 2);

                juce::AudioBuffer<float> buf (2, 96000);
                test::fillSine (buf, 55.0, 96000.0, 1.0f);
                runBlocks (e, buf, 2048);

                bool finite = true;
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < buf.getNumSamples(); ++i)
                        finite = finite && std::isfinite (buf.getSample (ch, i));
                expect (finite);
                expectLessOrEqual (test::maxAbs (buf, 0, buf.getNumSamples()), 1.0f + 1.0e-6f);
            }
        }
    };

    static ModuleTests moduleTests;
}
