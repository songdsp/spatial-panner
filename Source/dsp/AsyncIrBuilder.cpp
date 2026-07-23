#include "AsyncIrBuilder.h"

//==============================================================================
void AsyncIrBuilder::prepare (const HrirDatabase& db, float azDeg, float elDeg)
{
    stop();

    interp.prepare (db);
    irLength = interp.getIrLength();

    for (auto& b : bufs)
    {
        b.left .assign ((size_t) std::max (1, irLength), 0.0f);
        b.right.assign ((size_t) std::max (1, irLength), 0.0f);
    }

    middle.store (1, std::memory_order_relaxed);
    fresh.store (false, std::memory_order_relaxed);
    writeIdx = 0;
    readIdx  = 2;

    targetAz.store (azDeg, std::memory_order_relaxed);
    targetEl.store (elDeg, std::memory_order_relaxed);
    generation.store (0, std::memory_order_relaxed);
    lastBuiltGen = 0;

    // Build the initial IR synchronously and publish it so the first block is correct.
    buildInto (writeIdx, azDeg, elDeg);
    publish();

    startThread (juce::Thread::Priority::normal);
}

void AsyncIrBuilder::stop()
{
    if (isThreadRunning())
        stopThread (1000);
}

//==============================================================================
void AsyncIrBuilder::buildInto (int slot, float azDeg, float elDeg)
{
    interp.build (azDeg, elDeg, bufs[(size_t) slot].left.data(), bufs[(size_t) slot].right.data());
}

void AsyncIrBuilder::publish()
{
    writeIdx = middle.exchange (writeIdx, std::memory_order_acq_rel);
    fresh.store (true, std::memory_order_release);
}

//==============================================================================
void AsyncIrBuilder::run()
{
    while (! threadShouldExit())
    {
        // Poll rather than signal, so the audio thread never touches a lock/condvar.
        wait (8);

        const uint32_t g = generation.load (std::memory_order_acquire);
        if (g == lastBuiltGen)
            continue;

        const float az = targetAz.load (std::memory_order_relaxed);
        const float el = targetEl.load (std::memory_order_relaxed);
        buildInto (writeIdx, az, el);
        publish();
        lastBuiltGen = g;
    }
}
