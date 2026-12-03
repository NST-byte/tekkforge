#pragma once

#include "dsp/FxModule.h"

#include <array>
#include <atomic>
#include <cstdint>

namespace tekk
{
    // Haelt die Module in einer festen Slot-Liste und verarbeitet sie in der eingestellten
    // Reihenfolge. Module werden einmal registriert (Message-Thread, vor prepare()),
    // die Reihenfolge laesst sich danach lock-frei umstellen.
    class FxRack
    {
    public:
        static constexpr int maxModules = 8;

        // Registriert ein Modul (Besitz bleibt beim Aufrufer). Gibt den Slot-Index zurueck, -1 wenn voll.
        int addModule (FxModule& module);

        int getNumModules() const noexcept { return numModules; }
        FxModule* getModule (int slot) const noexcept;

        void prepare (int maxBlockSize, int numChannels);
        void setSampleRate (double sampleRate) noexcept;
        void reset() noexcept;

        // order[i] = Slot-Index des Moduls an Position i. Ungueltige Reihenfolgen werden ignoriert.
        bool setOrder (const std::array<int, maxModules>& newOrder) noexcept;
        std::array<int, maxModules> getOrder() const noexcept;

        void process (juce::dsp::AudioBlock<float>& block) noexcept;

        // Slot des letzten eingeschalteten Moduls in der aktuellen Reihenfolge, -1 wenn keins an ist
        int getLastEnabledSlot() const noexcept;

    private:
        // Reihenfolge gepackt: 4 Bit pro Position, Position 0 in den untersten Bits.
        // Ein einziges Atomic, damit der Audio-Thread nie eine halb umgestellte Liste sieht.
        static uint32_t pack (const std::array<int, maxModules>& o) noexcept;
        static int unpack (uint32_t packed, int position) noexcept
        {
            return static_cast<int> ((packed >> (4 * position)) & 0xFu);
        }

        std::array<FxModule*, maxModules> modules {};
        std::atomic<uint32_t> packedOrder { 0 };
        int numModules = 0;
    };
}
