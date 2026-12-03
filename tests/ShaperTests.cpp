#include <juce_core/juce_core.h>

#include "dsp/Shapers.h"

namespace tekk
{
    class ShaperTests final : public juce::UnitTest
    {
    public:
        ShaperTests() : juce::UnitTest ("Shapers", "TEKKFORGE") {}

        void runTest() override
        {
            using shape::Type;
            const Type all[] = { Type::tanhSoft, Type::hardClip, Type::cubic, Type::asymCubic,
                                 Type::triangleFold, Type::sineFold, Type::rectify, Type::tubeAsym };

            beginTest ("Stammfunktion stimmt: F'(x) == f(x) ueber grossen Bereich");
            for (auto t : all)
            {
                double maxErr = 0.0;
                for (double x = -40.0; x <= 40.0; x += 0.0137)
                {
                    const double h = 1.0e-5;
                    const double numDeriv = (shape::F (t, x + h) - shape::F (t, x - h)) / (2.0 * h);
                    maxErr = juce::jmax (maxErr, std::abs (numDeriv - shape::f (t, x)));
                }
                expectLessThan (maxErr, 1.0e-4, "Typ " + juce::String (static_cast<int> (t)));
            }

            beginTest ("Stammfunktion ist stetig (keine Spruenge, sonst knallt ADAA)");
            for (auto t : all)
            {
                double maxJump = 0.0;
                for (double x = -20.0; x <= 20.0; x += 1.0e-4)
                    maxJump = juce::jmax (maxJump, std::abs (shape::F (t, x + 1.0e-4) - shape::F (t, x)));
                // |f| <= ~1.6 -> Aenderung pro 1e-4 maximal ~1.6e-4
                expectLessThan (maxJump, 2.0e-4, "Typ " + juce::String (static_cast<int> (t)));
            }

            beginTest ("Kennlinien sind begrenzt, Stille bleibt Stille");
            for (auto t : all)
            {
                expectWithinAbsoluteError (shape::f (t, 0.0), 0.0, 1.0e-12);
                for (double x = -100.0; x <= 100.0; x += 0.31)
                    expectLessOrEqual (std::abs (shape::f (t, x)), 1.6);
            }

            beginTest ("ADAA: im linearen Bereich = Mittelwert der letzten zwei Samples");
            {
                shape::AdaaState s;
                s.reset (Type::hardClip);
                double prev = 0.0;
                for (int i = 0; i < 1000; ++i)
                {
                    const double x = 0.5 * std::sin (i * 0.05);
                    const double y = s.process (Type::hardClip, x);
                    expectWithinAbsoluteError (y, 0.5 * (x + prev), 1.0e-9);
                    prev = x;
                }
            }

            beginTest ("ADAA Hard Clip bleibt innerhalb +-1, auch bei extremem Drive");
            {
                shape::AdaaState s;
                s.reset (Type::hardClip);
                for (int i = 0; i < 20000; ++i)
                {
                    const double y = s.process (Type::hardClip, 60.0 * std::sin (i * 0.3));
                    expectLessOrEqual (std::abs (y), 1.0 + 1.0e-9);
                }
            }
        }
    };

    static ShaperTests shaperTests;
}
