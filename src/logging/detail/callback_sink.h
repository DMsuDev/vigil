// -----------------------------------------------------------------------------
//  Copyright (c) 2026 @DMsuDev. Licensed under the MIT License.
//  See LICENSE file in the project root for full license text.
// -----------------------------------------------------------------------------

#pragma once

#include "vigil/logging/lifecycle_hooks.h"
#include "logging/detail/spd_convert.h"

#include <spdlog/sinks/base_sink.h>
// Compiled spdlog instantiates base_sink only for std::mutex and null_mutex;
// the definitions are needed here for std::recursive_mutex.
#include <spdlog/sinks/base_sink-inl.h>
#include <mutex>
#include <string>

/**
 * @file callback_sink.h
 * @brief Internal spdlog sink that forwards formatted messages to a LogMessageCallback.
 */

namespace vigil::detail {

inline thread_local bool g_InMessageCallback = false;

/**
 * @brief spdlog sink implementation that dispatches to a @ref LogMessageCallback.
 *
 * One instance is added to every logger when the logger is built and stays
 * there until the logger is destroyed. Setting or clearing the callback via
 * @ref LogSystem::SetOnMessage or @ref LogSystem::SetHooks only swaps the
 * callback and switches the sink's level between trace and off, so loggers
 * skip it cheaply while no callback is set.
 *
 * The lock is recursive so a synchronous logger can log from inside the
 * callback: the nested message reaches the other sinks but is not dispatched
 * to the callback again.
 *
 * @warning The callback is invoked on the logging thread while the sink lock
 *          is held. Keep it fast and non-blocking. It must not replace the
 *          hooks (SetOnMessage, SetHooks, ClearHooks), which would destroy the
 *          running callback.
 */
class CallbackSink final : public spdlog::sinks::base_sink<std::recursive_mutex>
{
public:
    explicit CallbackSink(LogMessageCallback callback)
        : m_Callback(std::move(callback))
    {
        set_level(m_Callback ? spdlog::level::trace : spdlog::level::off);
    }

    /**
     * @brief Replaces the active callback without rebuilding the sink.
     *
     * An empty callback switches the sink off (level off), so loggers skip it.
     *
     * @note Thread-safe: acquires the sink's internal mutex before replacing the callback.
     */
    void SetCallback(LogMessageCallback callback)
    {
        std::scoped_lock lock(mutex_);
        m_Callback = std::move(callback);
        set_level(m_Callback ? spdlog::level::trace : spdlog::level::off);
    }

protected:
    /**
     * @brief Invoked by spdlog for every log message that passes the sink's level filter.
     *
     * Called with @c mutex_ already held by @c base_sink, do NOT acquire
     * @c mutex_ again inside this function.
     *
     * @note @p msg.payload and @p msg.logger_name are string_views into spdlog's
     *       internal buffers. They are valid only for the duration of this call,
     *       so the event strings are copied into owned storage before dispatch.
     */
    void sink_it_(const spdlog::details::log_msg& msg) override
    {
        // A message logged by the callback itself (synchronous loggers only).
        if (!m_Callback || g_InMessageCallback) return;

        // msg.payload and msg.logger_name are views into spdlog's internal
        // buffers, copy into owned strings before dispatch since the
        // callback may outlive this stack frame in deferred scenarios.
        LogMessageEvent event;
        event.Level      = detail::FromSpdLevel(msg.level);
        event.Message    = std::string(msg.payload.data(),     msg.payload.size());
        event.LoggerName = std::string(msg.logger_name.data(), msg.logger_name.size());

        struct MessageCallbackScope
        {
            MessageCallbackScope() noexcept
                : m_Previous(g_InMessageCallback)
            {
                g_InMessageCallback = true;
            }

            ~MessageCallbackScope() { g_InMessageCallback = m_Previous; }

            bool m_Previous;
        } scope;

        m_Callback(event);
    }

    /// @brief No-op flush implementation.
    void flush_() override {}

private:
    LogMessageCallback m_Callback;
};

} // namespace vigil::detail
