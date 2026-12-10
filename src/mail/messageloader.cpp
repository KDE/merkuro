// SPDX-FileCopyrightText: 2023 g10 Code GmbH
// SPDX-FileContributor: Carl Schwan <carl.schwan@gnupg.com>
// SPDX-License-Identifier: GPL-2.0-or-later

#include "messageloader.h"
#include "mailkernel.h"

#include <Akonadi/ItemFetchJob>
#include <Akonadi/ItemFetchScope>

MessageLoader::MessageLoader(QObject *parent)
    : QObject(parent)
{
}

Akonadi::Item MessageLoader::item() const
{
    return m_item;
}

qint64 MessageLoader::itemId() const
{
    return m_item.id();
}

void MessageLoader::setItemId(qint64 itemId)
{
    setItem(Akonadi::Item(itemId));
}

void MessageLoader::setItem(const Akonadi::Item &item)
{
    if (m_item == item) {
        return;
    }

    m_item = item;
    Q_EMIT itemChanged();
    reload();
}

bool MessageLoader::isDraft() const
{
    return MailKernel::isDraft(m_item);
}

void MessageLoader::reload()
{
    const auto generation = ++m_fetchGeneration;
    if (m_message) {
        m_message.reset();
        Q_EMIT messageChanged();
    }

    if (!m_item.isValid()) {
        return;
    }
    auto job = new Akonadi::ItemFetchJob(Akonadi::Item(m_item.id()), this);
    job->fetchScope().fetchFullPayload();
    job->fetchScope().setAncestorRetrieval(Akonadi::ItemFetchScope::Parent);
    connect(job, &Akonadi::ItemFetchJob::result, this, [this, generation](KJob *job) {
        if (generation != m_fetchGeneration) {
            return;
        }
        auto fetchJob = qobject_cast<Akonadi::ItemFetchJob *>(job);
        if (job->error()) {
            qWarning() << "Failed to fetch message:" << job->errorText();
            return;
        }
        const auto items = fetchJob->items();
        if (items.isEmpty()) {
            qWarning() << "Empty fetch job result";
            return;
        }
        const auto item = items.at(0);
        if (item.id() != m_item.id()) {
            return;
        }
        if (item.hasPayload<std::shared_ptr<KMime::Message>>()) {
            m_item = item;
            Q_EMIT itemChanged();
            m_message = item.payload<std::shared_ptr<KMime::Message>>();
            Q_EMIT messageChanged();
        } else {
            qWarning() << "This is not a mime item.";
        }
    });
}

std::shared_ptr<KMime::Message> MessageLoader::message() const
{
    return m_message;
}

#include "moc_messageloader.cpp"
