#pragma once

#include <juce_dsp/juce_dsp.h>

#include <array>
#include <memory>

#include "dsp/FxRack.h"

namespace tekk
{
    // Oversampling fuer die komplette Rack-Kette. Alle Stufen (1x/2x/4x/8x) werden vorab
    // angelegt, damit ein Wechsel im Audio-Thread ohne Allokation geht.
    //
    // Filter: linearphasige Halbband-FIRs mit ganzzahliger Latenz. Linearphasig ist Pflicht,
    // weil das Dry-Signal (Mix, spaeter Clean Sub) nur per Delay kompensiert wird – mit
    // phasenverschiebenden IIR-Filtern gaebe es beim Mischen Kammfilter.
    class OversamplingStage
    {
    public:
        static constexpr int numFactors = 4; // Index 0..3 = 1x, 2x, 4x, 8x
        static constexpr int maxChannels = 2;

        OversamplingStage();

        void prepare (int maxBlockSize);
        void reset() noexcept;

        static int factorForIndex (int index) noexcept { return 1 << juce::jlimit (0, numFactors - 1, index); }

        // Latenz in Samples (Basis-Rate). Haengt nur vom Faktor ab, nicht von der Samplerate.
        int getLatencySamples (int index) const noexcept;
        int getMaxLatencySamples() const noexcept;

        // Up -> rack.process -> Down, in-place. block.getNumSamples() <= maxBlockSize.
        void process (int index, juce::dsp::AudioBlock<float>& block, FxRack& rack) noexcept;

    private:
        // Misst die tatsaechliche Verzoegerung einer Stufe (Sinus rein, beste Deckung suchen).
        static int measureLatency (juce::dsp::Oversampling<float>& os);

        // Slot 0 (1x) bleibt leer.
        std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, numFactors> stages;
        std::array<int, numFactors> latencies {};
    };
}
