// SPDX-FileCopyrightText: 2021 Carl Schwan <carlschwan@kde.org>
// SPDX-License-Identifier: LGPL-2.1-only OR LGPL-3.0-only OR LicenseRef-KDE-Accepted-LGPL

pragma ComponentBehavior: Bound

import QtCore
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC2
import QtQuick.Templates as T
import QtQuick.Dialogs
import QtQml.Models
import org.kde.akonadi as Akonadi
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.components as Components
import org.kde.kirigamiaddons.delegates as Delegates
import org.kde.kirigamiaddons.treeview as Tree
import org.kde.kirigamiaddons.formcard as FormCard
import org.kde.kitemmodels
import org.kde.merkuro.mail
import org.kde.merkuro.components
import './private'
import org.kde.ki18n

Kirigami.ScrollablePage {
    id: root

    property var collection
    property alias searchString: searchModel.searchString
    property alias viewerMailActions: mailActions
    readonly property Kirigami.ApplicationWindow appWindow: root.QQC2.ApplicationWindow.window as Kirigami.ApplicationWindow
    /*! Whether there is enough space for the message next to the list, otherwise it covers the list. */
    readonly property bool sideBySide: appWindow !== null && appWindow.pageStack.width >= appWindow.pageStack.defaultColumnWidth * 2

    /*! Selects and shows the message at \a row, even if it is already selected. */
    function openMessage(row: int): void {
        mails.currentIndex = row;
        if (!sideBySide && appWindow.pageStack.currentIndex === 0) {
            mails.showCurrentMessage();
            appWindow.pageStack.currentIndex = 1;
        }
    }

    function composeMessage(): void {
        appWindow.pageStack.pushDialogLayer(Qt.resolvedUrl("./MailComposer.qml"));
    }

    bottomPadding: createButton.visible ? createButton.height : 0

    title: searchString.length > 0 ? KI18n.i18nc("@title", "Search: %1", searchString) : mailModel.folderName

    AccountWizardLoader {
        id: accountWizard
        hostWindow: root.appWindow
    }

    MailModel {
        id: mailModel

        collectionSelectionModel: MailManager.collectionSelectionModel
        entryTreeModel: MailManager.entryTreeModel
        threading: Config.threadedMessageView ? MailPresentationModel.PerfectReferencesAndSubject : MailPresentationModel.NoThreading
        onFolderNameChanged: {
            mails.currentIndex = -1
        }
    }

    SearchModel {
        id: searchModel
    }

    KDescendantsProxyModel {
        id: mailsModel

        model: root.searchString.length > 0 ? searchModel : mailModel
        expandsByDefault: false
    }

    function openRow(row: int): void {
        if (row === -1) {
            return;
        }
        openMessage(row);
        // Jump instead of scrolling through all the messages in between
        mails.positionViewAtIndex(row, ListView.Contain);
    }

    Connections {
        target: MailApplication

        function onGoToNextMessage(): void {
            mails.incrementCurrentIndex();
        }

        function onGoToPreviousMessage(): void {
            mails.decrementCurrentIndex();
        }

        function onGoToNextUnreadMessage(): void {
            root.openRow(mailActions.nextUnreadRow(mails.currentIndex));
        }

        function onGoToPreviousUnreadMessage(): void {
            root.openRow(mailActions.previousUnreadRow(mails.currentIndex));
        }
    }

    component ShortcutAction: Kirigami.Action {
        // Another page covers the list when there is more than one layer
        enabled: (fromQAction?.enabled ?? false) && root.appWindow?.pageStack.layers.depth === 1 // qmllint disable missing-property
    }

    // Never shown, only there to activate the shortcuts
    readonly property list<Kirigami.Action> shortcutActions: [
        ShortcutAction {
            fromQAction: MailApplication.action("create_mail")
        },
        ShortcutAction {
            fromQAction: MailApplication.action("check_mail")
        },
        ShortcutAction {
            fromQAction: MailApplication.action("mark_read")
        },
        ShortcutAction {
            fromQAction: MailApplication.action("mark_unread")
        },
        ShortcutAction {
            fromQAction: MailApplication.action("mail_reply")
        },
        ShortcutAction {
            fromQAction: MailApplication.action("mail_reply_all")
        },
        ShortcutAction {
            fromQAction: MailApplication.action("mail_forward")
        },
        ShortcutAction {
            fromQAction: MailApplication.action("mail_move_to")
        },
        ShortcutAction {
            fromQAction: MailApplication.action("mail_copy_to")
        },
        ShortcutAction {
            fromQAction: MailApplication.action("go_next_message")
        },
        ShortcutAction {
            fromQAction: MailApplication.action("go_prev_message")
        },
        ShortcutAction {
            fromQAction: MailApplication.action("go_next_unread_message")
        },
        ShortcutAction {
            fromQAction: MailApplication.action("go_prev_unread_message")
        }
    ]

    actions: [
        Kirigami.Action {
            icon.name: 'mail-send'
            text: KI18n.i18nc("@action:menu", "Create")
            visible: !Kirigami.Settings.isMobile
            onTriggered: root.composeMessage()
        },
        Kirigami.Action {
            fromQAction: MailApplication.action("check_mail")
            visible: root.searchString.length === 0
        },
        Kirigami.Action {
            text: KI18n.i18nc("@action", "Thread Messages")
            tooltip: KI18n.i18nc("@tooltip", "Toggle threaded message view")
            icon.name: "view-list-tree"
            checkable: true
            checked: Config.threadedMessageView
            visible: root.searchString.length === 0
            onTriggered: {
                Config.threadedMessageView = !Config.threadedMessageView
                Config.save()
            }
        }
    ]

    Components.FloatingButton {
        id: createButton

        parent: root
        z: 1
        anchors {
            right: parent.right
            bottom: parent.bottom
        }
        margins: Kirigami.Units.largeSpacing
        visible: Kirigami.Settings.isMobile

        icon.name: "list-add-symbolic"
        text: KI18n.i18nc("@action:button", "New Message…")

        onClicked: root.composeMessage()
    }

    header: QQC2.Pane {
        Kirigami.Theme.colorSet: Kirigami.Theme.View
        Kirigami.Theme.inherit: false

        visible: mailSelectionModel.hasSelection
        height: visible ? implicitHeight: 0

        contentItem: RowLayout {
            spacing: Kirigami.Units.smallSpacing

            ColoredCheckbox {
                id: checkbox
                checked: true
                onToggled: if (!checked) {
                    mailSelectionModel.clear()
                }
                Layout.rightMargin: Kirigami.Units.smallSpacing
                Layout.leftMargin: Kirigami.Units.smallSpacing
                indicator {
                    implicitWidth: Kirigami.Units.gridUnit
                    implicitHeight: Kirigami.Units.gridUnit
                }
                leftPadding: Kirigami.Units.largeSpacing
                rightPadding: Kirigami.Units.largeSpacing
                topPadding: Kirigami.Units.largeSpacing
                bottomPadding: Kirigami.Units.largeSpacing
            }

            Kirigami.Heading {
                text: KI18n.i18ncp("Number of selected emails", "%1 selected", "%1 selected", mailSelectionModel.selectedIndexes.length)
                level: 2
                elide: Text.ElideRight
                Layout.fillWidth: true
            }

            QQC2.ToolButton {
                action: Kirigami.Action {
                    fromQAction: MailApplication.action('mail_trash')
                }
            }
        }

        background: Rectangle {
            color: Kirigami.Theme.backgroundColor

            Kirigami.Separator {
                anchors.bottom: parent.bottom
                anchors.left: parent.left
                anchors.right: parent.right
            }
        }
    }

    ListView {
        id: mails

        readonly property bool loading: count === 0 && mailModel.loading && mailModel.folderName !== "" && root.searchString.length === 0

        model: mailsModel
        reuseItems: true
        currentIndex: -1
        onCountChanged: if (root.sideBySide && currentIndex === -1 && count > 0) {
            currentIndex = 0;
        }
        clip: true

        ItemSelectionModel {
            id: mailSelectionModel
            model: mails.model
        }

        MailActions {
            id: mailActions
            selectionModel: mailSelectionModel
            mailApplication: MailApplication

            onMailSaveAs: (item) => {
                const component = Qt.createComponent("QtQuick.Dialogs", "FileDialog");
                const dialog = component.createObject(root.QQC2.Overlay.overlay, {
                    title: KI18n.i18n("Save Message - Merkuro Mail"),
                    nameFilters: [KI18n.i18n("Email messages (*.mbox)")],
                    currentFolder: StandardPaths.writableLocation(StandardPaths.DocumentsLocation),
                    fileMode: FileDialog.SaveFile,
                }) as FileDialog;

                dialog.accepted.connect(() => {
                    if (dialog.selectedFile) {
                        MailManager.saveMail(dialog.selectedFile, item);
                    }
                });
                dialog.open();
            }

            onMailRescheduleRequested: (item) => {
                const dialog = rescheduleDialog.createObject(root, { item }) as QQC2.Dialog;
                dialog.open();
            }

            onMoveToRequested: items => {
                const component = Qt.createComponent("org.kde.akonadi", "CollectionChooserPage");
                const page = root.appWindow.pageStack.pushDialogLayer(component, {
                    configGroup: 'mail-collection-chooser-move',
                    title: KI18n.i18nc("@title:dialog", "Move Selection To:"),
                    mimeTypeFilter: [Akonadi.MimeTypes.mail],
                });

                page.selected.connect((collection) => {
                    mailActions.moveTo(items, collection);
                    page.Kirigami.PageStack.closeDialog();
                });
                page.rejected.connect(() => {
                    page.Kirigami.PageStack.closeDialog();
                });
            }

            onCopyToRequested: items => {
                const component = Qt.createComponent("org.kde.akonadi", "CollectionChooserPage");
                const page = root.appWindow.pageStack.pushDialogLayer(component, {
                    configGroup: 'mail-collection-chooser-move',
                    title: KI18n.i18nc("@title:dialog", "Copy Selection To:"),
                    mimeTypeFilter: [Akonadi.MimeTypes.mail],
                });
                page.selected.connect((collection) => {
                    mailActions.copyTo(items, collection);
                    page.Kirigami.PageStack.closeDialog();
                });
                page.rejected.connect(() => {
                    page.Kirigami.PageStack.closeDialog();
                });
            }

            onComposerRequested: function(to: string, cc: string, subject: string, body: string): void {
                root.appWindow.pageStack.pushDialogLayer(Qt.resolvedUrl("./MailComposer.qml"), {
                    initialTo: to,
                    initialCc: cc,
                    initialSubject: subject,
                    initialBody: body,
                });
            }
        }

        Component {
            id: rescheduleDialog
            FormCard.FormCardDialog {
                id: dialogRoot
                autoSeparators: true

                property var item

                title: KI18n.i18nc("@title:dialog", "Reschedule Message")
                standardButtons: QQC2.Dialog.Cancel | QQC2.Dialog.Ok

                onAccepted: MailManager.rescheduleMail(dialogRoot.item, dateTimeDelegate.value)
                onClosed: dialogRoot.destroy()

                FormCard.FormDateTimeDelegate {
                    id: dateTimeDelegate
                    text: KI18n.i18nc("@label", "Send Date and Time")
                }
            }
        }

        Component {
            id: contextMenu
            Components.ConvergentContextMenu {
                Kirigami.Action {
                    text: KI18n.i18nc("@action:menu", "Mark Message")

                    Kirigami.Action {
                        fromQAction: MailApplication.action('mark_read')
                    }

                    Kirigami.Action {
                        fromQAction: MailApplication.action('mark_unread')
                    }

                    Kirigami.Action {
                        separator: true
                    }

                    Kirigami.Action {
                        fromQAction: MailApplication.action('mark_important')
                    }
                }

                Kirigami.Action {
                    fromQAction: MailApplication.action('send_now')
                }

                Kirigami.Action {
                    fromQAction: MailApplication.action('mail_reschedule')
                }

                Kirigami.Action {
                    fromQAction: MailApplication.action('mail_reply')
                }

                Kirigami.Action {
                    fromQAction: MailApplication.action('mail_reply_all')
                }

                Kirigami.Action {
                    fromQAction: MailApplication.action('mail_forward')
                }

                Kirigami.Action {
                    fromQAction: MailApplication.action('mail_trash')
                }

                Kirigami.Action {
                    fromQAction: MailApplication.action("mail_delete")
                    icon.color: Kirigami.Theme.negativeTextColor
                }

                Kirigami.Action {
                    fromQAction: MailApplication.action('mail_move_to')
                }

                Kirigami.Action {
                    fromQAction: MailApplication.action('mail_copy_to')
                }

                Kirigami.Action {
                    fromQAction: MailApplication.action('mail_save_as')
                }
            }
        }

        Kirigami.PlaceholderMessage {
            id: mailboxSelected
            anchors.centerIn: parent
            visible: mailModel.folderName === ""
            text: KI18n.i18n("No mailbox selected")
            explanation: KI18n.i18n("Select a mailbox from the sidebar.")
            icon.name: "mail-unread"
            helpfulAction: Kirigami.Action {
                text: KI18n.i18nc("@action:button", "Set Up Email Account…")
                icon.name: "list-add-symbolic"
                onTriggered: accountWizard.active = true
            }
        }

        Kirigami.PlaceholderMessage {
            anchors.centerIn: parent
            visible: mails.count === 0 && !mailboxSelected.visible && !mails.loading
            text: KI18n.i18n("Mailbox is empty")
            icon.name: "mail-folder-inbox"
        }

        Timer {
            id: loadingTimer
            // Most folders load faster than this, don't flash the message for them
            interval: 300
            running: mails.loading
        }

        // No progress bar: it stutters while the messages are threaded
        Kirigami.PlaceholderMessage {
            anchors.centerIn: parent
            visible: mails.loading && !loadingTimer.running
            text: KI18n.i18nc("@info:placeholder", "Loading…")
        }

        section {
            delegate: Kirigami.ListSectionHeader {
                required property string section
                text: section
            }
            property: "threadSectionDate"
        }

        onCurrentItemChanged: if (currentIndex !== -1 && currentItem) {
            mailSelectionModel.setCurrentIndex(mailSelectionModel.model.index(currentIndex, 0), ItemSelectionModel.Current);

            if (root.sideBySide || root.appWindow.pageStack.currentIndex === 1) {
                showCurrentMessage();
            }
        }

        function showCurrentMessage(): void {
            const pageStack = root.appWindow.pageStack;
            const currentItem = mails.currentItem as MailRow;

            if (pageStack.depth === 2) {
                const viewer = pageStack.lastItem as ConversationViewer;
                viewer.emptyItem = currentItem.item;
                viewer.mailActions = mailActions;
                viewer.props = {
                    from: currentItem.from,
                    to: currentItem.to,
                    sender: currentItem.sender,
                    item: currentItem.item,
                    title: currentItem.title,
                };
            } else {
                pageStack.push(Qt.resolvedUrl('ConversationViewer.qml'), {
                    emptyItem: currentItem.item,
                    mailActions: mailActions,
                    props: {
                        from: currentItem.from,
                        to: currentItem.to,
                        sender: currentItem.sender,
                        item: currentItem.item,
                        title: currentItem.title,
                    },
                });
                mails.forceActiveFocus();
            }

            if (!currentItem.status.isRead) {
                mailActions.setReadState(true);
            }
        }

        delegate: Config.threadedMessageView && root.searchString.length === 0 ? threadedDelegate : flatDelegate

        Component {
            id: threadedDelegate

            MailRow {
                id: threadedRow
                threaded: true

                control: Delegates.IndicatorItemDelegate {
                    id: treeDelegate
                    index: threadedRow.index
                    listView: mails
                    unread: threadedRow.mailDelegate.unread
                    highlighted: threadedRow.mailDelegate.selected

                    contentItem: RowLayout {
                        id: threadedContent
                        spacing: Kirigami.Units.smallSpacing
                        data: [threadedContent.decoration, threadedRow.mailDelegate.mailContent]

                        readonly property Item decoration: Tree.TreeViewDecoration {
                            parentDelegate: treeDelegate
                            model: mailsModel
                            index: threadedRow.index
                            kDescendantLevel: threadedRow.kDescendantLevel
                            kDescendantHasSiblings: threadedRow.kDescendantHasSiblings
                            kDescendantExpandable: threadedRow.kDescendantExpandable
                            kDescendantExpanded: threadedRow.kDescendantExpanded
                            Layout.fillHeight: true
                        }
                    }
                }
            }
        }

        Component {
            id: flatDelegate

            MailRow {
                id: flatRow
                threaded: false

                control: Delegates.RoundedItemDelegate {
                    readonly property int index: flatRow.index
                    listView: flatRow.ListView
                    highlighted: flatRow.mailDelegate.selected
                    contentItem: flatRow.mailDelegate.mailContent
                }
            }
        }

        component MailRow: Item {
            id: parentDelegate

            required property bool threaded
            required property T.ItemDelegate control
            readonly property alias mailDelegate: mailDelegate

            required property date datetime
            required property string from
            required property string to
            required property string sender
            required property string title
            required property var status
            required property var item
            required property var dispatchMode
            required property int unreadDescendantCount
            required property var threadSenders
            required property int index
            required property int kDescendantLevel
            required property var kDescendantHasSiblings
            required property bool kDescendantExpandable
            required property bool kDescendantExpanded

            width: mails.width
            height: mailDelegate.implicitHeight

            MailDelegate {
                id: mailDelegate

                // Called from the sidebar when dropping
                function moveToCollection(collection: var): void {
                    const items = mailActions.selectionToItems();
                    mailActions.moveTo(items, collection);
                }

                width: parentDelegate.width
                control: parentDelegate.control
                threaded: parentDelegate.threaded

                datetime: parentDelegate.datetime
                from: parentDelegate.from
                to: parentDelegate.to
                sender: parentDelegate.sender
                title: parentDelegate.title
                status: parentDelegate.status
                item: parentDelegate.item
                dispatchMode: parentDelegate.dispatchMode
                unreadDescendantCount: parentDelegate.unreadDescendantCount
                threadSenders: parentDelegate.threadSenders
                index: parentDelegate.index
                expandable: parentDelegate.kDescendantExpandable
                expanded: parentDelegate.kDescendantExpanded
                selectionModel: mailSelectionModel

                onOpenMailRequested: root.openMessage(index)

                onStarMailRequested: {
                    mailSelectionModel.setCurrentIndex(mailSelectionModel.model.index(mailDelegate.index, 0), ItemSelectionModel.Current);
                    mailActions.setImportantState(!status.isImportant);
                }

                onContextMenuRequested: {
                    mailSelectionModel.setCurrentIndex(mailSelectionModel.model.index(mailDelegate.index, 0), ItemSelectionModel.Current);
                    mailActions.setActionState();

                    const menu = contextMenu.createObject(root) as Components.ConvergentContextMenu;
                    root.collection = mailDelegate.item;
                    menu.popup();

                    menu.closed.connect(() => {
                        mailSelectionModel.setCurrentIndex(mailSelectionModel.model.index(mails.currentIndex, 0), ItemSelectionModel.Current);
                    })
                }

                states: State {
                    when: mailDelegate.Drag.active
                    ParentChange {
                        target: mailDelegate
                        parent: root.QQC2.Overlay.overlay
                    }
                }

                DragHandler {
                    id: dragHandler

                    enabled: !Kirigami.Settings.isMobile
                    cursorShape: Qt.DragMoveCursor
                    onActiveChanged: if (!active) {
                        mailDelegate.Drag.drop();
                    } else {
                        mailSelectionModel.setCurrentIndex(mailSelectionModel.model.index(mailDelegate.index, 0), ItemSelectionModel.Current);
                    }
                }

                Drag.active: dragHandler.active
                Drag.hotSpot.x: mailDelegate.width / 2
                Drag.hotSpot.y: mailDelegate.height / 2
            }
        }
    }
}
