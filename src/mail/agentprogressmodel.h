// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

#pragma once

#include "progressmodel.h"

namespace Akonadi
{
class AgentInstance;
}

namespace Akonadi::Quick
{
/*!
 * \brief Progress of the running mail agents.
 */
class AgentProgressModel : public ProgressModel
{
    Q_OBJECT
    QML_ELEMENT

public:
    explicit AgentProgressModel(QObject *parent = nullptr);

private:
    void updateInstance(const Akonadi::AgentInstance &instance);
};
}
