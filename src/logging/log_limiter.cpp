// -----------------------------------------------------------------------------
//  Copyright (c) 2026 @DMsuDev. Licensed under the MIT License.
//  See LICENSE file in the project root for full license text.
// -----------------------------------------------------------------------------

#include "vigil/logging/log_limiter.h"
#include "vigil/logging/log_system.h"
#include "logging/detail/log_limiters.h"

#include <chrono>
#include <iterator>
#include <mutex>
#include <unordered_map>
#include <unordered_set>

namespace vigil {

namespace {

using Clock = std::chrono::steady_clock;

struct OnceState
{
    std::mutex                      Mutex;
    std::unordered_set<std::string> Keys;
};

struct TtlEntry
{
    Clock::time_point Last;
    double            TtlSeconds;
};

struct TtlState
{
    std::mutex                                Mutex;
    std::unordered_map<std::string, TtlEntry> Entries;
};

// Past this many keys, an insert first drops the keys whose window has expired.
constexpr std::size_t kTtlPurgeThreshold = 1024;

// Intentionally leaked: Shutdown() may run from a static destructor after these
// would have been destroyed.
OnceState& Once()
{
    static auto* state = new OnceState;
    return *state;
}

TtlState& Ttl()
{
    static auto* state = new TtlState;
    return *state;
}

bool Expired(const TtlEntry& entry, Clock::time_point now)
{
    return std::chrono::duration<double>(now - entry.Last).count() >= entry.TtlSeconds;
}

} // namespace

namespace detail {

void ResetLogLimiters() noexcept
{
    {
        std::scoped_lock lock(Once().Mutex);
        Once().Keys.clear();
    }
    std::scoped_lock lock(Ttl().Mutex);
    Ttl().Entries.clear();
}

} // namespace detail

//==============================================================================
// LogOncePolicy
//==============================================================================

bool LogOncePolicy::ShouldLog(const std::string& key)
{
    auto& state = Once();
    std::scoped_lock lock(state.Mutex);
    return state.Keys.insert(key).second;
}

void LogOncePolicy::LogOnce(const std::string& key, LogLevel level, const std::string& msg)
{
    if (!detail::EnsureInitialized())
        return;

    if (!ShouldLog(key))
        return;
    if (const Shared<Logger> main = detail::AcquireMain())
        main->Log(level, "{}", msg);
}

//==============================================================================
// LogTTLPolicy
//==============================================================================

bool LogTTLPolicy::ShouldLog(const std::string& key, double ttlSeconds)
{
    auto& state = Ttl();
    std::scoped_lock lock(state.Mutex);
    const auto now = Clock::now();

    auto it = state.Entries.find(key);
    if (it == state.Entries.end())
    {
        if (state.Entries.size() >= kTtlPurgeThreshold)
        {
            for (auto entry = state.Entries.begin(); entry != state.Entries.end();)
                entry = Expired(entry->second, now) ? state.Entries.erase(entry) : std::next(entry);
        }
        state.Entries.emplace(key, TtlEntry{ now, ttlSeconds });
        return true;
    }

    it->second.TtlSeconds = ttlSeconds;
    if (!Expired(it->second, now))
        return false;

    it->second.Last = now;
    return true;
}

void LogTTLPolicy::LogTTL(const std::string& key, double ttlSeconds, LogLevel level, const std::string& msg)
{
    if (!detail::EnsureInitialized())
        return;

    if (!ShouldLog(key, ttlSeconds))
        return;
    if (const Shared<Logger> main = detail::AcquireMain())
        main->Log(level, "{}", msg);
}

} // namespace vigil
