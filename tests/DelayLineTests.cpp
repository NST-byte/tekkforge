#include <juce_core/juce_core.h>

#include "dsp/DelayLine.h"

namespace tekk
{
    class DelayLineTests final : public juce::UnitTest
    {
    public:
        DelayLineTests() : juce::UnitTest ("DelayLine", "TEKKFORGE") {}

        void runTest() override
        {
            beginTest ("Impuls kommt exakt um delay Samples verzoegert raus");
            for (int delay : { 0, 1, 7, 64, 300 })
            {
                DelayLine dl;
                dl.prepare (2, 512);
                dl.setDelay (delay);

                juce::AudioBuffer<float> buf (2, 1000);
                buf.clear();
                buf.setSample (0, 10, 1.0f);
                buf.setSample (1, 10, -0.5f);

                // in krummen Bloecken verarbeiten
                int pos = 0;
                const int sizes[] = { 1, 33, 128, 7, 500, 331 };
                for (int s : sizes)
                {
                    const int n = juce::jmin (s, 1000 - pos);
                    if (n <= 0) break;
                    float* ch[2] = { buf.getWritePointer (0) + pos, buf.getWritePointer (1) + pos };
                    dl.process (ch, 2, n);
                    pos += n;
                }

                expectEquals (buf.getSample (0, 10 + delay), 1.0f);
                expectEquals (buf.getSample (1, 10 + delay), -0.5f);

                float energy = 0.0f;
                for (int i = 0; i < 1000; ++i)
                    energy += std::abs (buf.getSample (0, i));
                expectWithinAbsoluteError (energy, 1.0f, 1.0e-6f);
            }

            beginTest ("Delay wird auf maxDelay begrenzt");
            {
                DelayLine dl;
                dl.prepare (1, 100);
                dl.setDelay (5000);
                expectEquals (dl.getDelay(), 100);
            }
        }
    };

    static DelayLineTests delayLineTests;
}
