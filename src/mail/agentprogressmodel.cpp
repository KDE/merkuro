// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "agentprogressmodel.h"
#include "agentutil.h"

#include <Akonadi/AgentManager>

using namespace Akonadi::Quick;

AgentProgressModel::AgentProgressModel(QObject *parent)
    : ProgressModel(parent)
{
    const auto manager = Akonadi::AgentManager::self();
    connect(manager, &Akonadi::AgentManager::instanceStatusChanged, this, &AgentProgressModel::updateInstance);
    connect(manager, &Akonadi::AgentManager::instanceProgressChanged, this, [this](const Akonadi::AgentInstance &instance) {
        setItemProgress(instance.identifier(), instance.progress());
    });
    connect(manager, &Akonadi::AgentManager::instanceRemoved, this, [this](const Akonadi::AgentInstance &instance) {
        removeItem(instance.identifier());
    });
    connect(this, &ProgressModel::cancelRequested, manager, [manager](const QString &identifier) {
        manager->instance(identifier).abortCurrentTask();
    });

    const auto instances = manager->instances();
    for (const auto &instance : instances) {
        updateInstance(instance);
    }
}

void AgentProgressModel::updateInstance(const Akonadi::AgentInstance &instance)
{
    if (instance.status() != Akonadi::AgentInstance::Running) {
        removeItem(instance.identifier());
        return;
    }

    if (AgentUtil::isMailOrFilterAgent(instance)) {
        setItem(instance.identifier(), instance.name(), instance.statusMessage());
        setItemProgress(instance.identifier(), instance.progress());
    }
}

#include "moc_agentprogressmodel.cpp"
