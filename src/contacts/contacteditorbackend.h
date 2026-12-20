// This file is part of Akonadi Contact.
// SPDX-FileCopyrightText: 2009 Tobias Koenig <tokoe@kde.org>
// SPDX-License-Identifier: LGPL-2.0-or-later

#pragma once

#include "contactmetadata.h"
#include "merkuro_contact_export.h"
#include <Akonadi/Collection>
#include <Akonadi/Item>
#include <QObject>
#include <qqmlregistration.h>

namespace KContacts
{
class Addressee;
}

namespace Akonadi
{
class Monitor;
}

class AddresseeWrapper;

/**
 * @short An object to edit contacts in Akonadi.
 *
 * This object provides a way to create a new contact or edit
 * an existing contact in Akonadi from QML.
 *
 * Example for creating a new contact:
 *
 * @code{.qml}
 * ContactEditor {
 *     id: contactEditor
 *     mode: ContactEditor.CreateMode
 * }
 *
 * TextField {
 *     id: nameField
 *     onTextChanged. contactEditor.addressee.name = text
 * }
 *
 * Button {
 *     onClicked: contactEditor.saveContactInAddressBook()
 * }
 * @endcode
 *
 * Example for editing an existing contact:
 *
 * @code
 *
 * ContactEditor {
 *     id: contactEditor
 *     mode: ContactEditor.EditMode
 *     item: myExistingItem
 * }
 *
 * TextField {
 *     id: nameField
 *     onTextChanged. contactEditor.addressee.name = text
 * }
 *
 * Button {
 *     onClicked: contactEditor.saveContactInAddressBook()
 * }
 *
 * @endcode
 *
 * @author Tobias Koenig <tokoe@kde.org>
 * @author Carl Schwan <carl@carlschwan.eu>
 */
class MERKURO_CONTACT_EXPORT ContactEditorBackend : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(ContactEditor)

    Q_PROPERTY(Mode mode READ mode WRITE setMode NOTIFY modeChanged)
    Q_PROPERTY(AddresseeWrapper *contact READ contact NOTIFY contactChanged NOTIFY modeChanged)
    Q_PROPERTY(Akonadi::Item item READ item WRITE setItem NOTIFY itemChanged)
    Q_PROPERTY(qint64 collectionId READ collectionId WRITE setCollectionId NOTIFY collectionChanged)
    Q_PROPERTY(bool isReadOnly READ isReadOnly NOTIFY addresseeChanged NOTIFY modeChanged)
    Q_PROPERTY(bool saving READ saving NOTIFY savingChanged)

public:
    /**
     * Describes the mode of the editor.
     */
    enum Mode {
        CreateMode, ///< Creates a new contact
        EditMode ///< Edits an existing contact
    };
    Q_ENUM(Mode)

    /**
     * Creates a new contact editor backend.
     *
     * @param parent The parent object of the editor.
     */
    explicit ContactEditorBackend(QObject *parent = nullptr);

    /**
     * Destroys the contact editor.
     */
    ~ContactEditorBackend() override;

    /**
     * Sets the @p addressbook which shall be used to store new
     * contacts.
     */
    Q_INVOKABLE void setDefaultAddressBook(const Akonadi::Collection &addressbook);

    [[nodiscard]] AddresseeWrapper *contact();
    [[nodiscard]] qint64 collectionId() const;
    [[nodiscard]] Mode mode() const;
    void setMode(Mode mode);
    [[nodiscard]] bool isReadOnly() const;
    [[nodiscard]] bool saving() const;
    void setReadOnly(bool isReadOnly);
    void setCollectionId(qint64 collectionId);

    /**
     * Loads the @p contact into the editor.
     */
    Q_INVOKABLE void setItem(const Akonadi::Item &contact);
    [[nodiscard]] Akonadi::Item item() const;

    /**
     * Save the contact from the editor back to the storage. And return error.
     * Need to connect to finished() signal, to keep time to Q_EMIT signal.
     */
    Q_INVOKABLE void saveContactInAddressBook();

    Q_INVOKABLE void fetchItem();

Q_SIGNALS:
    /**
     * This signal is emitted when the @p contact has been saved back
     * to the storage.
     */
    void contactStored(const Akonadi::Item &contact);

    /**
     * This signal is emitted when an error occurred during the save.
     * @param errorMsg The error message.
     * @since 4.11
     */
    void errorOccured(const QString &errorMsg);

    /**
     * @brief finished
     * @since 4.11
     */
    void finished();

    void contactChanged();
    void modeChanged();
    void isReadOnlyChanged();
    void savingChanged();
    void itemChanged();
    void collectionChanged();
    void itemChangedExternally();

private:
    void itemFetchDone(KJob *job, int loadId);
    void parentCollectionFetchDone(KJob *job, const Akonadi::Item &item, int loadId);
    void loadContact(const Akonadi::Item &item);
    void storeDone(KJob *job);
    void setupMonitor();
    void storeContact(KContacts::Addressee &contact, ContactMetaData &metaData) const;

    Akonadi::Item m_item;
    Akonadi::Collection m_defaultAddressBook;
    AddresseeWrapper *m_addressee = nullptr;
    Mode m_mode;
    bool m_readOnly = false;
    bool m_saving = false;
    // Number of the current load; results of earlier ones are dropped
    int m_loadId = 0;
    // Whether the contact of m_item is loaded
    bool m_contactLoaded = false;
    ContactMetaData m_contactMetaData;
    Akonadi::Monitor *m_monitor = nullptr;
};
