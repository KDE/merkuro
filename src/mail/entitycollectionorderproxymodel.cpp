// SPDX-FileCopyrightText: 2010-2026 Laurent Montel <montel@kde.org>
// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: GPL-2.0-or-later

#include "entitycollectionorderproxymodel.h"

#include <Akonadi/Collection>
#include <Akonadi/EntityTreeModel>
#include <Akonadi/SpecialMailCollections>
#include <KIdentityManagementCore/Identity>
#include <KIdentityManagementCore/IdentityManager>

using namespace Qt::Literals::StringLiterals;

namespace
{
bool isInbox(const Akonadi::Collection &collection)
{
    const auto remoteId = collection.remoteId().toLower();
    if (remoteId == "inbox"_L1 || remoteId == "/inbox"_L1 || remoteId == ".inbox"_L1 || remoteId == "|inbox"_L1) {
        return true;
    }
    if (Akonadi::SpecialMailCollections::specialCollectionType(collection) == Akonadi::SpecialMailCollections::Inbox) {
        return true;
    }
    // MBOX is one folder only, treat as inbox
    return collection.resource().contains("akonadi_mbox_resource"_L1);
}
}

EntityCollectionOrderProxyModel::EntityCollectionOrderProxyModel(QObject *parent)
    : QSortFilterProxyModel(parent)
{
    setSortCaseSensitivity(Qt::CaseInsensitive);
    connect(Akonadi::SpecialMailCollections::self(), &Akonadi::SpecialMailCollections::defaultCollectionsChanged, this, [this] {
        invalidate();
    });
    connect(Akonadi::SpecialMailCollections::self(), &Akonadi::SpecialMailCollections::collectionsChanged, this, [this] {
        invalidate();
    });
}

void EntityCollectionOrderProxyModel::setTopLevelOrder(const QStringList &order)
{
    if (m_topLevelOrder == order) {
        return;
    }
    m_topLevelOrder = order;
    invalidate();
}

void EntityCollectionOrderProxyModel::setIdentityManager(KIdentityManagementCore::IdentityManager *identityManager)
{
    if (m_identityManager == identityManager) {
        return;
    }
    m_identityManager = identityManager;
    if (m_identityManager) {
        connect(m_identityManager, &KIdentityManagementCore::IdentityManager::identitiesWereChanged, this, [this] {
            invalidate();
        });
    }
    invalidate();
}

int EntityCollectionOrderProxyModel::rank(const Akonadi::Collection &collection) const
{
    if (collection.isVirtual()) {
        return 200;
    }
    if (collection.parentCollection() == Akonadi::Collection::root() && collection.resource() == u"akonadi_unifiedmailbox_agent"_s) {
        return 0;
    }
    if (isInbox(collection)) {
        return 1;
    }

    switch (Akonadi::SpecialMailCollections::specialCollectionType(collection)) {
    case Akonadi::SpecialMailCollections::Outbox:
        return 2;
    case Akonadi::SpecialMailCollections::SentMail:
        return 3;
    case Akonadi::SpecialMailCollections::Trash:
        return 4;
    case Akonadi::SpecialMailCollections::Drafts:
        return 5;
    case Akonadi::SpecialMailCollections::Templates:
        return 6;
    case Akonadi::SpecialMailCollections::Spam:
        return 7;
    default:
        break;
    }

    if (m_identityManager) {
        const auto id = QString::number(collection.id());
        const auto end = m_identityManager->end();
        for (auto it = m_identityManager->begin(); it != end; ++it) {
            if (it->drafts() == id) {
                return 5;
            }
            if (it->fcc() == id) {
                return 3;
            }
            if (it->templates() == id) {
                return 6;
            }
            if (!it->disabledSpam() && it->spam() == id) {
                return 7;
            }
        }
    }

    if (collection.parentCollection() == Akonadi::Collection::root()) {
        const auto position = m_topLevelOrder.indexOf(collection.resource());
        if (position >= 0) {
            return position + 1;
        }
    }
    return 100;
}

bool EntityCollectionOrderProxyModel::lessThan(const QModelIndex &left, const QModelIndex &right) const
{
    const auto leftCollection = left.data(Akonadi::EntityTreeModel::CollectionRole).value<Akonadi::Collection>();
    const auto rightCollection = right.data(Akonadi::EntityTreeModel::CollectionRole).value<Akonadi::Collection>();
    const auto leftRank = rank(leftCollection);
    const auto rightRank = rank(rightCollection);
    if (leftRank != rightRank) {
        return leftRank < rightRank;
    }
    return QSortFilterProxyModel::lessThan(left, right);
}
