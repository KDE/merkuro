/*
    SPDX-FileCopyrightText: 2008 Szymon Tomasz Stefanek <pragma@kvirc.net>
    SPDX-FileCopyrightText: 2009 Kevin Ottens <ervin@kde.org>

    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "core/storagemodel.h"

#include "core/md5hash.h"
#include "core/messageitem.h"
#include "messagelist_debug.h"
#include "subjectutil.h"

#include <Akonadi/EntityMimeTypeFilterModel>
#include <Akonadi/EntityTreeModel>
#include <Akonadi/ItemModifyJob>
#include <Akonadi/MessageStatus>
#include <Akonadi/SelectionProxyModel>
#include <KMime/Message>

#include <QCryptographicHash>
#include <QItemSelectionModel>

using namespace Qt::Literals::StringLiterals;
using namespace MessageList::Core;

namespace
{
std::shared_ptr<KMime::Message> messageForItem(const Akonadi::Item &item)
{
    if (!item.hasPayload<std::shared_ptr<KMime::Message>>()) {
        qCWarning(MESSAGELIST_LOG) << "Not a message" << item.id() << item.remoteId() << item.mimeType();
        return {};
    }
    return item.payload<std::shared_ptr<KMime::Message>>();
}
}

StorageModel::StorageModel(QAbstractItemModel *model, QItemSelectionModel *selectionModel)
    : mSelectionModel(selectionModel)
    , mChildrenFilterModel(std::make_unique<Akonadi::SelectionProxyModel>(selectionModel))
    , mItemFilterModel(std::make_unique<Akonadi::EntityMimeTypeFilterModel>())
{
    mChildrenFilterModel->setSourceModel(model);
    mChildrenFilterModel->setFilterBehavior(KSelectionProxyModel::ChildrenOfExactSelection);

    mItemFilterModel->setSourceModel(mChildrenFilterModel.get());
    mItemFilterModel->addMimeTypeExclusionFilter(Akonadi::Collection::mimeType());
    mItemFilterModel->addMimeTypeInclusionFilter(u"message/rfc822"_s);
    mItemFilterModel->setHeaderGroup(Akonadi::EntityTreeModel::ItemListHeaders);
}

StorageModel::~StorageModel() = default;

QAbstractItemModel *StorageModel::itemModel() const
{
    return mItemFilterModel.get();
}

QString StorageModel::id() const
{
    QStringList ids;
    const QModelIndexList indexes = mSelectionModel->selectedRows();

    ids.reserve(indexes.count());
    for (const QModelIndex &index : indexes) {
        const auto collection = index.data(Akonadi::EntityTreeModel::CollectionRole).value<Akonadi::Collection>();
        if (collection.isValid()) {
            ids << QString::number(collection.id());
        }
    }

    ids.sort();
    return ids.join(u':');
}

int StorageModel::rowCount() const
{
    return mItemFilterModel->rowCount();
}

bool StorageModel::initializeMessageItem(MessageItem *mi, int row) const
{
    const Akonadi::Item item = itemForRow(row);
    const std::shared_ptr<KMime::Message> mail = messageForItem(item);
    if (!mail) {
        return false;
    }

    const auto date = mail->date()->dateTime().toSecsSinceEpoch();
    mi->setDate(date);
    mi->setMaxDate(date);
    mi->setItemId(item.id());
    if (const auto from = mail->from(KMime::CreatePolicy::DontCreate)) {
        mi->setSender(from->asUnicodeString());
    }

    updateMessageItemData(mi, row);

    return true;
}

static MD5Hash md5Encode(QByteArrayView str)
{
    auto trimmed = str.trimmed();
    if (trimmed.isEmpty()) {
        return {};
    }

    static thread_local QCryptographicHash c(QCryptographicHash::Md5);
    c.reset();
    c.addData(trimmed);
    return c.resultView();
}

static MD5Hash md5Encode(QStringView str)
{
    auto trimmed = str.trimmed();
    if (trimmed.isEmpty()) {
        return {};
    }

    static thread_local QCryptographicHash c(QCryptographicHash::Md5);
    c.reset();
    c.addData(QByteArrayView(reinterpret_cast<const char *>(trimmed.utf16()), sizeof(QStringView::storage_type) * trimmed.length()));
    return c.resultView();
}

void StorageModel::fillMessageItemThreadingData(MessageItem *mi, int row, ThreadingDataSubset subset) const
{
    const std::shared_ptr<KMime::Message> mail = messageForRow(row);
    Q_ASSERT(mail); // We ASSUME that initializeMessageItem has been called successfully...

    switch (subset) {
    case PerfectThreadingReferencesAndSubject: {
        const auto subjectHeader = mail->subject(KMime::CreatePolicy::DontCreate);
        const QString subject = subjectHeader ? subjectHeader->asUnicodeString() : QString();
        const QString strippedSubject = SubjectUtil::stripOffPrefixes(subject);
        mi->setStrippedSubjectMD5(md5Encode(strippedSubject));
        mi->setSubjectIsPrefixed(subject != strippedSubject);
        // fall through
    }
        [[fallthrough]];
    case PerfectThreadingPlusReferences: {
        if (const auto references = mail->references(KMime::CreatePolicy::DontCreate)) {
            const auto refs = references->identifiers();
            if (!refs.isEmpty()) {
                mi->setReferencesIdMD5(md5Encode(refs.first()));
            }
        }
    }
        [[fallthrough]];
    // fall through
    case PerfectThreadingOnly: {
        if (const auto messageID = mail->messageID(KMime::CreatePolicy::DontCreate)) {
            mi->setMessageIdMD5(md5Encode(messageID->identifier()));
        }
        if (const auto inReplyTos = mail->inReplyTo(KMime::CreatePolicy::DontCreate)) {
            if (!inReplyTos->identifiers().isEmpty()) {
                mi->setInReplyToIdMD5(md5Encode(inReplyTos->identifiers().constFirst()));
            }
        }
        break;
    }
    default:
        Q_ASSERT(false); // should never happen
        break;
    }
}

void StorageModel::updateMessageItemData(MessageItem *mi, int row) const
{
    const Akonadi::Item item = itemForRow(row);

    Akonadi::MessageStatus stat;
    stat.setStatusFromFlags(item.flags());

    mi->setAkonadiItem(item);
    mi->setStatus(stat);
}

void StorageModel::setMessageItemStatus(MessageItem *mi, int row, Akonadi::MessageStatus status)
{
    Q_UNUSED(mi)
    Akonadi::Item item = itemForRow(row);
    item.setFlags(status.statusFlags());
    auto job = new Akonadi::ItemModifyJob(item);
    job->disableRevisionCheck();
    job->setIgnorePayload(true);
}

Akonadi::Item StorageModel::itemForRow(int row) const
{
    return mItemFilterModel->index(row, 0).data(Akonadi::EntityTreeModel::ItemRole).value<Akonadi::Item>();
}

std::shared_ptr<KMime::Message> StorageModel::messageForRow(int row) const
{
    return messageForItem(itemForRow(row));
}
