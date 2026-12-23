// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

#pragma once

#include <Akonadi/Item>
#include <QObject>
#include <qqmlregistration.h>

/*!
 * \brief The properties of an email a server-side filter can be created from.
 */
class MessageFilter : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(Akonadi::Item item READ item WRITE setItem NOTIFY itemChanged)
    Q_PROPERTY(QString account READ account NOTIFY accountChanged)
    Q_PROPERTY(QString sender READ sender NOTIFY itemChanged)
    Q_PROPERTY(QString mailingList READ mailingList NOTIFY itemChanged)
    Q_PROPERTY(QString subject READ subject NOTIFY itemChanged)

public:
    explicit MessageFilter(QObject *parent = nullptr);

    [[nodiscard]] Akonadi::Item item() const;
    void setItem(const Akonadi::Item &item);

    /*!
     * Returns the identifier of the IMAP account containing the email, empty for other accounts.
     */
    [[nodiscard]] QString account() const;
    [[nodiscard]] QString sender() const;
    [[nodiscard]] QString mailingList() const;
    /*!
     * Returns the subject without reply and forward prefixes.
     */
    [[nodiscard]] QString subject() const;

Q_SIGNALS:
    void itemChanged();
    void accountChanged();

private:
    void setAccount(const QString &account);

    Akonadi::Item m_item;
    Akonadi::Collection::Id m_collection = -1;
    QString m_account;
    QString m_sender;
    QString m_mailingList;
    QString m_subject;
};
