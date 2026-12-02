// -----------------------------------------------------------------------------
//   _    __ __ _____ ___ __
//  | |  / /  _/ ____/  _/ /
//  | | / // // / __ / // /     Logging and Diagnostics for C++
//  | |/ // // /_/ // // /___   https://github.com/DMsuDev/vigil
//  |___/___/\____/___/_____/
//
//  Copyright (c) 2026 @DMsuDev. Licensed under the MIT License.
//  See LICENSE file in the project root for full license text.
// -----------------------------------------------------------------------------

#pragma once

// Test sink: records what a logger sends it so tests can check it afterwards.

#include <spdlog/common.h>
#include <spdlog/details/os.h>
#include <spdlog/sinks/base_sink.h>

#include <chrono>
#include <cstddef>
#include <cstring>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace vigil::test {

/// @brief A sink that stores messages instead of printing them.
///
/// Attach it to a logger, log something, then ask the sink what arrived:
/// how many messages (`msg_counter`), how many flushes (`flush_counter`),
/// the formatted text (`lines`) and the level of the last message (`last_level`).
///
/// It keeps at most @ref kMaxLines lines of text, but keeps counting messages
/// after that. `set_delay` makes every message slow, to simulate a slow sink.
class TestSinkMt : public spdlog::sinks::base_sink<std::mutex> {
public:
    static constexpr std::size_t kMaxLines = 100;

    std::size_t msg_counter()
    {
        std::scoped_lock lock(mutex_);
        return msg_counter_;
    }

    std::size_t flush_counter()
    {
        std::scoped_lock lock(mutex_);
        return flush_counter_;
    }

    /// @brief Level of the last message, or nullopt if none arrived.
    std::optional<spdlog::level::level_enum> last_level()
    {
        std::scoped_lock lock(mutex_);
        return last_level_;
    }

    /// @brief Makes every message take at least @p delay to process.
    void set_delay(std::chrono::milliseconds delay)
    {
        std::scoped_lock lock(mutex_);
        delay_ = delay;
    }

    /// @brief Formatted messages received so far, without the trailing newline.
    std::vector<std::string> lines()
    {
        std::scoped_lock lock(mutex_);
        return lines_;
    }

protected:
    void sink_it_(const spdlog::details::log_msg& msg) override
    {
        if (lines_.size() < kMaxLines)
        {
            spdlog::memory_buf_t formatted;
            formatter_->format(msg, formatted);

            // spdlog always ends the formatted text with the platform newline.
            const auto eolLen = static_cast<std::ptrdiff_t>(
                std::strlen(spdlog::details::os::default_eol));

            lines_.emplace_back(formatted.begin(), formatted.end() - eolLen);
        }

        last_level_ = msg.level;
        ++msg_counter_;

        // Deliberately sleeps while holding the sink lock (simulates a slow sink).
        std::this_thread::sleep_for(delay_);
    }

    void flush_() override { ++flush_counter_; }

private:
    std::size_t                              msg_counter_{0};
    std::size_t                              flush_counter_{0};
    std::optional<spdlog::level::level_enum> last_level_;
    std::chrono::milliseconds                delay_{std::chrono::milliseconds::zero()};
    std::vector<std::string>                 lines_;
};

} // namespace vigil::test
