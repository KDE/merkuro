// SPDX-FileCopyrightText: 2023 g10 Code GmbH
// SPDX-FileContributor: Carl Schwan <carl.schwan@gnupg.com>
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <Akonadi/Item>
#include <KMime/Message>
#include <QObject>
#include <qqmlregistration.h>

class MessageLoader : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(Akonadi::Item item READ item WRITE setItem NOTIFY itemChanged)
    Q_PROPERTY(bool draft READ isDraft NOTIFY itemChanged)
    Q_PROPERTY(qint64 itemId READ itemId WRITE setItemId NOTIFY itemChanged)
    Q_PROPERTY(std::shared_ptr<KMime::Message> message READ message NOTIFY messageChanged)

public:
    explicit MessageLoader(QObject *parent = nullptr);

    [[nodiscard]] Akonadi::Item item() const;
    void setItem(const Akonadi::Item &item);
    [[nodiscard]] qint64 itemId() const;
    void setItemId(qint64 itemId);
    [[nodiscard]] bool isDraft() const;
    Q_INVOKABLE void reload();
    [[nodiscard]] std::shared_ptr<KMime::Message> message() const;

Q_SIGNALS:
    void itemChanged();
    void messageChanged();

private:
    Akonadi::Item m_item;
    quint64 m_fetchGeneration = 0;
    std::shared_ptr<KMime::Message> m_message;
};
