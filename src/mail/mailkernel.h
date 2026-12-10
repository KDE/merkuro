// SPDX-FileCopyrightText: 2023 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

#pragma once

#include <Akonadi/Collection>
#include <KSharedConfig>

namespace Akonadi
{
class AgentInstance;
class EntityTreeModel;
class Item;
class ChangeRecorder;
}

namespace KIdentityManagementCore
{
class IdentityManager;
}

/**
 * @short Central point of coordination in Merkuro Mail
 *
 * The MailKernel class represents the core of Merkuro Mail, where the different parts
 * come together and are coordinated. It is currently also the class which exports
 * Merkuro Mail's main D-BUS interfaces.
 *
 * The kernel is responsible for creating shared mail objects such as the identity manager.
 *
 * The kernel also creates an Akonadi Session, Monitor and EntityTreeModel. These
 * are shared so that other objects in Merkuro Mail have access to it. Having only one EntityTreeModel
 * instead of many reduces the overall communication with the Akonadi server.
 */
class MailKernel : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.pim.merkuro.mail")

public:
    static MailKernel &self();

    [[nodiscard]] Akonadi::EntityTreeModel *entityTreeModel() const;
    void initializeSpecialMailCollections();
    [[nodiscard]] Akonadi::Collection trashCollectionFor(const Akonadi::Collection &collection) const;
    [[nodiscard]] bool isTrashCollection(const Akonadi::Collection &collection) const;
    [[nodiscard]] static bool isDraft(const Akonadi::Item &item);
    [[nodiscard]] bool isDraftCollection(const Akonadi::Collection &collection) const;
    [[nodiscard]] bool isDraftOrOutboxCollection(const Akonadi::Collection &collection) const;

    [[nodiscard]] KIdentityManagementCore::IdentityManager *identityManager() const;
    [[nodiscard]] KSharedConfig::Ptr config() const;
    [[nodiscard]] Akonadi::ChangeRecorder *changeRecorder() const;

public Q_SLOTS:
    void slotInstanceStatusChanged(const Akonadi::AgentInstance &instance);

Q_SIGNALS:
    void errorOccurred(const QString &error);

private:
    explicit MailKernel(QObject *parent = nullptr);
    ~MailKernel() override;

    KSharedConfigPtr mConfig;
    KIdentityManagementCore::IdentityManager *const mIdentityManager = nullptr;
    Akonadi::ChangeRecorder *mChangeRecorder = nullptr;
    Akonadi::EntityTreeModel *mEntityTreeModel = nullptr;
};
