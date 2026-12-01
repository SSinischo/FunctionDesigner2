#pragma once

#include "core/Renderer.h"
#include "engine/SynthEngine.h"

#include <juce_core/juce_core.h>

#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace fd2
{

/**
    Renders formulas on a background thread and hands new wavetables straight to the synth.

    - Requests are coalesced: only the newest pending request is rendered.
    - When the audio-relevant part of a request is unchanged (only the view or selection changed),
      the previous wavetable is reused instead of being rebuilt.
    - When the formula reads live variables (note, velocity, env, lfo, wheel), the thread polls
      them every few milliseconds and re-renders whenever they change.
*/
class RenderService : private juce::Thread
{
public:
    using LiveSource = std::function<LiveValues()>;

    RenderService (TableExchange& tables, LiveSource liveSource);
    ~RenderService() override;

    /** `audioKey` identifies everything that affects the sound; equal keys reuse the last table. */
    void request (RenderRequest request, std::string audioKey);

    /** Takes the newest finished result, if any (message thread). */
    std::shared_ptr<RenderResult> takeResult();

private:
    void run() override;

    TableExchange& tables;
    LiveSource liveSource;

    juce::CriticalSection lock;
    std::optional<RenderRequest> pending;
    std::string pendingKey;
    std::shared_ptr<RenderResult> finished;
    juce::WaitableEvent wake;

    // Render-thread only
    std::optional<RenderRequest> base;
    std::string baseKey, lastKey;
    LiveValues lastLive;
    double lastLiveRenderMs = 0.0;
    std::shared_ptr<const Wavetable> lastTable;
};

} // namespace fd2
