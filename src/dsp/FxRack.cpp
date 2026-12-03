#include "dsp/FxRack.h"

namespace tekk
{
    uint32_t FxRack::pack (const std::array<int, maxModules>& o) noexcept
    {
        uint32_t packed = 0;
        for (int i = 0; i < maxModules; ++i)
            packed |= (static_cast<uint32_t> (o[static_cast<size_t> (i)]) & 0xFu) << (4 * i);
        return packed;
    }

    int FxRack::addModule (FxModule& module)
    {
        if (numModules >= maxModules)
            return -1;

        const int slot = numModules++;
        modules[static_cast<size_t> (slot)] = &module;

        // Neues Modul ans Ende der aktuellen Reihenfolge haengen
        auto o = getOrder();
        o[static_cast<size_t> (slot)] = slot;
        packedOrder.store (pack (o), std::memory_order_release);
        return slot;
    }

    FxModule* FxRack::getModule (int slot) const noexcept
    {
        return (slot >= 0 && slot < numModules) ? modules[static_cast<size_t> (slot)] : nullptr;
    }

    void FxRack::prepare (int maxBlockSize, int numChannels)
    {
        for (int i = 0; i < numModules; ++i)
            modules[static_cast<size_t> (i)]->prepare (maxBlockSize, numChannels);
    }

    void FxRack::setSampleRate (double sampleRate) noexcept
    {
        for (int i = 0; i < numModules; ++i)
            modules[static_cast<size_t> (i)]->setSampleRate (sampleRate);
    }

    void FxRack::reset() noexcept
    {
        for (int i = 0; i < numModules; ++i)
            modules[static_cast<size_t> (i)]->reset();
    }

    bool FxRack::setOrder (const std::array<int, maxModules>& newOrder) noexcept
    {
        // Muss eine Permutation von 0..numModules-1 sein.
        std::array<bool, maxModules> seen {};
        for (int i = 0; i < numModules; ++i)
        {
            const int s = newOrder[static_cast<size_t> (i)];
            if (s < 0 || s >= numModules || seen[static_cast<size_t> (s)])
                return false;
            seen[static_cast<size_t> (s)] = true;
        }

        packedOrder.store (pack (newOrder), std::memory_order_release);
        return true;
    }

    std::array<int, FxRack::maxModules> FxRack::getOrder() const noexcept
    {
        const uint32_t packed = packedOrder.load (std::memory_order_acquire);
        std::array<int, maxModules> result {};
        for (int i = 0; i < maxModules; ++i)
            result[static_cast<size_t> (i)] = i < numModules ? unpack (packed, i) : -1;
        return result;
    }

    int FxRack::getLastEnabledSlot() const noexcept
    {
        const uint32_t packed = packedOrder.load (std::memory_order_acquire);
        for (int i = numModules - 1; i >= 0; --i)
        {
            const int slot = unpack (packed, i);
            if (slot < numModules && modules[static_cast<size_t> (slot)]->isEnabled())
                return slot;
        }
        return -1;
    }

    void FxRack::process (juce::dsp::AudioBlock<float>& block) noexcept
    {
        const uint32_t packed = packedOrder.load (std::memory_order_acquire);

        for (int i = 0; i < numModules; ++i)
        {
            const int slot = unpack (packed, i);
            if (slot >= numModules)
                continue;

            auto* m = modules[static_cast<size_t> (slot)];
            if (m->isActive())
                m->process (block);
        }
    }
}
