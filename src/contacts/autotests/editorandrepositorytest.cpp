// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@schwan.eu>
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "../addresseewrapper.h"
#include "../contacteditorbackend.h"
#include "../contactgroupeditor.h"
#include "../contactlistproxymodel.h"
#include "../contactrepository.h"

#include <Akonadi/CollectionFetchJob>
#include <Akonadi/EntityTreeModel>
#include <Akonadi/ItemFetchJob>
#include <Akonadi/ItemMoveJob>
#include <KContacts/Addressee>
#include <KContacts/ContactGroup>
#include <KJob>
#include <QAbstractItemModel>
#include <QItemSelectionModel>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTest>
#include <akonadi/qtest_akonadi.h>
#include <memory>

using namespace Qt::Literals::StringLiterals;

class EditorAndRepositoryTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        AkonadiTest::checkTestIsIsolated();

        m_repository = std::make_unique<ContactRepository>();
        QVERIFY(m_repository->filteredContacts());
        QTRY_VERIFY_WITH_TIMEOUT(m_repository->contactCollections()->rowCount() > 0, 5000);

        auto collectionJob = new Akonadi::CollectionFetchJob(Akonadi::Collection::root(), Akonadi::CollectionFetchJob::Recursive, this);
        QSignalSpy collectionResult(collectionJob, &KJob::result);
        QVERIFY(collectionResult.wait(5000));
        QVERIFY2(!collectionJob->error(), qPrintable(collectionJob->errorString()));

        Akonadi::Collection readOnlyContactCollection;
        for (const auto &collection : collectionJob->collections()) {
            if (collection.name() == u"Contacts") {
                m_contactCollection = collection;
            } else if (collection.name() == u"Other Contacts") {
                m_otherContactCollection = collection;
            } else if (collection.name() == u"Read-only Contacts") {
                readOnlyContactCollection = collection;
            }
        }
        QVERIFY(m_contactCollection.isValid());
        QVERIFY(m_otherContactCollection.isValid());
        QVERIFY(readOnlyContactCollection.isValid());

        fetchContactAndGroup(m_contactCollection, m_contactItem, m_contactGroupItem);
        if (QTest::currentTestFailed()) {
            return;
        }
        fetchContactAndGroup(readOnlyContactCollection, m_readOnlyContactItem, m_readOnlyContactGroupItem);
    }

    void firstAddressBookIsSelectedByDefault()
    {
        QTRY_COMPARE_WITH_TIMEOUT(m_repository->selectedCollectionId(), m_contactCollection.id(), 5000);
        QTRY_COMPARE_WITH_TIMEOUT(m_repository->filteredContacts()->rowCount(), 2, 5000);
    }

    void editorLoadsAndStoresContact()
    {
        ContactEditorBackend editor;
        editor.setMode(ContactEditorBackend::EditMode);
        QSignalSpy contactChanged(&editor, &ContactEditorBackend::contactChanged);
        QSignalSpy errors(&editor, &ContactEditorBackend::errorOccured);
        editor.setItem(m_contactItem);

        QVERIFY(contactChanged.wait(3000));
        QVERIFY(errors.isEmpty());
        QVERIFY(editor.contact());
        QCOMPARE(editor.contact()->formattedName(), u"Ada Lovelace"_s);
        QCOMPARE(editor.collectionId(), m_contactCollection.id());

        QSignalSpy savingChanged(&editor, &ContactEditorBackend::savingChanged);
        QSignalSpy finished(&editor, &ContactEditorBackend::finished);
        editor.contact()->setNote(u"Updated by the editor test"_s);
        editor.saveContactInAddressBook();
        QTRY_VERIFY_WITH_TIMEOUT(finished.count() > 0, 3000);
        QCOMPARE(savingChanged.count(), 2);
        QVERIFY(!editor.saving());
        QVERIFY(errors.isEmpty());
    }

    void editorSurvivesItemReplacedDuringLoad()
    {
        ContactEditorBackend editor;
        editor.setMode(ContactEditorBackend::EditMode);
        QSignalSpy itemChanged(&editor, &ContactEditorBackend::itemChanged);
        QSignalSpy errors(&editor, &ContactEditorBackend::errorOccured);

        // At the second itemChanged() the collection fetch is pending: replace the item like the monitor does
        int emissions = 0;
        connect(&editor, &ContactEditorBackend::itemChanged, &editor, [&editor, &emissions, this] {
            if (++emissions == 2) {
                editor.setItem(Akonadi::Item(m_contactItem.id()));
            }
        });
        editor.setItem(m_contactItem);

        QTRY_COMPARE_WITH_TIMEOUT(itemChanged.count(), 4, 3000);
        QTRY_COMPARE_WITH_TIMEOUT(editor.contact()->formattedName(), u"Ada Lovelace"_s, 3000);
        QVERIFY(errors.isEmpty());
    }

    void editorDropsStaleResultsWhenAnotherItemIsSet_data()
    {
        QTest::addColumn<Akonadi::Item>("replacement");
        QTest::addColumn<int>("replaceAtItemChange");
        QTest::addColumn<int>("expectedItemChanges");

        // itemChanged() comes from each setItem() and from each item fetch that succeeds and is not dropped
        QTest::newRow("by a group, during the item fetch") << m_contactGroupItem << 1 << 3;
        QTest::newRow("by a group, during the collection fetch") << m_contactGroupItem << 2 << 4;
        QTest::newRow("by an item without an id, during the item fetch") << Akonadi::Item() << 1 << 2;
    }

    void editorDropsStaleResultsWhenAnotherItemIsSet()
    {
        QFETCH(Akonadi::Item, replacement);
        QFETCH(int, replaceAtItemChange);
        QFETCH(int, expectedItemChanges);

        ContactEditorBackend editor;
        editor.setMode(ContactEditorBackend::EditMode);
        QSignalSpy itemChanged(&editor, &ContactEditorBackend::itemChanged);
        QSignalSpy errors(&editor, &ContactEditorBackend::errorOccured);

        // Queued: the first itemChanged() comes from inside setItem(), before its fetch job exists
        int emissions = 0;
        connect(
            &editor,
            &ContactEditorBackend::itemChanged,
            &editor,
            [&editor, &emissions, replaceAtItemChange, replacement] {
                if (++emissions == replaceAtItemChange) {
                    editor.setItem(replacement);
                }
            },
            Qt::QueuedConnection);
        editor.setItem(m_contactItem);

        QTRY_COMPARE_WITH_TIMEOUT(errors.count(), 1, 3000);
        QCOMPARE(itemChanged.count(), expectedItemChanges);
        QCOMPARE(editor.item().id(), replacement.id());
        QCOMPARE(editor.contact()->formattedName(), QString());
    }

    void editorRejectsSaveAfterFailedLoad()
    {
        ContactEditorBackend editor;
        editor.setMode(ContactEditorBackend::EditMode);
        QSignalSpy errors(&editor, &ContactEditorBackend::errorOccured);
        QSignalSpy savingChanged(&editor, &ContactEditorBackend::savingChanged);
        editor.setItem(m_contactItem);
        QTRY_COMPARE_WITH_TIMEOUT(editor.contact()->formattedName(), u"Ada Lovelace"_s, 3000);

        // A group has no contact in it, so the editor still holds the previous one
        editor.setItem(m_contactGroupItem);
        QTRY_COMPARE_WITH_TIMEOUT(errors.count(), 1, 3000);
        QCOMPARE(errors.first().first().toString(), u"The contact could not be loaded."_s);

        editor.saveContactInAddressBook();
        QCOMPARE(errors.count(), 2);
        QCOMPARE(errors.last().first().toString(), u"The contact is not loaded yet."_s);
        QVERIFY(savingChanged.isEmpty());
    }

    void editorRejectsMissingAddressBook()
    {
        ContactEditorBackend editor;
        QSignalSpy errors(&editor, &ContactEditorBackend::errorOccured);

        editor.contact()->setFormattedName(u"A contact without an address book"_s);
        editor.saveContactInAddressBook();

        QCOMPARE(errors.count(), 1);
        QCOMPARE(errors.first().first().toString(), u"No address book selected."_s);
        QVERIFY(!editor.saving());
    }

    void repositoryCanBeDestroyedWithSelectedCollection()
    {
        auto repository = std::make_unique<ContactRepository>();
        auto selectionModel = repository->findChild<QItemSelectionModel *>();
        QVERIFY(selectionModel);
        QTRY_VERIFY_WITH_TIMEOUT(selectionModel->model()->rowCount() > 0, 5000);
        selectionModel->select(selectionModel->model()->index(0, 0), QItemSelectionModel::Select);
        QVERIFY(selectionModel->hasSelection());

        repository.reset();
    }

    void repositoryKnowsReadOnlyAddressBooks()
    {
        ContactRepository repository;
        QTRY_VERIFY_WITH_TIMEOUT(!repository.canChangeItem(m_readOnlyContactItem), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(!repository.canChangeItem(m_readOnlyContactGroupItem), 5000);
        QVERIFY(repository.canChangeItem(m_contactItem));
        QVERIFY(repository.canChangeItem(Akonadi::Item(999997)));
    }

    void selectingAddressBookShowsOnlyItsContacts()
    {
        auto *collections = m_repository->contactCollections();
        const auto findCollection = [collections](auto &&self, const QModelIndex &parent, qint64 id) -> QModelIndex {
            for (int row = 0; row < collections->rowCount(parent); ++row) {
                const auto index = collections->index(row, 0, parent);
                if (index.data(Akonadi::EntityTreeModel::CollectionRole).value<Akonadi::Collection>().id() == id) {
                    return index;
                }
                if (const auto child = self(self, index, id); child.isValid()) {
                    return child;
                }
            }
            return {};
        };

        QTRY_VERIFY_WITH_TIMEOUT(findCollection(findCollection, {}, m_contactCollection.id()).isValid(), 5000);
        QTRY_VERIFY_WITH_TIMEOUT(findCollection(findCollection, {}, m_otherContactCollection.id()).isValid(), 5000);
        const auto contacts = findCollection(findCollection, {}, m_contactCollection.id());
        const auto otherContacts = findCollection(findCollection, {}, m_otherContactCollection.id());

        QVERIFY(collections->setData(contacts, Qt::Checked, Qt::CheckStateRole));
        QCOMPARE(m_repository->selectedCollectionId(), m_contactCollection.id());
        QTRY_COMPARE_WITH_TIMEOUT(m_repository->filteredContacts()->rowCount(), 2, 5000);
        QVERIFY(collections->setData(otherContacts, Qt::Checked, Qt::CheckStateRole));
        QCOMPARE(m_repository->selectedCollectionId(), m_otherContactCollection.id());
        QTRY_COMPARE_WITH_TIMEOUT(m_repository->filteredContacts()->rowCount(), 0, 5000);
        QCOMPARE(contacts.data(Qt::CheckStateRole).toInt(), int(Qt::Unchecked));
        QCOMPARE(otherContacts.data(Qt::CheckStateRole).toInt(), int(Qt::Checked));

        // Showing the birthdays doesn't lose the selection
        m_repository->setShowBirthdays(true);
        QCOMPARE(m_repository->selectedCollectionId(), -1);
        {
            ContactRepository restarted;
            QTRY_COMPARE_WITH_TIMEOUT(restarted.selectedCollectionId(), m_otherContactCollection.id(), 5000);
            // Not replaced by the default one later
            QTest::qWait(500);
            QCOMPARE(restarted.selectedCollectionId(), m_otherContactCollection.id());
        }
        m_repository->setShowBirthdays(false);
        QCOMPARE(m_repository->selectedCollectionId(), m_otherContactCollection.id());

        QVERIFY(collections->setData(contacts, Qt::Checked, Qt::CheckStateRole));
        QTRY_COMPARE_WITH_TIMEOUT(m_repository->filteredContacts()->rowCount(), 2, 5000);
    }

    void editorMovesContactToAnotherAddressBook()
    {
        ContactEditorBackend editor;
        editor.setMode(ContactEditorBackend::EditMode);
        QSignalSpy loaded(&editor, &ContactEditorBackend::contactChanged);
        editor.setItem(m_contactItem);
        QVERIFY(loaded.wait(3000));
        editor.setDefaultAddressBook(m_otherContactCollection);

        QSignalSpy finished(&editor, &ContactEditorBackend::finished);
        editor.saveContactInAddressBook();
        QVERIFY(finished.wait(5000));
        QCOMPARE(editor.item().parentCollection().id(), m_otherContactCollection.id());

        auto moveBackJob = new Akonadi::ItemMoveJob(editor.item(), m_contactCollection, this);
        QSignalSpy moveBackResult(moveBackJob, &KJob::result);
        QVERIFY(moveBackResult.wait(5000));
        QVERIFY2(!moveBackJob->error(), qPrintable(moveBackJob->errorString()));
    }

    void groupEditorLoadsAndStoresGroup()
    {
        ContactGroupEditor editor;
        editor.setMode(ContactGroupEditor::EditMode);
        QSignalSpy nameChanged(&editor, &ContactGroupEditor::nameChanged);
        QSignalSpy errors(&editor, &ContactGroupEditor::errorOccured);
        editor.loadContactGroup(m_contactGroupItem);

        QVERIFY(nameChanged.wait(3000));
        QVERIFY(errors.isEmpty());
        QCOMPARE(editor.name(), u"KDE Friends"_s);
        QCOMPARE(editor.collectionId(), m_contactCollection.id());

        QSignalSpy savingChanged(&editor, &ContactGroupEditor::savingChanged);
        QSignalSpy finished(&editor, &ContactGroupEditor::finished);
        editor.setName(u"Updated KDE Friends"_s);
        QVERIFY(editor.saveContactGroup());
        QTRY_VERIFY_WITH_TIMEOUT(finished.count() > 0, 3000);
        QCOMPARE(savingChanged.count(), 2);
        QVERIFY(!editor.saving());
        QVERIFY(errors.isEmpty());
    }

    void wrapperSurvivesMissingItem()
    {
        AddresseeWrapper wrapper;
        QSignalSpy itemChanged(&wrapper, &AddresseeWrapper::addresseeItemChanged);
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"Could not fetch the contact"_s));
        wrapper.setAddresseeItem(Akonadi::Item(999997));

        // Jobs of a session run in order, so the wrapper's fetch is done when this one is
        auto job = new Akonadi::ItemFetchJob(Akonadi::Item(999997), this);
        QSignalSpy result(job, &KJob::result);
        QVERIFY(result.wait(5000));
        QVERIFY(itemChanged.isEmpty());
    }

    void editorsReportFetchErrors()
    {
        ContactEditorBackend contactEditor;
        contactEditor.setMode(ContactEditorBackend::EditMode);
        QSignalSpy contactErrors(&contactEditor, &ContactEditorBackend::errorOccured);
        contactEditor.setItem(Akonadi::Item(999999));
        QVERIFY(contactErrors.wait(3000));
        QCOMPARE(contactErrors.count(), 1);

        ContactGroupEditor groupEditor;
        groupEditor.setMode(ContactGroupEditor::EditMode);
        QSignalSpy groupErrors(&groupEditor, &ContactGroupEditor::errorOccured);
        groupEditor.loadContactGroup(Akonadi::Item(999998));
        QVERIFY(groupErrors.wait(3000));
        QCOMPARE(groupErrors.count(), 1);
    }

    void editorsNotifyWhenAddressBookIsReadOnly()
    {
        ContactEditorBackend contactEditor;
        contactEditor.setMode(ContactEditorBackend::EditMode);
        // The signal a QML binding on isReadOnly listens to
        const auto isReadOnly = contactEditor.metaObject()->property(contactEditor.metaObject()->indexOfProperty("isReadOnly"));
        QSignalSpy contactReadOnlyChanged(&contactEditor, isReadOnly.notifySignal());
        contactEditor.setItem(m_readOnlyContactItem);
        QVERIFY(contactReadOnlyChanged.wait(5000));
        QVERIFY(contactEditor.isReadOnly());

        ContactGroupEditor groupEditor;
        groupEditor.setMode(ContactGroupEditor::EditMode);
        QSignalSpy groupReadOnlyChanged(&groupEditor, &ContactGroupEditor::isReadOnlyChanged);
        groupEditor.loadContactGroup(m_readOnlyContactGroupItem);
        QVERIFY(groupReadOnlyChanged.wait(5000));
        QVERIFY(groupEditor.isReadOnly());
    }

    void groupEditorRejectsMissingAddressBook()
    {
        ContactGroupEditor editor;
        QSignalSpy errors(&editor, &ContactGroupEditor::errorOccured);

        QVERIFY(!editor.saveContactGroup());
        QCOMPARE(errors.count(), 1);
        QCOMPARE(errors.first().first().toString(), u"No address book selected"_s);
        QVERIFY(!editor.saving());
    }

private:
    void fetchContactAndGroup(const Akonadi::Collection &collection, Akonadi::Item &contact, Akonadi::Item &group)
    {
        auto itemJob = new Akonadi::ItemFetchJob(collection, this);
        itemJob->fetchScope().fetchFullPayload();
        QSignalSpy itemResult(itemJob, &KJob::result);
        QVERIFY(itemResult.wait(5000));
        QVERIFY2(!itemJob->error(), qPrintable(itemJob->errorString()));

        for (const auto &item : itemJob->items()) {
            if (item.mimeType() == KContacts::Addressee::mimeType()) {
                contact = item;
            } else if (item.mimeType() == KContacts::ContactGroup::mimeType()) {
                group = item;
            }
        }
        QVERIFY(contact.isValid());
        QVERIFY(group.isValid());
    }

    std::unique_ptr<ContactRepository> m_repository;
    Akonadi::Collection m_contactCollection;
    Akonadi::Collection m_otherContactCollection;
    Akonadi::Item m_contactItem;
    Akonadi::Item m_contactGroupItem;
    Akonadi::Item m_readOnlyContactItem;
    Akonadi::Item m_readOnlyContactGroupItem;
};

QTEST_MAIN(EditorAndRepositoryTest)

#include "editorandrepositorytest.moc"
