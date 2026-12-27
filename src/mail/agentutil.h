// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

#pragma once

#include <Akonadi/AgentInstance>

namespace AgentUtil
{
[[nodiscard]] Akonadi::AgentInstance::List mailAgents(bool excludeMailTransport = true);
[[nodiscard]] bool isMailOrFilterAgent(const Akonadi::AgentInstance &instance);
}
