// SPDX-FileCopyrightText: 2022 Carl Schwan <carlschwan@kde.org>
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <Akonadi/Item>
#include <QAbstractItemModel>
#include <QObject>
#include <QQmlEngine>

class ContactRepository;
class ContactListProxyModel;
class KJob;

namespace Akonadi
{
class Collection;
}

class ContactManager : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    /// Model for getting the contact collections available for the mainDrawer
    Q_PROPERTY(QAbstractItemModel *contactCollections READ contactCollections CONSTANT)

    /// Model containing the contacts from the selected collection
    Q_PROPERTY(ContactListProxyModel *filteredContacts READ filteredContacts CONSTANT)
    Q_PROPERTY(bool showBirthdays READ showBirthdays WRITE setShowBirthdays NOTIFY showBirthdaysChanged)
public:
    static ContactManager *create(QQmlEngine *, QJSEngine *)
    {
        static ContactManager instance;
        QQmlEngine::setObjectOwnership(&instance, QQmlEngine::CppOwnership);
        return &instance;
    }
    explicit ContactManager(QObject *parent = nullptr);
    ~ContactManager() override;
    QAbstractItemModel *contactCollections() const;
    ContactListProxyModel *filteredContacts() const;
    bool showBirthdays() const;
    void setShowBirthdays(bool enabled);

    Q_INVOKABLE Akonadi::Item getItem(qint64 itemId);
    Q_INVOKABLE bool canChangeItem(qint64 itemId) const;
    Q_INVOKABLE qint64 selectedCollectionId() const;
    Q_INVOKABLE void setContactFilter(const QString &filter);

    Q_INVOKABLE void setCollectionColor(Akonadi::Collection collection, const QColor &color);
    Q_INVOKABLE KJob *deleteItem(const Akonadi::Item &item);
    Q_INVOKABLE void moveItemToCollection(const Akonadi::Item &item, const Akonadi::Collection &destination);
    Q_INVOKABLE void updateAllCollections();
    Q_INVOKABLE void updateCollection(const Akonadi::Collection &collection);
    Q_INVOKABLE void deleteCollection(const Akonadi::Collection &collection);
    Q_INVOKABLE QVariantMap getCollectionDetails(const Akonadi::Collection &collection);

Q_SIGNALS:
    void errorOccurred(const QString &errorOccurred);
    void showBirthdaysChanged();

private:
    ContactRepository *const m_repository;
};
