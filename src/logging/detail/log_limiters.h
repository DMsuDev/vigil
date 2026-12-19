// -----------------------------------------------------------------------------
//  Copyright (c) 2026 @DMsuDev. Licensed under the MIT License.
//  See LICENSE file in the project root for full license text.
// -----------------------------------------------------------------------------

#pragma once

namespace vigil::detail {

/// @brief Forgets every key seen by LogOncePolicy and LogTTLPolicy.
///
/// Called by LogSystem::Shutdown(), so a later Init() starts with fresh limiters.
void ResetLogLimiters() noexcept;

} // namespace vigil::detail
