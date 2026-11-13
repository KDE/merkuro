/*
 *  SPDX-FileCopyrightText: 2025 Nicolas Fella <nicolas.fella@gmx.de>
 *
 *  SPDX-License-Identifier: LGPL-2.1-or-later
 */

#include "accountsmodel.h"

#include "merkuro_components_debug.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusReply>
#include <QGuiApplication>
#include <QVariantMap>

#include <KWindowSystem>

#if __has_include(<KWaylandExtras>)
#include <KWaylandExtras>
#define MERKURO_HAVE_KWAYLANDEXTRAS
#endif

using namespace Qt::Literals;

AccountsModel::AccountsModel(QObject *parent)
    : QAbstractListModel(parent)
{
    // register
    QDBusMessage rm =
        QDBusMessage::createMethodCall(u"org.kde.KOnlineAccounts"_s, u"/org/kde/KOnlineAccounts"_s, u"org.kde.KOnlineAccounts.Manager"_s, u"registerApp"_s);

    rm.setArguments({QGuiApplication::desktopFileName()}); // register each app individually in KOnlineAccounts
    QDBusConnection::sessionBus().call(rm);

    // watch for granted accounts
    bool ret = QDBusConnection::sessionBus().connect(u"org.kde.KOnlineAccounts"_s,
                                                     u"/org/kde/KOnlineAccounts"_s,
                                                     u"org.kde.KOnlineAccounts.Manager"_s,
                                                     u"accountAccessGranted"_s,
                                                     this,
                                                     SLOT(slotAccountCreationFinished(const QDBusObjectPath &, const QString &)));
    Q_ASSERT(ret);

    load();
}

void AccountsModel::load()
{
    if (!onlineAccountsAvailable()) {
        return;
    }

    m_accounts.clear();

    QDBusMessage msg =
        QDBusMessage::createMethodCall(u"org.kde.KOnlineAccounts"_s, u"/org/kde/KOnlineAccounts"_s, u"org.freedesktop.DBus.Properties"_s, u"Get"_s);

    msg.setArguments({u"org.kde.KOnlineAccounts.Manager"_s, u"accounts"_s});

    QDBusPendingReply<QDBusVariant> reply = QDBusConnection::sessionBus().asyncCall(msg);

    if (!reply.isValid()) {
        qCWarning(merkuro_components_LOG) << "Could not fetch accounts list" << reply.error().message();
    }
    const QList<QDBusObjectPath> accounts = qdbus_cast<QList<QDBusObjectPath>>(reply.value().variant());

    beginResetModel();

    for (const QDBusObjectPath &accountPath : accounts) {
        addFromDBus(accountPath);
    }

    endResetModel();
}

void AccountsModel::addFromDBus(const QDBusObjectPath &accountPath)
{
    QDBusMessage msg = QDBusMessage::createMethodCall(u"org.kde.KOnlineAccounts"_s, accountPath.path(), u"org.freedesktop.DBus.Properties"_s, u"GetAll"_s);
    msg.setArguments({u"org.kde.KOnlineAccounts.Account"_s});
    QDBusReply<QVariantMap> reply = QDBusConnection::sessionBus().call(msg);
    if (!reply.isValid()) {
        qCWarning(merkuro_components_LOG) << "Could not fetch account properties" << reply.error().message();
    }

    QVariantMap result = reply.value();

    const QString name = result[u"displayName"_s].toString();
    const QStringList types = result[u"types"_s].toStringList();
    const QString icon = result[u"icon"_s].toString();

    for (const QString &type : std::as_const(m_types)) {
        if (types.contains(type)) {
            m_accounts.append({
                .path = accountPath,
                .name = name,
                .icon = icon,
            });
        }
    }
}

QHash<int, QByteArray> AccountsModel::roleNames() const
{
    return {
        {Name, "name"},
        {Path, "path"},
        {IconName, "iconName"},
    };
}

int AccountsModel::rowCount(const QModelIndex & /*parent*/) const
{
    return m_accounts.size();
}

QVariant AccountsModel::data(const QModelIndex &index, int role) const
{
    switch (static_cast<Roles>(role)) {
    case Name:
        return m_accounts[index.row()].name;
    case Path:
        return m_accounts[index.row()].path.path();
    case IconName:
        return m_accounts[index.row()].icon;
    }

    return QVariant();
}

void AccountsModel::requestNew(QWindow *context)
{
    auto request = [this](const QString &windowHandle) {
        QDBusMessage m = QDBusMessage::createMethodCall(u"org.kde.KOnlineAccounts"_s,
                                                        u"/org/kde/KOnlineAccounts"_s,
                                                        u"org.kde.KOnlineAccounts.Manager"_s,
                                                        u"requestAccount"_s);
        m.setArguments({QStringList{m_types}, windowHandle});

        QDBusReply<void> reply = QDBusConnection::sessionBus().call(m);

        if (!reply.isValid()) {
            qCWarning(merkuro_components_LOG) << "Failed to request new account" << reply.error().message();
        }
    };

#ifdef MERKURO_HAVE_KWAYLANDEXTRAS
    if (KWindowSystem::isPlatformWayland()) {
        KWaylandExtras::exportWindow(context);
        connect(
            KWaylandExtras::self(),
            &KWaylandExtras::windowExported,
            this,
            [request](QWindow * /*window*/, const QString &handle) {
                request(handle);
            },
            Qt::SingleShotConnection);
        return;
    }
#endif

    if (KWindowSystem::isPlatformX11()) {
        request(QString::number(context->winId()));
    }
}

void AccountsModel::configure(QWindow *context, const QString &path)
{
    auto run = [path](const QString &token) {
        QDBusMessage m = QDBusMessage::createMethodCall(u"org.kde.KOnlineAccounts"_s, path, u"org.kde.KOnlineAccounts.Account"_s, u"configure"_s);
        m.setArguments({token});
        QDBusReply<void> reply = QDBusConnection::sessionBus().call(m);

        if (!reply.isValid()) {
            qCWarning(merkuro_components_LOG) << "Failed to configure account" << reply.error().message();
        }
    };

#ifdef MERKURO_HAVE_KWAYLANDEXTRAS
    if (KWindowSystem::isPlatformWayland()) {
        KWaylandExtras::xdgActivationToken(context, KWaylandExtras::lastInputSerial(context), QString()).then(this, [run](const QString &token) {
            run(token);
        });
        return;
    }
#endif

    run(QString());
}

void AccountsModel::slotAccountCreationFinished(const QDBusObjectPath &path, const QString & /*xdgActivationToken*/)
{
    beginInsertRows({}, m_accounts.size(), m_accounts.size());
    addFromDBus(path);
    endInsertRows();
}

QStringList AccountsModel::types() const
{
    return m_types;
}

void AccountsModel::setTypes(const QStringList &types)
{
    m_types = types;
    Q_EMIT typesChanged();

    load();
}

bool AccountsModel::onlineAccountsAvailable() const
{
    return QDBusConnection::sessionBus().interface()->isServiceRegistered(u"org.kde.KOnlineAccounts"_s);
}

#include "moc_accountsmodel.cpp"
