// SPDX-FileCopyrightText: 2009-2026 Laurent Montel <montel@kde.org>
// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <QPointer>
#include <QSortFilterProxyModel>
#include <QStringList>
#include <qqmlregistration.h>

namespace KIdentityManagementCore
{
class IdentityManager;
}

namespace Akonadi
{
class Collection;
}

class EntityCollectionOrderProxyModel : public QSortFilterProxyModel
{
    Q_OBJECT
    QML_ELEMENT

public:
    explicit EntityCollectionOrderProxyModel(QObject *parent = nullptr);

    void setTopLevelOrder(const QStringList &order);
    void setIdentityManager(KIdentityManagementCore::IdentityManager *identityManager);

protected:
    [[nodiscard]] bool lessThan(const QModelIndex &left, const QModelIndex &right) const override;

private:
    [[nodiscard]] int rank(const Akonadi::Collection &collection) const;

    QStringList m_topLevelOrder;
    QPointer<KIdentityManagementCore::IdentityManager> m_identityManager;
};
