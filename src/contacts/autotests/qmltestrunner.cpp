// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@schwan.eu>
// SPDX-License-Identifier: LGPL-2.1-or-later

#define TRANSLATION_DOMAIN "merkuro"

#include <Akonadi/CollectionFetchJob>
#include <Akonadi/ItemCreateJob>
#include <Akonadi/ItemFetchJob>
#include <Akonadi/ItemFetchScope>
#include <Akonadi/ItemModifyJob>
#include <Akonadi/Session>
#include <KContacts/Addressee>
#include <KJob>
#include <KLocalizedQmlContext>
#include <QQmlContext>
#include <QQmlEngine>
#include <QTimer>
#include <QtQuickTest/quicktest.h>

class ContactTestItemProvider : public QObject
{
    Q_OBJECT
    Q_PROPERTY(Akonadi::Item item READ item NOTIFY itemChanged)
    Q_PROPERTY(Akonadi::Item readOnlyItem READ readOnlyItem NOTIFY readOnlyItemChanged)

public:
    Akonadi::Item item() const
    {
        return m_item;
    }

    Akonadi::Item readOnlyItem() const
    {
        return m_readOnlyItem;
    }

    // Looks up the contact of the read-only address book in the test data
    void fetchReadOnlyContact()
    {
        auto job = new Akonadi::CollectionFetchJob(Akonadi::Collection::root(), Akonadi::CollectionFetchJob::Recursive);
        connect(job, &KJob::result, this, [this, job] {
            for (const auto &collection : job->collections()) {
                if (collection.name() != QStringLiteral("Read-only Contacts")) {
                    continue;
                }

                auto itemJob = new Akonadi::ItemFetchJob(collection);
                connect(itemJob, &KJob::result, this, [this, itemJob] {
                    for (const auto &item : itemJob->items()) {
                        if (item.mimeType() == KContacts::Addressee::mimeType()) {
                            m_readOnlyItem = item;
                            Q_EMIT readOnlyItemChanged();
                            return;
                        }
                    }
                    QTimer::singleShot(100, this, &ContactTestItemProvider::fetchReadOnlyContact);
                });
                return;
            }
            QTimer::singleShot(100, this, &ContactTestItemProvider::fetchReadOnlyContact);
        });
    }

    Q_INVOKABLE void createContact()
    {
        auto job = new Akonadi::CollectionFetchJob(Akonadi::Collection::root(), Akonadi::CollectionFetchJob::Recursive);
        connect(job, &KJob::result, this, [this](KJob *job) {
            const auto fetchJob = qobject_cast<Akonadi::CollectionFetchJob *>(job);
            if (!fetchJob) {
                Q_EMIT errorOccurred(QStringLiteral("Failed to fetch contact collections"));
                return;
            }

            for (const auto &collection : fetchJob->collections()) {
                if (collection.name() != QStringLiteral("Contacts")) {
                    continue;
                }

                KContacts::Addressee addressee;
                addressee.setFormattedName(QStringLiteral("QML Editor Test Contact"));
                Akonadi::Item item;
                item.setMimeType(KContacts::Addressee::mimeType());
                item.setPayload(addressee);
                auto itemJob = new Akonadi::ItemCreateJob(item, collection);
                connect(itemJob, &KJob::result, this, [this](KJob *job) {
                    const auto createJob = qobject_cast<Akonadi::ItemCreateJob *>(job);
                    if (!createJob || createJob->error()) {
                        Q_EMIT errorOccurred(QStringLiteral("Failed to create the test contact"));
                        return;
                    }
                    m_item = createJob->item();
                    Q_EMIT itemChanged();
                });
                return;
            }
            QTimer::singleShot(100, this, &ContactTestItemProvider::createContact);
        });
    }

    // Modifies on a non-default Session so a ContactEditorBackend watching this
    // item (which ignores its own default-session changes) sees it as external.
    Q_INVOKABLE void modifyItemNoteExternally(const Akonadi::Item &item, const QString &note)
    {
        static auto externalSession = new Akonadi::Session("merkuro-contact-qmltest-external-session");

        // The editor's item has no payload once its monitor has reported a change
        auto fetchJob = new Akonadi::ItemFetchJob(item, externalSession);
        fetchJob->fetchScope().fetchFullPayload();
        connect(fetchJob, &KJob::result, this, [this, fetchJob, note](KJob *) {
            if (fetchJob->error() || fetchJob->items().isEmpty()) {
                Q_EMIT errorOccurred(QStringLiteral("Failed to fetch the test contact: ") + fetchJob->errorString());
                return;
            }

            auto item = fetchJob->items().at(0);
            auto addressee = item.payload<KContacts::Addressee>();
            addressee.setNote(note);
            item.setPayload(addressee);

            auto modifyJob = new Akonadi::ItemModifyJob(item, externalSession);
            connect(modifyJob, &KJob::result, this, [this, modifyJob](KJob *) {
                if (modifyJob->error()) {
                    Q_EMIT errorOccurred(QStringLiteral("Failed to modify the test contact externally: ") + modifyJob->errorString());
                    return;
                }
                Q_EMIT itemModifiedExternally(modifyJob->item().revision());
            });
        });
    }

    Q_INVOKABLE qint64 id(const Akonadi::Item &item) const
    {
        return item.id();
    }

    Q_INVOKABLE int revision(const Akonadi::Item &item) const
    {
        return item.revision();
    }

    Q_INVOKABLE void checkItemExists(const Akonadi::Item &item)
    {
        auto job = new Akonadi::ItemFetchJob(item);
        connect(job, &KJob::result, this, [this](KJob *job) {
            const auto fetchJob = qobject_cast<Akonadi::ItemFetchJob *>(job);
            Q_EMIT itemExistenceChecked(!job->error() && fetchJob && !fetchJob->items().isEmpty());
        });
    }

Q_SIGNALS:
    void itemChanged();
    void readOnlyItemChanged();
    void errorOccurred(const QString &message);
    void itemModifiedExternally(int revision);
    void itemExistenceChecked(bool exists);

private:
    Akonadi::Item m_item;
    Akonadi::Item m_readOnlyItem;
};

class QmlTestSetup : public QObject
{
    Q_OBJECT

    ContactTestItemProvider m_itemProvider;

public Q_SLOTS:
    void qmlEngineAvailable(QQmlEngine *engine)
    {
        KLocalization::setupLocalizedContext(engine);
        engine->rootContext()->setContextProperty(QStringLiteral("contactTestItemProvider"), &m_itemProvider);
        m_itemProvider.createContact();
        m_itemProvider.fetchReadOnlyContact();
    }
};

QUICK_TEST_MAIN_WITH_SETUP(ContactQmlTests, QmlTestSetup)

#include "qmltestrunner.moc"
