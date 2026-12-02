#include <juce_core/juce_core.h>

#include "dsp/FxRack.h"
#include "TestHelpers.h"

namespace tekk
{
    namespace
    {
        // Testmodul: multipliziert mit festem Faktor
        class GainModule final : public FxModule
        {
        public:
            explicit GainModule (float g) : gain (g) {}
            const char* getId() const noexcept override { return "gain"; }
            const char* getName() const noexcept override { return "Gain"; }

        protected:
            void prepareModule (int, int) override {}
            void sampleRateChanged (double) noexcept override {}
            void resetModule() noexcept override {}
            void processBlock (juce::dsp::AudioBlock<float>& block) noexcept override { block.multiplyBy (gain); }

        private:
            float gain;
        };

        // Testmodul: addiert festen Offset (Reihenfolge wird damit messbar)
        class OffsetModule final : public FxModule
        {
        public:
            explicit OffsetModule (float o) : offset (o) {}
            const char* getId() const noexcept override { return "offset"; }
            const char* getName() const noexcept override { return "Offset"; }

        protected:
            void prepareModule (int, int) override {}
            void sampleRateChanged (double) noexcept override {}
            void resetModule() noexcept override {}
            void processBlock (juce::dsp::AudioBlock<float>& block) noexcept override { block.add (offset); }

        private:
            float offset;
        };
    }

    class FxRackTests final : public juce::UnitTest
    {
    public:
        FxRackTests() : juce::UnitTest ("FxRack", "TEKKFORGE") {}

        void runTest() override
        {
            GainModule gain (2.0f);
            OffsetModule offset (1.0f);

            FxRack rack;
            expectEquals (rack.addModule (gain), 0);
            expectEquals (rack.addModule (offset), 1);

            rack.prepare (256, 1);
            rack.setSampleRate (48000.0);
            gain.setEnabled (true);
            offset.setEnabled (true);
            rack.reset();

            auto run = [&rack] (float input)
            {
                juce::AudioBuffer<float> buf (1, 64);
                for (int i = 0; i < 64; ++i) buf.setSample (0, i, input);
                juce::dsp::AudioBlock<float> block (buf);
                rack.process (block);
                return buf.getSample (0, 63);
            };

            beginTest ("Reihenfolge Gain -> Offset");
            expectWithinAbsoluteError (run (1.0f), 3.0f, 1.0e-6f);

            beginTest ("Reihenfolge Offset -> Gain");
            expect (rack.setOrder ({ 1, 0, 0, 0, 0, 0, 0, 0 }));
            expectWithinAbsoluteError (run (1.0f), 4.0f, 1.0e-6f);

            beginTest ("Ungueltige Reihenfolge wird abgelehnt");
            expect (! rack.setOrder ({ 1, 1, 0, 0, 0, 0, 0, 0 }));
            expectEquals (rack.getOrder()[0], 1);

            beginTest ("Ausschalten blendet weich aus statt zu springen");
            {
                rack.setOrder ({ 0, 1, 0, 0, 0, 0, 0, 0 });
                offset.setEnabled (false);
                gain.setEnabled (true);
                rack.reset(); // Gain an (x2), Offset aus

                gain.setEnabled (false);
                juce::AudioBuffer<float> buf (1, 2000);
                for (int i = 0; i < 2000; ++i) buf.setSample (0, i, 1.0f);
                juce::dsp::AudioBlock<float> block (buf);
                rack.process (block);

                // Start nahe 2 (noch an), Ende bei 1 (aus), dazwischen keine Spruenge > 1 %
                expectWithinAbsoluteError (buf.getSample (0, 0), 2.0f, 0.01f);
                expectWithinAbsoluteError (buf.getSample (0, 1999), 1.0f, 1.0e-6f);
                float maxStep = 0.0f;
                for (int i = 1; i < 2000; ++i)
                    maxStep = juce::jmax (maxStep, std::abs (buf.getSample (0, i) - buf.getSample (0, i - 1)));
                expectLessThan (maxStep, 0.01f);
                expect (! gain.isActive());
            }
        }
    };

    static FxRackTests fxRackTests;
}
