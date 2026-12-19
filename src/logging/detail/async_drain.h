// -----------------------------------------------------------------------------
//  Copyright (c) 2026 @DMsuDev. Licensed under the MIT License.
//  See LICENSE file in the project root for full license text.
// -----------------------------------------------------------------------------

#pragma once

#include "vigil/detail/symbol_export.h"

namespace vigil::detail {

/// @brief Blocks until every message queued on async loggers is written, then stops the async worker.
///
/// spdlog's async flush only queues a request, so a process that exits right
/// after it loses whatever is still queued. Call this only on paths that end
/// the process (crash report, failed assertion): async logging does not work
/// again until the next LogSystem::Init(). Does nothing if no async logger
/// exists, or when called on the async worker itself.
///
/// @note Exported only so unit tests can call it in shared-library builds.
VIGIL_API void DrainAsyncLogging() noexcept;

} // namespace vigil::detail
