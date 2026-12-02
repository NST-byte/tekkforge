#include <juce_core/juce_core.h>

#include "dsp/TekkEngine.h"
#include "TestHelpers.h"

namespace tekk
{
    class EngineTests final : public juce::UnitTest
    {
    public:
        EngineTests() : juce::UnitTest ("TekkEngine", "TEKKFORGE") {}

        // Laesst ein Signal in wechselnden Blockgroessen durch die Engine laufen.
        static void runInBlocks (TekkEngine& engine, juce::AudioBuffer<float>& buf)
        {
            const int sizes[] = { 32, 2048, 100, 1, 512, 777 };
            int pos = 0, k = 0;
            while (pos < buf.getNumSamples())
            {
                const int n = juce::jmin (sizes[k++ % 6], buf.getNumSamples() - pos);
                juce::AudioBuffer<float> view (buf.getArrayOfWritePointers(), buf.getNumChannels(), pos, n);
                engine.process (view);
                pos += n;
            }
        }

        void runTest() override
        {
            for (double sr : { 44100.0, 48000.0, 96000.0 })
            {
                for (int os = 0; os < TekkEngine::numOsFactors; ++os)
                {
                    const juce::String tag = juce::String (sr, 0) + " Hz, OS-Index " + juce::String (os);

                    TekkEngine engine;
                    TekkEngine::Params p;
                    p.osIndex = os;
                    engine.setParams (p);
                    engine.prepare (sr, 2048, 2);
                    const int latency = engine.getLatencySamples (os);

                    beginTest ("Impuls kommt mit gemeldeter Latenz raus (" + tag + ")");
                    {
                        juce::AudioBuffer<float> buf (2, 8192);
                        buf.clear();
                        buf.setSample (0, 100, 1.0f);
                        buf.setSample (1, 100, 1.0f);
                        runInBlocks (engine, buf);

                        int peakPos = 0;
                        float peak = 0.0f;
                        for (int i = 0; i < buf.getNumSamples(); ++i)
                            if (std::abs (buf.getSample (0, i)) > peak) { peak = std::abs (buf.getSample (0, i)); peakPos = i; }

                        expectEquals (peakPos, 100 + latency);
                    }

                    beginTest ("Wet (leeres Rack) == latenzkomp. Dry, Mix nullt (" + tag + ")");
                    {
                        // Wet-Pfad (Mix 100 %) muss dem verzoegerten Dry (Mix 0 %) entsprechen,
                        // sonst gaebe es beim Mischen Kammfilter.
                        juce::AudioBuffer<float> wet (2, 16384), dry (2, 16384);
                        test::fillSine (wet, 1000.0, sr, 0.5f);
                        dry.makeCopyOf (wet);

                        TekkEngine e1, e2;
                        TekkEngine::Params pw; pw.osIndex = os; pw.mix = 1.0f;
                        TekkEngine::Params pd; pd.osIndex = os; pd.mix = 0.0f;
                        e1.setParams (pw); e1.prepare (sr, 2048, 2);
                        e2.setParams (pd); e2.prepare (sr, 2048, 2);
                        runInBlocks (e1, wet);
                        runInBlocks (e2, dry);

                        const int from = latency + 2000; // Filter eingeschwungen
                        const float diff = test::maxAbsDiff (wet, dry, from, 16384);
                        expectLessThan (diff, 0.5f * 0.01f, "Abweichung > -40 dB relativ zum Signal");
                    }

                    beginTest ("Bypass liefert exakt das verzoegerte Original (" + tag + ")");
                    {
                        TekkEngine e;
                        TekkEngine::Params pb; pb.osIndex = os; pb.bypass = true; pb.inputGainDb = 12.0f; pb.outputGainDb = -6.0f;
                        e.setParams (pb);
                        e.prepare (sr, 2048, 2);

                        juce::AudioBuffer<float> in (2, 4096), out (2, 4096);
                        test::fillSine (in, 220.0, sr, 0.7f);
                        out.makeCopyOf (in);
                        runInBlocks (e, out);

                        float diff = 0.0f;
                        for (int ch = 0; ch < 2; ++ch)
                            for (int i = latency; i < 4096; ++i)
                                diff = juce::jmax (diff, std::abs (out.getSample (ch, i) - in.getSample (ch, i - latency)));
                        expectLessThan (diff, 1.0e-6f);
                    }
                }
            }

            beginTest ("Gain: Input +6 dB / Output -6 dB heben sich auf (2x, Mix 100 %)");
            {
                const double sr = 48000.0;
                TekkEngine e, ref;
                TekkEngine::Params p; p.osIndex = 1; p.inputGainDb = 6.0f; p.outputGainDb = -6.0f;
                TekkEngine::Params pr; pr.osIndex = 1;
                e.setParams (p);   e.prepare (sr, 512, 2);
                ref.setParams (pr); ref.prepare (sr, 512, 2);

                juce::AudioBuffer<float> a (2, 8192), b (2, 8192);
                test::fillSine (a, 440.0, sr, 0.3f);
                b.makeCopyOf (a);
                runInBlocks (e, a);
                runInBlocks (ref, b);
                expectLessThan (test::maxAbsDiff (a, b, 1000, 8192), 1.0e-4f);
            }

            beginTest ("Oversampling-Wechsel waehrend Wiedergabe: keine Spruenge, landet auf neuer Latenz");
            {
                const double sr = 48000.0;
                TekkEngine e;
                TekkEngine::Params p; p.osIndex = 0;
                e.setParams (p);
                e.prepare (sr, 256, 1);

                juce::AudioBuffer<float> buf (1, 48000);
                test::fillSine (buf, 100.0, sr, 0.8f);

                int pos = 0;
                while (pos < buf.getNumSamples())
                {
                    if (pos >= 9600 && p.osIndex != 3) { p.osIndex = 3; e.setParams (p); }
                    const int n = juce::jmin (256, buf.getNumSamples() - pos);
                    juce::AudioBuffer<float> view (buf.getArrayOfWritePointers(), 1, pos, n);
                    e.process (view);
                    pos += n;
                }

                expectEquals (e.getActiveOsIndex(), 3);

                // 100-Hz-Sinus aendert sich pro Sample max. um 2*pi*100/48000*0.8 ~ 0.0105.
                // Fade (5 ms) darf das nur unwesentlich erhoehen -> kein Klick.
                float maxStep = 0.0f;
                for (int i = 1; i < buf.getNumSamples(); ++i)
                    maxStep = juce::jmax (maxStep, std::abs (buf.getSample (0, i) - buf.getSample (0, i - 1)));
                expectLessThan (maxStep, 0.02f);
            }

            beginTest ("Mono funktioniert");
            {
                TekkEngine e;
                TekkEngine::Params p; p.osIndex = 2;
                e.setParams (p);
                e.prepare (44100.0, 512, 1);
                juce::AudioBuffer<float> buf (1, 4096);
                test::fillSine (buf, 300.0, 44100.0, 0.5f);
                runInBlocks (e, buf);
                expectGreaterThan (test::maxAbs (buf, 2000, 4096), 0.45f);
            }
        }
    };

    static EngineTests engineTests;
}
