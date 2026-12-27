// SPDX-FileCopyrightText: 2024 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "mailactions.h"
#include "abstractmailmodel.h"
#include "composerhelper.h"
#include "mailkernel.h"
#include "merkuro_mail_debug.h"

#include <Akonadi/EntityTreeModel>
#include <Akonadi/ErrorAttribute>
#include <Akonadi/ItemCopyJob>
#include <Akonadi/ItemDeleteJob>
#include <Akonadi/ItemFetchJob>
#include <Akonadi/ItemFetchScope>
#include <Akonadi/ItemModifyJob>
#include <Akonadi/ItemMoveJob>
#include <Akonadi/MessageFlags>
#include <Akonadi/MessageStatus>
#include <Akonadi/SpecialMailCollections>
#include <KIdentityManagementCore/IdentityManager>
#include <KMime/Message>

#include <KAuthorized>
#include <KDescendantsProxyModel>
#include <KLocalizedString>
#include <KWindowSystem>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>

#if __has_include(<KWaylandExtras>)
#include <KWaylandExtras>
#define MERKURO_HAVE_KWAYLANDEXTRAS
#endif

#include <akonadi/dispatchmodeattribute.h>
#include <memory>
#include <utility>

using namespace Qt::StringLiterals;

namespace
{
// An invalid index stands for both ends of the tree.
QModelIndex indexBelow(const QAbstractItemModel *model, const QModelIndex &index)
{
    if (model->rowCount(index) > 0) {
        return model->index(0, 0, index);
    }
    for (auto ancestor = index; ancestor.isValid(); ancestor = ancestor.parent()) {
        if (const auto sibling = ancestor.siblingAtRow(ancestor.row() + 1); sibling.isValid()) {
            return sibling;
        }
    }
    return {};
}

QModelIndex indexAbove(const QAbstractItemModel *model, const QModelIndex &index)
{
    if (index.isValid() && index.row() == 0) {
        return index.parent();
    }
    auto above = index.isValid() ? index.siblingAtRow(index.row() - 1) : QModelIndex();
    while (const auto count = model->rowCount(above)) {
        above = model->index(count - 1, 0, above);
    }
    return above;
}

bool isUnread(const QModelIndex &index)
{
    Akonadi::MessageStatus status;
    status.setStatusFromFlags(index.data(Akonadi::EntityTreeModel::ItemRole).value<Akonadi::Item>().flags());
    return !status.isRead();
}
}

MailActions::MailActions(QObject *parent)
    : QObject(parent)
{
}

QItemSelectionModel *MailActions::selectionModel() const
{
    return m_selectionModel;
}

void MailActions::setSelectionModel(QItemSelectionModel *selectionModel)
{
    if (selectionModel == m_selectionModel) {
        return;
    }

    if (m_selectionModel) {
        disconnect(m_selectionModel, &QItemSelectionModel::selectionChanged, this, nullptr);
        disconnect(m_selectionModel, &QItemSelectionModel::currentChanged, this, nullptr);
    }

    m_selectionModel = selectionModel;
    Q_EMIT selectionModelChanged();

    setActionState();

    if (m_selectionModel) {
        connect(m_selectionModel, &QItemSelectionModel::selectionChanged, this, [this](const QItemSelection &selected, const QItemSelection &deselected) {
            Q_UNUSED(selected);
            Q_UNUSED(deselected);
            setActionState();
        });
        connect(m_selectionModel, &QItemSelectionModel::currentChanged, this, [this](const QModelIndex &selected, const QModelIndex &deselected) {
            Q_UNUSED(selected);
            Q_UNUSED(deselected);
            setActionState();
        });
    }
}

Akonadi::Item MailActions::item() const
{
    return m_item;
}

void MailActions::setItem(const Akonadi::Item &item)
{
    if (m_item == item) {
        return;
    }
    m_item = item;
    Q_EMIT itemChanged();
    setActionState();
}

void MailActions::unsetItem()
{
    m_item = {};
    Q_EMIT itemChanged();
    setActionState();
}

MailApplication *MailActions::mailApplication() const
{
    return m_mailApplication;
}

QList<Akonadi::Item> MailActions::selectionToItems() const
{
    if (m_item.isValid()) {
        return {m_item};
    }

    auto indexes = m_selectionModel->selectedIndexes();
    indexes << m_selectionModel->currentIndex();
    QList<Akonadi::Item> items;
    for (const auto &index : std::as_const(indexes)) {
        if (!index.isValid()) {
            continue;
        }

        const auto item = index.data(Akonadi::EntityTreeModel::ItemRole).value<Akonadi::Item>();
        if (!items.contains(item)) {
            items << item;
        }
    }
    return items;
}

int MailActions::nextUnreadRow(int row)
{
    return findUnreadRow(row, indexBelow);
}

int MailActions::previousUnreadRow(int row)
{
    return findUnreadRow(row, indexAbove);
}

int MailActions::findUnreadRow(int row, QModelIndex (*advance)(const QAbstractItemModel *, const QModelIndex &))
{
    const auto proxy = m_selectionModel ? qobject_cast<KDescendantsProxyModel *>(m_selectionModel->model()) : nullptr;
    if (!proxy || !proxy->sourceModel()) {
        return -1;
    }

    const auto model = proxy->sourceModel();
    auto index = advance(model, proxy->mapToSource(proxy->index(row, 0)));
    while (index.isValid() && !isUnread(index)) {
        index = advance(model, index);
    }
    if (!index.isValid()) {
        return -1;
    }

    QModelIndexList ancestors;
    for (auto parent = index.parent(); parent.isValid(); parent = parent.parent()) {
        ancestors.prepend(parent);
    }
    for (const auto &ancestor : std::as_const(ancestors)) {
        proxy->expandSourceIndex(ancestor);
    }
    return proxy->mapFromSource(index).row();
}

void MailActions::setMailApplication(MailApplication *mailApplication)
{
    if (mailApplication == m_mailApplication) {
        return;
    }
    Q_ASSERT(!m_mailApplication); // should only be set once
    m_mailApplication = mailApplication;
    Q_EMIT mailApplicationChanged();

    m_markReadAction = mailApplication->action("mark_read"_L1);
    connect(m_markReadAction, &QAction::triggered, this, [this] {
        setReadState(true);
    });

    m_markUnreadAction = mailApplication->action("mark_unread"_L1);
    connect(m_markUnreadAction, &QAction::triggered, this, [this] {
        setReadState(false);
    });

    m_markImportantAction = mailApplication->action("mark_important"_L1);
    connect(m_markImportantAction, &QAction::triggered, this, &MailActions::setImportantState);

    m_mailTrashAction = mailApplication->action("mail_trash"_L1);
    connect(m_mailTrashAction, &QAction::triggered, this, &MailActions::slotTrash);

    m_mailDeleteAction = mailApplication->action("mail_delete"_L1);
    connect(m_mailDeleteAction, &QAction::triggered, this, &MailActions::slotDelete);

    m_mailSaveAsAction = mailApplication->action("mail_save_as"_L1);
    connect(m_mailSaveAsAction, &QAction::triggered, this, [this] {
        const auto index = m_selectionModel->currentIndex();
        if (!index.isValid()) {
            return;
        }
        auto item = index.data(Akonadi::EntityTreeModel::ItemRole).value<Akonadi::Item>();
        Q_EMIT mailSaveAs(item);
    });

    m_mailMoveToAction = mailApplication->action("mail_move_to"_L1);
    connect(m_mailMoveToAction, &QAction::triggered, this, [this] {
        const auto items = selectionToItems();
        if (!items.isEmpty()) {
            Q_EMIT moveToRequested(items);
        }
    });

    m_mailCopyToAction = mailApplication->action("mail_copy_to"_L1);
    connect(m_mailCopyToAction, &QAction::triggered, this, [this] {
        const auto items = selectionToItems();
        if (!items.isEmpty()) {
            Q_EMIT copyToRequested(items);
        }
    });

    m_mailReplyAction = mailApplication->action("mail_reply"_L1);
    connect(m_mailReplyAction, &QAction::triggered, this, [this] {
        const auto items = selectionToItems();
        if (!items.isEmpty()) {
            replyToSender(items.first());
        }
    });

    m_mailReplyAllAction = mailApplication->action("mail_reply_all"_L1);
    connect(m_mailReplyAllAction, &QAction::triggered, this, [this] {
        const auto items = selectionToItems();
        if (!items.isEmpty()) {
            replyToAll(items.first());
        }
    });

    m_mailForwardAction = mailApplication->action("mail_forward"_L1);
    connect(m_mailForwardAction, &QAction::triggered, this, [this] {
        const auto items = selectionToItems();
        if (!items.isEmpty()) {
            forward(items.first());
        }
    });

    m_sendNowAction = mailApplication->action("send_now"_L1);
    connect(m_sendNowAction, &QAction::triggered, this, &MailActions::slotSendNow);

    m_mailRescheduleAction = mailApplication->action("mail_reschedule"_L1);
    connect(m_mailRescheduleAction, &QAction::triggered, this, [this] {
        const auto index = m_selectionModel->currentIndex();
        if (!index.isValid()) {
            return;
        }
        auto item = index.data(Akonadi::EntityTreeModel::ItemRole).value<Akonadi::Item>();
        Q_EMIT mailRescheduleRequested(item);
    });

    setActionState();
}

void MailActions::setActionState()
{
    if (!m_selectionModel || !m_mailApplication) {
        return;
    }

    bool allRead = true;
    bool allUnread = true;
    bool allImportant = true;
    bool allUnimportant = true;
    bool allInTrash = true;
    bool allQueued = true;

    const auto items = selectionToItems();
    for (const auto &item : items) {
        Akonadi::MessageStatus state;
        state.setStatusFromFlags(item.flags());

        allRead = allRead && state.isRead();
        allUnread = allUnread && !state.isRead();
        allImportant = allImportant && state.isImportant();
        allUnimportant = allUnimportant && !state.isImportant();
        allInTrash = allInTrash && MailKernel::self().isTrashCollection(item.parentCollection());
        allQueued = allQueued && state.isQueued() && MailKernel::self().isDraftOrOutboxCollection(item.parentCollection());
    }
    m_markReadAction->setEnabled(!allRead);
    m_markUnreadAction->setEnabled(!allUnread);
    m_markImportantAction->setChecked(allImportant);

    m_mailSaveAsAction->setVisible(items.size() == 1);
    m_mailDeleteAction->setVisible(allInTrash);
    m_mailTrashAction->setVisible(!allInTrash);
    m_sendNowAction->setVisible(!items.isEmpty() && allQueued);
    m_mailRescheduleAction->setVisible(allQueued && items.size() == 1);
}

void MailActions::modifyStatus(const std::function<Akonadi::MessageStatus(Akonadi::MessageStatus)> &f)
{
    Q_ASSERT(m_selectionModel);

    const auto items = selectionToItems();
    for (const auto &item : items) {
        Akonadi::MessageStatus state;
        state.setStatusFromFlags(item.flags());

        const auto newState = f(state);

        if (state != newState) {
            auto newItem = item;
            newItem.setFlags(newState.statusFlags());
            auto job = new Akonadi::ItemModifyJob(newItem, this);
            job->disableRevisionCheck();
            job->setIgnorePayload(true);
            connect(job, &Akonadi::ItemModifyJob::result, this, [this](KJob *job) {
                if (job->error()) {
                    Q_EMIT m_mailApplication->errorOccurred(job->errorText());
                }
            });
            job->start();
        }
    }
}

void MailActions::setReadState(bool isRead)
{
    modifyStatus([isRead](Akonadi::MessageStatus status) -> Akonadi::MessageStatus {
        status.setRead(isRead);
        return status;
    });
}

void MailActions::setImportantState(bool isImportant)
{
    modifyStatus([isImportant](Akonadi::MessageStatus status) -> Akonadi::MessageStatus {
        status.setImportant(isImportant);
        return status;
    });
}

void MailActions::slotTrash()
{
    const auto items = selectionToItems();

    QHash<Akonadi::Collection, Akonadi::Item::List> itemCollections;
    for (const auto &item : items) {
        const auto collection = item.parentCollection();
        auto trash = MailKernel::self().trashCollectionFor(collection);
        if (!trash.isValid()) {
            trash = Akonadi::SpecialMailCollections::self()->defaultCollection(Akonadi::SpecialMailCollections::Trash);
        }

        // we might be in a search model and have results in multiple resources
        itemCollections[trash] << item;
    }

    for (const auto &[trash, items] : itemCollections.asKeyValueRange()) {
        auto job = new Akonadi::ItemMoveJob(items, trash);
        connect(job, &KJob::result, this, [this](KJob *job) {
            if (job->error()) {
                Q_EMIT m_mailApplication->errorOccurred(job->errorText());
            }
        });
    }
}

void MailActions::slotDelete()
{
    const auto items = selectionToItems();

    for (const auto &item : items) {
        auto job = new Akonadi::ItemDeleteJob(item);
        connect(job, &KJob::result, this, [this](KJob *job) {
            if (job->error()) {
                Q_EMIT m_mailApplication->errorOccurred(job->errorText());
            }
        });
    }
}

void MailActions::moveTo(const QList<Akonadi::Item> &items, const Akonadi::Collection &destination)
{
    if (!(destination.rights() & Akonadi::Collection::CanCreateItem)) {
        qCWarning(MERKURO_MAIL_LOG) << "Unable to move items to unwritable location" << destination;
        return;
    }

    auto job = new Akonadi::ItemMoveJob(items, destination);
    connect(job, &KJob::result, this, [this](KJob *job) {
        if (job->error()) {
            Q_EMIT m_mailApplication->errorOccurred(job->errorText());
        }
    });
}

void MailActions::replyToSender(const Akonadi::Item &item)
{
    prepareComposer(item, false);
}

void MailActions::replyToAll(const Akonadi::Item &item)
{
    prepareComposer(item, false, true);
}

void MailActions::forward(const Akonadi::Item &item)
{
    prepareComposer(item, true);
}

void MailActions::createCalendarEntry(const Akonadi::Item &item, bool todo, QWindow *window)
{
    if (!item.hasPayload<std::shared_ptr<KMime::Message>>()) {
        return;
    }
    const auto message = item.payload<std::shared_ptr<KMime::Message>>();
    if (!message) {
        return;
    }

    auto openEditor = [this, message, todo](const QString &token) {
        QString error;
        auto description = ComposerHelper::bodyText(*message, error);
        if (!error.isEmpty()) {
            if (m_mailApplication) {
                Q_EMIT m_mailApplication->errorOccurred(error);
            }
            return;
        }
        const auto subject = std::as_const(*message).subject();
        auto summary = subject ? subject->asUnicodeString() : QString();
        // D-Bus strings cannot contain NUL characters.
        summary.remove(QChar::Null);
        description.remove(QChar::Null);

        auto request =
            QDBusMessage::createMethodCall(u"org.kde.merkuro.calendar.Editor"_s, u"/Calendar"_s, u"org.kde.calendar.Calendar"_s, u"openIncidenceEditor"_s);
        request.setArguments({todo, summary, description, token});
        auto watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(request), this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *watcher) {
            if (watcher->isError() && m_mailApplication) {
                Q_EMIT m_mailApplication->errorOccurred(i18nc("@info", "Could not open the calendar editor: %1", watcher->error().message()));
            }
            watcher->deleteLater();
        });
    };

#ifdef MERKURO_HAVE_KWAYLANDEXTRAS
    if (window && KWindowSystem::isPlatformWayland()) {
        KWaylandExtras::xdgActivationToken(window, KWaylandExtras::lastInputSerial(window), QString()).then(this, std::move(openEditor));
        return;
    }
#else
    Q_UNUSED(window)
#endif

    openEditor({});
}

void MailActions::prepareComposer(const Akonadi::Item &item, bool forward, bool replyAll)
{
    auto fetchJob = new Akonadi::ItemFetchJob(item, this);
    fetchJob->fetchScope().fetchFullPayload(true);
    connect(fetchJob, &Akonadi::ItemFetchJob::result, this, [this, forward, replyAll](KJob *job) {
        auto fetchJob = qobject_cast<Akonadi::ItemFetchJob *>(job);
        if (job->error()) {
            if (m_mailApplication) {
                Q_EMIT m_mailApplication->errorOccurred(job->errorText());
            }
            return;
        }
        if (fetchJob->items().isEmpty()) {
            return;
        }
        const auto fetchedItem = fetchJob->items().first();
        if (!fetchedItem.hasPayload<std::shared_ptr<KMime::Message>>()) {
            return;
        }
        const auto msg = fetchedItem.payload<std::shared_ptr<KMime::Message>>();

        if (!msg) {
            return;
        }
        const auto prepared =
            forward ? ComposerHelper::forward(*msg) : ComposerHelper::reply(*msg, MailKernel::self().identityManager()->allEmails(), replyAll);
        if (!prepared.error.isEmpty()) {
            if (m_mailApplication) {
                Q_EMIT m_mailApplication->errorOccurred(prepared.error);
            }
            return;
        }
        Q_EMIT composerRequested(prepared.to, prepared.cc, prepared.subject, prepared.body);
    });
}

void MailActions::copyTo(const QList<Akonadi::Item> &items, const Akonadi::Collection &destination)
{
    if (!(destination.rights() & Akonadi::Collection::CanCreateItem)) {
        qCWarning(MERKURO_MAIL_LOG) << "Unable to copy items to unwritable location" << destination;
        return;
    }

    auto job = new Akonadi::ItemCopyJob(items, destination);
    connect(job, &KJob::result, this, [this](KJob *job) {
        if (job->error()) {
            Q_EMIT m_mailApplication->errorOccurred(job->errorText());
        }
    });
}

void MailActions::slotSendNow()
{
    auto items = selectionToItems();

    for (auto &item : items) {
        // Same code as SendQueuedAction
        item.addAttribute(new Akonadi::DispatchModeAttribute); // defaults to Automatic
        if (item.hasAttribute<Akonadi::ErrorAttribute>()) {
            item.removeAttribute<Akonadi::ErrorAttribute>();
            item.clearFlag(Akonadi::MessageFlags::HasError);
        }

        auto job = new Akonadi::ItemModifyJob(item, this);
        connect(job, &KJob::result, this, [this](KJob *job) {
            if (job->error()) {
                Q_EMIT m_mailApplication->errorOccurred(job->errorText());
            }
        });
    }
}

#include "moc_mailactions.cpp"
