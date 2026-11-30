#pragma once
#include <atomic>

// The Play sequencer owns the gate while running. A previous manual latch
// must not resume simply because the sequencer releases ownership.
class SimulantTransportGate final
{
public:
    void restore(bool suppressSavedLatch) noexcept
    {
        suppressed.store(suppressSavedLatch, std::memory_order_relaxed);
    }

    void manualReleased() noexcept
    {
        suppressed.store(false, std::memory_order_relaxed);
    }

    bool manualEngaged(bool requested) const noexcept
    {
        return requested && !suppressed.load(std::memory_order_relaxed);
    }

    bool update(bool requested, bool sequencerOwnsGate) noexcept
    {
        if (sequencerOwnsGate)
        {
            suppressed.store(requested, std::memory_order_relaxed);
            return false; // The caller supplies the sequencer step instead.
        }
        if (!requested)
            manualReleased();
        return manualEngaged(requested);
    }

private:
    std::atomic<bool> suppressed { false };
};
