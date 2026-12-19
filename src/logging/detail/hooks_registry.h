// -----------------------------------------------------------------------------
//  Copyright (c) 2026 @DMsuDev. Licensed under the MIT License.
//  See LICENSE file in the project root for full license text.
// -----------------------------------------------------------------------------

#pragma once

#include "vigil/logging/lifecycle_hooks.h"
#include "logging/detail/callback_sink.h"

#include <memory>

/**
 * @file hooks_registry.h
 * @brief Internal storage and dispatch for all active LogSystem hooks.
 */

namespace vigil::detail {

/// @brief Owns all registered hooks and the shared @ref CallbackSink instance.
struct HooksRegistry {

    LogHooks Hooks;

    /// Shared sink instance added to every logger when the logger is built.
    /// spdlog does not lock a logger's sink list, so the list must never change
    /// once other threads can log through it. The sink stays attached and is
    /// switched off (level off, no callback) while no OnMessage hook is set.
    std::shared_ptr<CallbackSink> MessageSink;

    /// @brief Hands the current OnMessage hook (possibly empty) to the message sink.
    void UpdateMessageSink()
    {
        if (MessageSink)
            MessageSink->SetCallback(Hooks.OnMessage);
    }

    /// @brief Resets all hooks and switches the message sink off.
    void Clear()
    {
        Hooks = {};
        UpdateMessageSink();
    }
};

} // namespace vigil::detail
