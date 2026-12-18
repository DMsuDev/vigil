// -----------------------------------------------------------------------------
//  Copyright (c) 2026 @DMsuDev. Licensed under the MIT License.
//  See LICENSE file in the project root for full license text.
// -----------------------------------------------------------------------------

#include "vigil/logging/logger.h"

#include "logging/detail/level_change.h"
#include "logging/detail/logger_impl.h"
#include "logging/detail/spd_convert.h"

namespace vigil {

Logger::Logger(Shared<detail::LoggerImpl> impl) noexcept
    : m_Impl(std::move(impl))
{}

std::string_view Logger::GetName() const noexcept
{
    return m_Impl->Name();
}

void Logger::SetLevel(LogLevel level)
{
    detail::ChangeLevel(*m_Impl, level);
}

LogLevel Logger::GetLevel() const noexcept
{
    return m_Impl->GetLevel();
}

void Logger::Flush()
{
    m_Impl->Flush();
}

void Logger::Trace(std::string_view message)
{
    m_Impl->Log(LogLevel::Trace, message);
}
void Logger::Debug(std::string_view message)
{
    m_Impl->Log(LogLevel::Debug, message);
}
void Logger::Info(std::string_view message)
{
    m_Impl->Log(LogLevel::Info, message);
}
void Logger::Warn(std::string_view message)
{
    m_Impl->Log(LogLevel::Warn, message);
}
void Logger::Error(std::string_view message)
{
    m_Impl->Log(LogLevel::Error, message);
}
void Logger::Critical(std::string_view message)
{
    m_Impl->Log(LogLevel::Critical, message);
}
// No std::string copy: spdlog takes the view and filters by level before formatting.
void Logger::Log(LogLevel level, std::string_view message)
{
    m_Impl->Log(level, message);
}

void Logger::LogImpl(LogLevel level, const std::string& formatted)
{
    m_Impl->Log(level, formatted);
}

} // namespace vigil
