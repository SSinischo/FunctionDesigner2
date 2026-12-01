#include "RenderService.h"

#include <cmath>

namespace fd2
{

namespace
{
    constexpr double kLiveThreshold = 0.002;
    constexpr double kMinLiveIntervalMs = 15.0;

    bool liveChanged (const LiveValues& a, const LiveValues& b, unsigned mask)
    {
        auto differs = [] (double x, double y) { return std::abs (x - y) > kLiveThreshold; };
        return ((mask & LiveNote) && differs (a.note, b.note))
            || ((mask & LiveVelocity) && differs (a.velocity, b.velocity))
            || ((mask & LiveEnv) && differs (a.env, b.env))
            || ((mask & LiveLfo) && differs (a.lfo, b.lfo))
            || ((mask & LiveWheel) && differs (a.wheel, b.wheel));
    }

    std::string liveKey (const LiveValues& l, unsigned mask)
    {
        auto part = [] (const char* name, double v) { return std::string (name) + std::to_string (std::round (v * 1000.0) / 1000.0); };
        std::string k = "|live:";
        if (mask & LiveNote)     k += part ("n", l.note);
        if (mask & LiveVelocity) k += part ("v", l.velocity);
        if (mask & LiveEnv)      k += part ("e", l.env);
        if (mask & LiveLfo)      k += part ("l", l.lfo);
        if (mask & LiveWheel)    k += part ("w", l.wheel);
        return k;
    }
} // namespace

RenderService::RenderService (TableExchange& t, LiveSource source)
    : juce::Thread ("FD2 Renderer"), tables (t), liveSource (std::move (source))
{
    startThread (juce::Thread::Priority::normal);
}

RenderService::~RenderService()
{
    signalThreadShouldExit();
    wake.signal();
    stopThread (5000);
}

void RenderService::request (RenderRequest r, std::string audioKey)
{
    {
        const juce::ScopedLock sl (lock);
        pending = std::move (r);
        pendingKey = std::move (audioKey);
    }
    wake.signal();
}

std::shared_ptr<RenderResult> RenderService::takeResult()
{
    const juce::ScopedLock sl (lock);
    return std::exchange (finished, nullptr);
}

void RenderService::run()
{
    while (! threadShouldExit())
    {
        const bool liveActive = base.has_value() && base->liveMask != 0;
        wake.wait (liveActive ? 4 : 200);

        if (threadShouldExit())
            break;

        std::optional<RenderRequest> job;
        std::string key;
        {
            const juce::ScopedLock sl (lock);
            if (pending.has_value())
            {
                job.swap (pending);
                key = pendingKey;
            }
        }

        const double now = juce::Time::getMillisecondCounterHiRes();

        if (job.has_value())
        {
            base = job;
            baseKey = key;
        }
        else if (liveActive)
        {
            // Nothing new from the UI: re-render only if what is being played has changed.
            if (! liveChanged (liveSource(), lastLive, base->liveMask) || now - lastLiveRenderMs < kMinLiveIntervalMs)
                continue;

            job = base;
            key = baseKey;
        }
        else
        {
            continue;
        }

        if (job->liveMask != 0)
        {
            job->live = liveSource();
            key += liveKey (job->live, job->liveMask);
            lastLive = job->live;
            lastLiveRenderMs = now;
        }

        const bool reuse = lastTable != nullptr && key == lastKey;
        job->buildTable = ! reuse;

        auto result = std::make_shared<RenderResult> (render (*job));

        if (reuse)
        {
            result->table = lastTable;
        }
        else
        {
            lastTable = result->table;
            tables.publish (lastTable);
        }

        lastKey = key;

        const juce::ScopedLock sl (lock);
        finished = std::move (result);
    }
}

} // namespace fd2
