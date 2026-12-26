// SPDX-FileCopyrightText: 2018 Daniel Vrátil <dvratil@kde.org>
// SPDX-FileCopyrightText: 2023 Carl Schwan <carl@carlschwan.eu>
// SPDX-FileCopyrightText: 2024 Claudio Cambra <claudio.cambra@kde.org>
// SPDX-License-Identifier: GPL-2.0-or-later

#include "mailkernel.h"
#include "agentutil.h"

#include <Akonadi/AgentManager>
#include <Akonadi/ChangeRecorder>
#include <Akonadi/Collection>
#include <Akonadi/DispatchModeAttribute>
#include <Akonadi/EntityTreeModel>
#include <Akonadi/Item>
#include <Akonadi/ItemFetchScope>
#include <Akonadi/MessageFlags>
#include <Akonadi/MessageParts>
#include <Akonadi/Session>
#include <Akonadi/SpecialMailCollections>
#include <Akonadi/SpecialMailCollectionsDiscoveryJob>
#include <Akonadi/SpecialMailCollectionsRequestJob>

#include <KIdentityManagementCore/Identity>
#include <KIdentityManagementCore/IdentityManager>

#include <KLocalizedString>
#include <KMime/Message>
#include <KNotification>
#include <KSharedConfig>

#include <Libkdepim/ProgressManager>
#include <QString>
#include <algorithm>
#include <array>

using namespace Qt::Literals::StringLiterals;
MailKernel &MailKernel::self()
{
    static MailKernel instance;
    return instance;
}

MailKernel::MailKernel(QObject *parent)
    : QObject(parent)
    , mConfig(KSharedConfig::openConfig(u"merkuromailrc"_s))
    , mIdentityManager(new KIdentityManagementCore::IdentityManager(true, this))
{
    auto session = new Akonadi::Session("Merkuro Mail Kernel ETM", this);

    mChangeRecorder = new Akonadi::ChangeRecorder(this);
    mChangeRecorder->setSession(session);
    mChangeRecorder->setCollectionMonitored(Akonadi::Collection::root());
    mChangeRecorder->fetchCollectionStatistics(true);
    mChangeRecorder->collectionFetchScope().setIncludeStatistics(true);
    mChangeRecorder->fetchCollection(true);
    mChangeRecorder->setAllMonitored(true);
    mChangeRecorder->setMimeTypeMonitored(KMime::Message::mimeType());
    mChangeRecorder->setResourceMonitored("akonadi_search_resource", true);
    mChangeRecorder->itemFetchScope().fetchPayloadPart(Akonadi::MessagePart::Envelope);
    mChangeRecorder->itemFetchScope().setFetchModificationTime(false);
    mChangeRecorder->itemFetchScope().setFetchRemoteIdentification(false);
    mChangeRecorder->itemFetchScope().setFetchTags(true);
    mChangeRecorder->itemFetchScope().fetchAttribute<Akonadi::DispatchModeAttribute>(true);

    mEntityTreeModel = new Akonadi::EntityTreeModel(mChangeRecorder, this);
    mEntityTreeModel->setListFilter(Akonadi::CollectionFetchScope::Enabled);
    mEntityTreeModel->setItemPopulationStrategy(Akonadi::EntityTreeModel::LazyPopulation);
    connect(mEntityTreeModel, &Akonadi::EntityTreeModel::errorOccurred, this, &MailKernel::errorOccurred);

    connect(Akonadi::AgentManager::self(), &Akonadi::AgentManager::instanceStatusChanged, this, &MailKernel::slotInstanceStatusChanged);
    connect(Akonadi::AgentManager::self(), &Akonadi::AgentManager::instanceProgressChanged, this, [](const Akonadi::AgentInstance &instance) {
        const auto item = KPIM::ProgressManager::instance()->progressItem(instance.identifier());
        if (item && instance.progress() >= 0) {
            item->setProgress(instance.progress());
        }
    });
    connect(Akonadi::AgentManager::self(), &Akonadi::AgentManager::instanceRemoved, this, [](const Akonadi::AgentInstance &instance) {
        if (const auto item = KPIM::ProgressManager::instance()->progressItem(instance.identifier())) {
            item->setComplete();
        }
    });
}

MailKernel::~MailKernel() = default;

Akonadi::EntityTreeModel *MailKernel::entityTreeModel() const
{
    return mEntityTreeModel;
}

void MailKernel::initializeSpecialMailCollections()
{
    constexpr auto types = std::array{Akonadi::SpecialMailCollections::Inbox,
                                      Akonadi::SpecialMailCollections::Outbox,
                                      Akonadi::SpecialMailCollections::SentMail,
                                      Akonadi::SpecialMailCollections::Drafts,
                                      Akonadi::SpecialMailCollections::Trash,
                                      Akonadi::SpecialMailCollections::Templates};
    auto job = new Akonadi::SpecialMailCollectionsRequestJob(this);
    for (const auto type : types) {
        if (!Akonadi::SpecialMailCollections::self()->hasDefaultCollection(type)) {
            job->requestDefaultCollection(type);
        }
    }
    connect(job, &KJob::result, this, [this, types](KJob *job) {
        if (job->error()) {
            Q_EMIT errorOccurred(job->errorString());
            return;
        }
        for (const auto type : types) {
            const auto collection = Akonadi::SpecialMailCollections::self()->defaultCollection(type);
            if (collection.isValid() && !(collection.rights() & Akonadi::Collection::AllRights)) {
                Q_EMIT errorOccurred(i18n("You do not have read/write permission to your mail folders."));
                return;
            }
            Akonadi::SpecialMailCollections::self()->verifyI18nDefaultCollection(type);
        }
        auto discoveryJob = new Akonadi::SpecialMailCollectionsDiscoveryJob(this);
        discoveryJob->start();
    });
    job->start();
}

Akonadi::Collection MailKernel::trashCollectionFor(const Akonadi::Collection &collection) const
{
    if (!collection.isValid()) {
        return {};
    }
    const auto instance = Akonadi::AgentManager::self()->instance(collection.resource());
    return Akonadi::SpecialMailCollections::self()->collection(Akonadi::SpecialMailCollections::Trash, instance);
}

bool MailKernel::isTrashCollection(const Akonadi::Collection &collection) const
{
    if (Akonadi::SpecialMailCollections::specialCollectionType(collection) == Akonadi::SpecialMailCollections::Trash) {
        return true;
    }
    for (const auto &agent : AgentUtil::mailAgents()) {
        if (Akonadi::SpecialMailCollections::self()->collection(Akonadi::SpecialMailCollections::Trash, agent) == collection) {
            return true;
        }
    }
    return false;
}

bool MailKernel::isDraft(const Akonadi::Item &item)
{
    if (!item.isValid() || item.hasFlag(Akonadi::MessageFlags::Queued)) {
        return false;
    }
    const auto flags = item.flags();
    if (std::ranges::any_of(flags, [](const QByteArray &flag) {
            return flag.compare("\\Draft", Qt::CaseInsensitive) == 0;
        })) {
        return true;
    }
    const auto parent = item.parentCollection();
    const auto collection = parent.isValid() ? parent : Akonadi::Collection(item.storageCollectionId());
    return collection.isValid() && self().isDraftCollection(collection);
}

bool MailKernel::isDraftOrOutboxCollection(const Akonadi::Collection &collection) const
{
    const auto type = Akonadi::SpecialMailCollections::specialCollectionType(collection);
    return type == Akonadi::SpecialMailCollections::Outbox
        || (collection.isValid() && collection == Akonadi::SpecialMailCollections::self()->defaultCollection(Akonadi::SpecialMailCollections::Outbox))
        || isDraftCollection(collection);
}

bool MailKernel::isDraftCollection(const Akonadi::Collection &collection) const
{
    if (!collection.isValid()) {
        return false;
    }
    const auto specialCollections = Akonadi::SpecialMailCollections::self();
    if (Akonadi::SpecialMailCollections::specialCollectionType(collection) == Akonadi::SpecialMailCollections::Drafts
        || collection == specialCollections->defaultCollection(Akonadi::SpecialMailCollections::Drafts)) {
        return true;
    }
    for (const auto &agent : AgentUtil::mailAgents()) {
        if (collection == specialCollections->collection(Akonadi::SpecialMailCollections::Drafts, agent)) {
            return true;
        }
    }
    const auto id = QString::number(collection.id());
    if (mIdentityManager) {
        const auto end = mIdentityManager->end();
        for (auto it = mIdentityManager->begin(); it != end; ++it) {
            if (it->drafts() == id) {
                return true;
            }
        }
    }
    return false;
}

KIdentityManagementCore::IdentityManager *MailKernel::identityManager() const
{
    return mIdentityManager;
}

KSharedConfig::Ptr MailKernel::config() const
{
    return mConfig;
}

Akonadi::ChangeRecorder *MailKernel::changeRecorder() const
{
    return mChangeRecorder;
}

void MailKernel::slotInstanceStatusChanged(const Akonadi::AgentInstance &instance)
{
    const auto isMailInstance = instance.identifier() == QLatin1StringView("akonadi_mailfilter_agent") || AgentUtil::mailAgents().contains(instance);

    if (!isMailInstance) {
        return;
    }

    const auto progressManager = KPIM::ProgressManager::instance();
    auto progress = progressManager->progressItem(instance.identifier());

    if (instance.status() != Akonadi::AgentInstance::Running && progress) {
        progress->setComplete();
    }

    // TODO: Crypto stuff
    if (instance.status() == Akonadi::AgentInstance::Running) {
        if (progress) {
            progress->setStatus(instance.statusMessage());
            return;
        }
        progress =
            progressManager->createProgressItem(nullptr, instance.identifier(), instance.name(), instance.statusMessage(), true, KPIM::ProgressItem::Unknown);
        progress->setTypeProgressItem(0);
        progress->setProperty("AgentIdentifier", instance.identifier());
        connect(progress, &KPIM::ProgressItem::progressItemCanceled, this, [instance] {
            instance.abortCurrentTask();
        });
    } else if (instance.status() == Akonadi::AgentInstance::Broken) {
        const QString summary = i18n("Resource %1 is broken.\n%2", instance.name(), instance.statusMessage());
        KNotification::event(u"akonadi-resource-broken"_s, {}, summary, u"merkuro-mail"_s, KNotification::CloseOnTimeout);
    }
}

#include "moc_mailkernel.cpp"
