// SPDX-FileCopyrightText: 2024 Carl Schwan <carlschwan@kde.org>
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <Akonadi/EntityTreeModel>
#include <QDateTime>
#include <QVariant>

namespace Akonadi
{
class Item;
}

class AbstractMailModel
{
public:
    enum ExtraRole {
        TitleRole = Akonadi::EntityTreeModel::UserRole + 1,
        SenderRole,
        FromRole,
        ToRole,
        TextColorRole,
        DateRole,
        DateTimeRole,
        BackgroundColorRole,
        StatusRole,
        FavoriteRole,
        ItemRole,
        DispatchModeRole,
        ThreadSectionDateRole,
        UnreadDescendantCountRole,
        IsThreadRootRole,
        ThreadSendersRole,
    };

    QVariant dataFromItem(const Akonadi::Item &item, int role) const;
    /*!
     * Formats \a dateTime the way DateRole does.
     */
    static QString formatDate(const QDateTime &dateTime);
    QHash<int, QByteArray> roleNames() const;
};
