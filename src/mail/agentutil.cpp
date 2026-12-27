// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "agentutil.h"

#include <Akonadi/AgentManager>
#include <KMime/Message>

using namespace Qt::Literals::StringLiterals;

namespace AgentUtil
{
namespace
{
bool isMailAgent(const Akonadi::AgentInstance &instance, bool excludeMailTransport)
{
    const auto type = instance.type();
    if (!type.mimeTypes().contains(KMime::Message::mimeType())) {
        return false;
    }

    const auto capabilities = type.capabilities();
    const bool isResource = capabilities.contains("Resource"_L1) && !capabilities.contains("Virtual"_L1) && !capabilities.contains("MailTransport"_L1)
        && !capabilities.contains("Autostart"_L1);
    return isResource || (!excludeMailTransport && instance.identifier() == "akonadi_maildispatcher_agent"_L1);
}
}

Akonadi::AgentInstance::List mailAgents(bool excludeMailTransport)
{
    Akonadi::AgentInstance::List agents;
    const auto instances = Akonadi::AgentManager::self()->instances();
    agents.reserve(instances.size());
    for (const auto &instance : instances) {
        if (isMailAgent(instance, excludeMailTransport)) {
            agents.append(instance);
        }
    }
    return agents;
}

bool isMailOrFilterAgent(const Akonadi::AgentInstance &instance)
{
    return instance.identifier() == "akonadi_mailfilter_agent"_L1 || isMailAgent(instance, true);
}
}
