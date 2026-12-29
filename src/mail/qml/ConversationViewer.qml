// SPDX-FileCopyrightText: 2016 Michael Bohlender <michael.bohlender@kdemail.net>
// SPDX-FileCopyrightText: 2022 Devin Lin <espidev@gmail.com>
// SPDX-License-Identifier: LGPL-2.1-only OR LGPL-3.0-only OR LicenseRef-KDE-Accepted-LGPL

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC2

import org.kde.merkuro.mail
import org.kde.merkuro.mail.sieve as Sieve
import org.kde.kirigami as Kirigami
import org.kde.pim.mimetreeparser as MimeTreeParser
import org.kde.ki18n

// External KMime shared-pointer metadata is not available to qmllint.
// qmllint disable unresolved-type missing-type
MimeTreeParser.MailViewer {
    id: root

    property var emptyItem
    property var props
    required property MailActions mailActions
    property real itemId: 0
    readonly property var actionItem: root.itemId > 0 ? messageLoader.item : root.emptyItem
    readonly property bool hasDistinctSender: root.sender.length > 0 && root.sender !== root.from
    readonly property bool hasLoadedItem: root.itemId <= 0 || Boolean(root.message)

    Component.onDestruction: if (root.itemId > 0 && root.mailActions) root.mailActions.item = undefined

    leftPadding: 0
    rightPadding: 0
    topPadding: 0
    bottomPadding: 0
    title: ''

    icalCustomComponent: Qt.resolvedUrl("./mailpartview/ICalPart.qml")
    showHtml: Config.preferHtml

    function editDraft(): void {
        const window = root.QQC2.ApplicationWindow.window as Kirigami.ApplicationWindow;
        const composer = window.pageStack.pushDialogLayer(Qt.resolvedUrl("./MailComposer.qml"), {
            editingDraft: true,
            draftItem: messageLoader.item,
        }) as MailComposer;
        if (composer) {
            composer.draftChanged.connect(() => messageLoader.reload());
        }
    }

    function createFilter(field: int, value: string): void {
        const window = root.QQC2.ApplicationWindow.window as Kirigami.ApplicationWindow;
        window.pageStack.pushDialogLayer(Qt.createComponent("org.kde.merkuro.mail.sieve", "SieveMessageRulePage"), {
            accountId: messageFilter.account,
            field: field,
            value: value,
        }, {
            width: Kirigami.Units.gridUnit * 35,
            height: Kirigami.Units.gridUnit * 40,
        });
    }

    readonly property MessageFilter messageFilter: MessageFilter {
        id: messageFilter
        item: messageLoader.item
    }

    /*! There is only space for the most important action in the toolbar of a phone. */
    readonly property int secondaryDisplayHint: Kirigami.Settings.isMobile ? Kirigami.DisplayHint.AlwaysHide : Kirigami.DisplayHint.NoPreference

    actions: [
        Kirigami.Action {
            text: KI18n.i18nc("@action", "Continue Editing")
            icon.name: "document-edit-symbolic"
            displayHint: Kirigami.DisplayHint.KeepVisible
            visible: messageLoader.draft
            enabled: Boolean(root.message)
            onTriggered: root.editDraft()
        },
        Kirigami.Action {
            text: KI18n.i18nc("@action", "Reply")
            icon.name: "mail-reply-sender-symbolic"
            displayHint: Kirigami.Settings.isMobile ? Kirigami.DisplayHint.IconOnly | Kirigami.DisplayHint.KeepVisible : Kirigami.DisplayHint.NoPreference
            visible: !messageLoader.draft
            enabled: root.hasLoadedItem
            onTriggered: root.mailActions.replyToSender(root.actionItem)
        },
        Kirigami.Action {
            text: KI18n.i18nc("@action", "Reply to All")
            icon.name: "mail-reply-all-symbolic"
            displayHint: root.secondaryDisplayHint
            visible: !messageLoader.draft
            enabled: root.hasLoadedItem
            onTriggered: root.mailActions.replyToAll(root.actionItem)
        },
        Kirigami.Action {
            text: KI18n.i18nc("@action", "Forward")
            icon.name: "mail-forward-symbolic"
            displayHint: root.secondaryDisplayHint
            visible: !messageLoader.draft
            enabled: root.hasLoadedItem
            onTriggered: root.mailActions.forward(root.actionItem)
        },
        Kirigami.Action {
            text: KI18n.i18nc("@action", "Create To-do…")
            icon.name: "view-task-add-symbolic"
            displayHint: Kirigami.DisplayHint.AlwaysHide
            visible: !messageLoader.draft
            enabled: Boolean(root.message)
            onTriggered: root.mailActions.createCalendarEntry(messageLoader.item, true, root.QQC2.ApplicationWindow.window)
        },
        Kirigami.Action {
            text: KI18n.i18nc("@action", "Create Event…")
            icon.name: "resource-calendar-insert-symbolic"
            displayHint: Kirigami.DisplayHint.AlwaysHide
            visible: !messageLoader.draft
            enabled: Boolean(root.message)
            onTriggered: root.mailActions.createCalendarEntry(messageLoader.item, false, root.QQC2.ApplicationWindow.window)
        },
        Kirigami.Action {
            text: KI18n.i18nc("@action", "Create Filter")
            icon.name: "view-filter-symbolic"
            displayHint: Kirigami.DisplayHint.AlwaysHide
            visible: !messageLoader.draft && messageFilter.account.length > 0
            enabled: Boolean(root.message)

            Kirigami.Action {
                text: KI18n.i18nc("@action:inmenu Create a filter", "For This Sender…")
                visible: messageFilter.sender.length > 0
                onTriggered: root.createFilter(Sieve.SieveRuleDraft.From, messageFilter.sender)
            }
            Kirigami.Action {
                text: KI18n.i18nc("@action:inmenu Create a filter", "For This Mailing List…")
                visible: messageFilter.mailingList.length > 0
                onTriggered: root.createFilter(Sieve.SieveRuleDraft.MailingList, messageFilter.mailingList)
            }
            Kirigami.Action {
                text: KI18n.i18nc("@action:inmenu Create a filter", "For This Subject…")
                visible: messageFilter.subject.length > 0
                onTriggered: root.createFilter(Sieve.SieveRuleDraft.Subject, messageFilter.subject)
            }
        },
        Kirigami.Action {
            fromQAction: MailApplication.action('mail_trash')
            displayHint: root.secondaryDisplayHint
            enabled: root.hasLoadedItem && MailApplication.action('mail_trash').enabled
            onTriggered: {
                root.mailActions.item = root.actionItem
                MailApplication.action("mail_trash").trigger();
                if (root.itemId <= 0) root.mailActions.item = undefined;
            }
        },
        Kirigami.Action {
            fromQAction: MailApplication.action('mail_delete')
            displayHint: root.secondaryDisplayHint
            icon.color: Kirigami.Theme.negativeTextColor
            enabled: root.hasLoadedItem && MailApplication.action('mail_delete').enabled
            onTriggered: {
                root.mailActions.item = root.actionItem
                MailApplication.action("mail_delete").trigger();
                if (root.itemId <= 0) root.mailActions.item = undefined;
            }
        }
    ]

    header: ColumnLayout {
        width: parent.width
        spacing: 0

        QQC2.Pane {
            Kirigami.Theme.colorSet: Kirigami.Theme.View
            Kirigami.Theme.inherit: false

            Layout.fillWidth: true
            padding: root.padding
            horizontalPadding: Kirigami.Units.gridUnit

            contentItem: Kirigami.Heading {
                text: root.props && root.props.title ? root.props.title : root.subject
                maximumLineCount: 2
                wrapMode: Text.Wrap
                elide: Text.ElideRight
            }
        }

        QQC2.ToolBar {
            id: mailHeader

            Layout.fillWidth: true

            padding: root.padding
            horizontalPadding: Kirigami.Units.gridUnit
            visible: root.from.length > 0 || root.to.length > 0 || root.subject.length > 0 

            Kirigami.Theme.inherit: false
            Kirigami.Theme.colorSet: Kirigami.Theme.View

            background: Rectangle {
                color: Kirigami.Theme.alternateBackgroundColor

                Kirigami.Separator {
                    anchors.top: parent.top
                    anchors.left: parent.left
                    anchors.right: parent.right
                }

                Kirigami.Separator {
                    anchors.bottom: parent.bottom
                    anchors.left: parent.left
                    anchors.right: parent.right
                }
            }

            contentItem: GridLayout {
                rowSpacing: Kirigami.Units.smallSpacing
                columnSpacing: Kirigami.Units.smallSpacing

                columns: 2

                QQC2.Label {
                    text: KI18n.i18n('Date:')
                    font.bold: true
                    visible: date.text.length > 0

                    Layout.rightMargin: Kirigami.Units.largeSpacing
                }

                QQC2.Label {
                    id: date
                    text: root.dateTime.toLocaleString(Qt.locale(), Locale.ShortFormat)
                    visible: text.length > 0
                    horizontalAlignment: Text.AlignRight
                }

                QQC2.Label {
                    text: KI18n.i18n('From:')
                    font.bold: true
                    visible: root.from.length > 0

                    Layout.rightMargin: Kirigami.Units.largeSpacing
                }

                QQC2.Label {
                    text: root.from
                    elide: Text.ElideRight
                    visible: root.from.length > 0

                    Layout.fillWidth: true
                }

                QQC2.Label {
                    text: KI18n.i18n('Sender:')
                    font.bold: true
                    visible: root.hasDistinctSender

                    Layout.rightMargin: Kirigami.Units.largeSpacing
                }

                QQC2.Label {
                    text: root.sender
                    elide: Text.ElideRight
                    visible: root.hasDistinctSender

                    Layout.fillWidth: true
                }

                QQC2.Label {
                    text: KI18n.i18n('To:')
                    font.bold: true
                    visible: root.to.length > 0

                    Layout.rightMargin: Kirigami.Units.largeSpacing
                }

                QQC2.Label {
                    text: root.to
                    elide: Text.ElideRight
                    visible: root.to.length > 0

                    Layout.fillWidth: true
                }
            }
        }
    }

    MessageLoader {
        id: messageLoader
        onMessageChanged: {
            root.message = message
            if (root.itemId > 0) root.mailActions.item = message ? item : undefined
        }
    }

    Binding {
        target: messageLoader
        property: root.itemId > 0 ? "itemId" : "item"
        value: root.itemId > 0 ? root.itemId : root.emptyItem
        when: root.itemId > 0 || root.emptyItem !== undefined
    }
}
// qmllint enable unresolved-type missing-type
