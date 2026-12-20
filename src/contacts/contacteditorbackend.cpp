// SPDX-FileCopyrightText: 2022 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "contacteditorbackend.h"
#include "addresseewrapper.h"
#include "attributes/contactmetadataattribute_p.h"
#include <Akonadi/CollectionDialog>
#include <Akonadi/CollectionFetchJob>
#include <Akonadi/ItemCreateJob>
#include <Akonadi/ItemModifyJob>
#include <Akonadi/ItemMoveJob>
#include <Akonadi/Monitor>
#include <Akonadi/Session>
#include <KLocalizedString>

ContactEditorBackend::ContactEditorBackend(QObject *parent)
    : QObject(parent)
    , m_mode(ContactEditorBackend::CreateMode)
{
}

ContactEditorBackend::~ContactEditorBackend() = default;

void ContactEditorBackend::setDefaultAddressBook(const Akonadi::Collection &addressbook)
{
    if (m_defaultAddressBook == addressbook) {
        return;
    }
    m_defaultAddressBook = addressbook;
    Q_EMIT collectionChanged();
}

void ContactEditorBackend::setCollectionId(const qint64 collectionId)
{
    if (m_defaultAddressBook.id() == collectionId) {
        return;
    }
    m_defaultAddressBook.setId(collectionId);
    Q_EMIT collectionChanged();
}

AddresseeWrapper *ContactEditorBackend::contact()
{
    if (m_addressee) {
        return m_addressee;
    }

    m_addressee = new AddresseeWrapper(this);
    Q_EMIT contactChanged();
    return m_addressee;
}

ContactEditorBackend::Mode ContactEditorBackend::mode() const
{
    return m_mode;
}

void ContactEditorBackend::setMode(ContactEditorBackend::Mode mode)
{
    if (m_mode == mode) {
        return;
    }
    m_mode = mode;
    Q_EMIT modeChanged();
}

Akonadi::Item ContactEditorBackend::item() const
{
    return m_item;
}

void ContactEditorBackend::setItem(const Akonadi::Item &item)
{
    m_item = item;
    Q_EMIT itemChanged();

    fetchItem();

    setupMonitor();
    m_monitor->setItemMonitored(item);
}

void ContactEditorBackend::setupMonitor()
{
    delete m_monitor;
    m_monitor = new Akonadi::Monitor;
    m_monitor->setObjectName(QLatin1StringView("ContactEditorMonitor"));
    m_monitor->ignoreSession(Akonadi::Session::defaultSession());

    connect(m_monitor, &Akonadi::Monitor::itemChanged, this, [this](const Akonadi::Item &item, const QSet<QByteArray> &) {
        m_item = item;
        Q_EMIT itemChangedExternally();
    });
}

void ContactEditorBackend::fetchItem()
{
    const int loadId = ++m_loadId;
    m_contactLoaded = false;

    auto job = new Akonadi::ItemFetchJob(m_item, this);
    job->fetchScope().fetchFullPayload();
    job->fetchScope().fetchAttribute<ContactMetaDataAttribute>();
    job->fetchScope().setAncestorRetrieval(Akonadi::ItemFetchScope::Parent);

    connect(job, &Akonadi::ItemFetchJob::result, this, [this, loadId](KJob *job) {
        itemFetchDone(job, loadId);
    });
}

void ContactEditorBackend::itemFetchDone(KJob *job, int loadId)
{
    if (loadId != m_loadId) {
        // A newer load has started
        return;
    }

    if (job->error() != KJob::NoError) {
        Q_EMIT errorOccured(job->errorString());
        return;
    }

    auto fetchJob = qobject_cast<Akonadi::ItemFetchJob *>(job);
    if (!fetchJob) {
        return;
    }

    if (fetchJob->items().isEmpty()) {
        Q_EMIT errorOccured(i18n("The contact could not be found."));
        return;
    }

    const Akonadi::Item item = fetchJob->items().at(0);
    m_item = item;

    setReadOnly(false);
    if (m_mode == ContactEditorBackend::EditMode) {
        // if in edit mode we have to fetch the parent collection to find out
        // about the modify rights of the item

        // Hand over the fetched item: the monitor can replace m_item meanwhile, by one without payload
        auto collectionFetchJob = new Akonadi::CollectionFetchJob(item.parentCollection(), Akonadi::CollectionFetchJob::Base, this);
        this->connect(collectionFetchJob, &Akonadi::CollectionFetchJob::result, this, [this, item, loadId](KJob *job) {
            parentCollectionFetchDone(job, item, loadId);
        });
    } else {
        loadContact(item);
    }
    Q_EMIT itemChanged();
}

void ContactEditorBackend::parentCollectionFetchDone(KJob *job, const Akonadi::Item &item, int loadId)
{
    if (loadId != m_loadId) {
        // A newer load has started
        return;
    }

    if (job->error()) {
        Q_EMIT errorOccured(job->errorString());
        return;
    }

    auto fetchJob = qobject_cast<Akonadi::CollectionFetchJob *>(job);
    if (!fetchJob) {
        return;
    }

    if (fetchJob->collections().isEmpty()) {
        Q_EMIT errorOccured(i18n("The contact address book could not be found."));
        return;
    }

    const Akonadi::Collection parentCollection = fetchJob->collections().at(0);
    if (parentCollection.isValid()) {
        setReadOnly(!(parentCollection.rights() & Akonadi::Collection::CanChangeItem));
        m_defaultAddressBook = parentCollection;
        Q_EMIT collectionChanged();
    }

    loadContact(item);
}

void ContactEditorBackend::loadContact(const Akonadi::Item &item)
{
    if (!item.hasPayload<KContacts::Addressee>()) {
        Q_EMIT errorOccured(i18n("The contact could not be loaded."));
        return;
    }

    m_contactMetaData.load(item);
    contact()->setDisplayType((AddresseeWrapper::DisplayType)m_contactMetaData.displayNameMode());
    contact()->setAddressee(item.payload<KContacts::Addressee>());
    m_contactLoaded = true;
    Q_EMIT contactChanged();
}

qint64 ContactEditorBackend::collectionId() const
{
    return m_defaultAddressBook.id();
}

void ContactEditorBackend::saveContactInAddressBook()
{
    if (m_saving) {
        return;
    }

    if (!m_addressee || (m_mode == EditMode && !m_contactLoaded)) {
        Q_EMIT errorOccured(i18n("The contact is not loaded yet."));
        return;
    }

    if (m_mode == EditMode) {
        if (!m_item.isValid() || m_readOnly) {
            Q_EMIT errorOccured(m_readOnly ? i18n("The contact is read-only.") : i18n("The contact is no longer available."));
            return;
        }
        if (m_defaultAddressBook.id() != m_item.parentCollection().id()
            && (!(m_defaultAddressBook.rights() & Akonadi::Collection::CanCreateItem)
                || !m_defaultAddressBook.contentMimeTypes().contains(KContacts::Addressee::mimeType()))) {
            Q_EMIT errorOccured(i18n("The selected address book cannot store contacts."));
            return;
        }

        auto addressee = m_addressee->addressee();

        storeContact(addressee, m_contactMetaData);

        m_contactMetaData.store(m_item);

        m_item.setPayload<KContacts::Addressee>(addressee);

        m_saving = true;
        Q_EMIT savingChanged();
        auto job = new Akonadi::ItemModifyJob(m_item, this);
        connect(job, &Akonadi::ItemModifyJob::result, this, [this](KJob *job) {
            if (job->error() || m_defaultAddressBook.id() == m_item.parentCollection().id()) {
                storeDone(job);
                return;
            }

            auto moveJob = new Akonadi::ItemMoveJob(m_item, m_defaultAddressBook, this);
            connect(moveJob, &KJob::result, this, [this, moveJob](KJob *) {
                if (!moveJob->error()) {
                    m_item.setParentCollection(m_defaultAddressBook);
                }
                storeDone(moveJob);
            });
        });
    } else if (m_mode == CreateMode) {
        if (!m_defaultAddressBook.isValid()) {
            Q_EMIT errorOccured(i18n("No address book selected."));
            return;
        }

        KContacts::Addressee addr(m_addressee->addressee());
        storeContact(addr, m_contactMetaData);

        Akonadi::Item item;
        item.setPayload<KContacts::Addressee>(addr);
        item.setMimeType(KContacts::Addressee::mimeType());

        m_contactMetaData.store(item);

        m_saving = true;
        Q_EMIT savingChanged();
        auto job = new Akonadi::ItemCreateJob(item, m_defaultAddressBook, this);
        connect(job, &Akonadi::ItemCreateJob::result, this, [this](KJob *job) {
            storeDone(job);
        });
    }
}

void ContactEditorBackend::storeDone(KJob *job)
{
    m_saving = false;
    Q_EMIT savingChanged();

    if (job->error() != KJob::NoError) {
        Q_EMIT errorOccured(job->errorString());
        return;
    }

    if (m_mode == EditMode) {
        Q_EMIT contactStored(m_item);
    } else if (m_mode == CreateMode) {
        Q_EMIT contactStored(static_cast<Akonadi::ItemCreateJob *>(job)->item());
    }
    Q_EMIT finished();
}

void ContactEditorBackend::storeContact(KContacts::Addressee &contact, ContactMetaData &metaData) const
{
    // TODO custom fields group description support
    // metaData.setCustomFieldDescriptions(d->mCustomFieldsWidget->localCustomFieldDescriptions());
    Q_UNUSED(contact)

    metaData.setDisplayNameMode(m_addressee->displayType());
}

bool ContactEditorBackend::isReadOnly() const
{
    return m_readOnly;
}

bool ContactEditorBackend::saving() const
{
    return m_saving;
}
void ContactEditorBackend::setReadOnly(bool isReadOnly)
{
    if (m_readOnly == isReadOnly) {
        return;
    }
    m_readOnly = isReadOnly;
    Q_EMIT isReadOnlyChanged();
}

#include "moc_contacteditorbackend.cpp"
