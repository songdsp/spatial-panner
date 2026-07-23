#pragma once

#include "HrirDatabase.h"
#include "HrirInterpolator.h"
#include <juce_core/juce_core.h>
#include <atomic>
#include <vector>

//==============================================================================
// AsyncIrBuilder — builds interpolated HRIRs off the audio thread and hands the
// latest one to processBlock through a lock-free triple buffer.
//
// Audio thread: setTarget() stores (az,el) atomically; tryGetLatest() consumes a
// freshly built IR (a single atomic exchange). Neither allocates or locks.
// Worker thread: polls the target, and when it changed, builds into the free buffer
// and publishes it. Building (the expensive part) never touches the audio thread.
//==============================================================================
class AsyncIrBuilder : private juce::Thread
{
public:
    AsyncIrBuilder() : juce::Thread ("HRIR interp") {}
    ~AsyncIrBuilder() override { stop(); }

    // (Re)allocate for this database, build the initial IR for (az,el), then start
    // the worker. Call from prepareToPlay (not concurrent with the audio thread).
    void prepare (const HrirDatabase& db, float azDeg, float elDeg);
    void stop();

    int getIrLength() const { return irLength; }

    // --- audio thread ---
    void setTarget (float azDeg, float elDeg)
    {
        targetAz.store (azDeg, std::memory_order_relaxed);
        targetEl.store (elDeg, std::memory_order_relaxed);
        generation.fetch_add (1, std::memory_order_release);
    }

    // If a newer IR is ready, point L/R/len at it and return true. Buffer stays valid
    // until the next successful tryGetLatest().
    bool tryGetLatest (const float*& L, const float*& R, int& len)
    {
        if (! fresh.exchange (false, std::memory_order_acquire))
            return false;
        readIdx = middle.exchange (readIdx, std::memory_order_acq_rel);
        L = bufs[(size_t) readIdx].left.data();
        R = bufs[(size_t) readIdx].right.data();
        len = irLength;
        return true;
    }

private:
    void run() override;
    void buildInto (int slot, float azDeg, float elDeg);
    void publish();   // triple-buffer swap: writeIdx <-> middle, mark fresh

    struct Buf { std::vector<float> left, right; };
    Buf bufs[3];

    HrirInterpolator interp;
    int irLength = 0;

    // Triple buffer: writeIdx owned by worker, readIdx owned by audio thread, middle shared.
    std::atomic<int>  middle { 1 };
    std::atomic<bool> fresh  { false };
    int writeIdx = 0;
    int readIdx  = 2;

    std::atomic<float>    targetAz { 0.0f };
    std::atomic<float>    targetEl { 0.0f };
    std::atomic<uint32_t> generation { 0 };
    uint32_t lastBuiltGen = 0;
};
