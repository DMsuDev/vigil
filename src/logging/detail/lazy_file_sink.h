// -----------------------------------------------------------------------------
//  Copyright (c) 2026 @DMsuDev. Licensed under the MIT License.
//  See LICENSE file in the project root for full license text.
// -----------------------------------------------------------------------------

#pragma once

#include <spdlog/common.h>
#include <spdlog/details/null_mutex.h>
#include <spdlog/sinks/base_sink.h>

#include <functional>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <utility>

namespace vigil::detail
{

/**
 * @brief File sink that defers creation of its underlying sink until the
 *        first log message.
 *
 * Uses a factory to create the sink on demand. This avoids creating empty
 * log files when logging is configured but no messages are written.
 *
 * Initialization is attempted only once. If it fails, the exception is
 * propagated to spdlog and subsequent messages are discarded.
 *
 * See [spdlog: Sinks](https://github.com/gabime/spdlog/wiki/Sinks)
 * for details about sink types, thread safety and custom sinks.
 *
 * @tparam Mutex Mutex type used to synchronize sink operations.
 */
template <typename Mutex>
class LazyFileSink final : public spdlog::sinks::base_sink<Mutex>
{
public:
    using Factory = std::function<spdlog::sink_ptr()>;

    /// @throws std::invalid_argument If the factory is empty.
    explicit LazyFileSink(Factory factory)
        : m_Factory(std::move(factory))
    {
        if (!m_Factory)
            throw std::invalid_argument("LazyFileSink requires a valid factory");
    }

protected:
    // Initialize the underlying sink on the first message.
    void sink_it_(const spdlog::details::log_msg& msg) override
    {
        if (!m_RealSink && !m_InitFailed)
            try_init_();

        if (m_RealSink)
            m_RealSink->log(msg);
    }

    // Nothing to flush until the file is opened.
    void flush_() override
    {
        if (m_RealSink)
            m_RealSink->flush();
    }

    // Update the formatter for the underlying sink if it already exists.
    void set_formatter_(std::unique_ptr<spdlog::formatter> sinkFormatter) override
    {
        spdlog::sinks::base_sink<Mutex>::set_formatter_(std::move(sinkFormatter));

        if (m_RealSink)
            m_RealSink->set_formatter(this->formatter_->clone());
    }

private:

    void try_init_()
    {
        try
        {
            auto sink = m_Factory();

            if (sink)
            {
                // Ensure the new sink uses the same formatting as this one.
                sink->set_formatter(this->formatter_->clone());
                m_RealSink = std::move(sink);
            } else {
                m_InitFailed = true;
            }

        }
        catch (...)
        {
            m_InitFailed = true;
        }

        // Release the factory once initialization is complete.
        m_Factory = nullptr;
    }

    Factory          m_Factory;
    spdlog::sink_ptr m_RealSink;
    bool             m_InitFailed = false;
};

// Thread-safe variant for concurrent access.
using LazyFileSink_mt = LazyFileSink<std::mutex>;

// Non-thread-safe variant for single-threaded access.
using LazyFileSink_st = LazyFileSink<spdlog::details::null_mutex>;

} // namespace vigil::detail
