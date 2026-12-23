// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "messagefilter.h"
#include "subjectutil.h"

#include <Akonadi/CollectionFetchJob>
#include <KMime/Message>

#include <memory>

using namespace Qt::StringLiterals;

MessageFilter::MessageFilter(QObject *parent)
    : QObject(parent)
{
}

Akonadi::Item MessageFilter::item() const
{
    return m_item;
}

void MessageFilter::setItem(const Akonadi::Item &item)
{
    m_item = item;
    m_sender.clear();
    m_mailingList.clear();
    m_subject.clear();
    if (item.hasPayload<std::shared_ptr<KMime::Message>>()) {
        const std::shared_ptr<const KMime::Message> message = item.payload<std::shared_ptr<KMime::Message>>();
        if (const auto from = message->from(); from && !from->mailboxes().isEmpty()) {
            m_sender = QString::fromUtf8(from->mailboxes().constFirst().address());
        }
        if (const auto listId = message->headerByType("List-Id")) {
            // Only the part in angle brackets identifies the list.
            const auto text = listId->asUnicodeString();
            const auto start = text.lastIndexOf(u'<');
            const auto end = text.indexOf(u'>', start);
            m_mailingList = (start >= 0 && end > start ? text.sliced(start + 1, end - start - 1) : text).trimmed();
        }
        if (const auto subject = message->subject()) {
            m_subject = SubjectUtil::stripOffPrefixes(subject->asUnicodeString()).trimmed();
        }
    }
    Q_EMIT itemChanged();

    const auto collection = item.parentCollection();
    if (collection.id() == m_collection) {
        return;
    }
    m_collection = collection.id();
    setAccount({});
    if (!collection.isValid()) {
        return;
    }
    // The parent collection of an item doesn't always contain its resource.
    auto job = new Akonadi::CollectionFetchJob(collection, Akonadi::CollectionFetchJob::Base, this);
    connect(job, &KJob::result, this, [this, job, id = m_collection] {
        if (!job->error() && !job->collections().isEmpty() && id == m_collection) {
            const auto resource = job->collections().constFirst().resource();
            setAccount(resource.startsWith("akonadi_imap_resource"_L1) ? resource : QString());
        }
    });
}

void MessageFilter::setAccount(const QString &account)
{
    if (account != m_account) {
        m_account = account;
        Q_EMIT accountChanged();
    }
}

QString MessageFilter::account() const
{
    return m_account;
}

QString MessageFilter::sender() const
{
    return m_sender;
}

QString MessageFilter::mailingList() const
{
    return m_mailingList;
}

QString MessageFilter::subject() const
{
    return m_subject;
}

#include "moc_messagefilter.cpp"
