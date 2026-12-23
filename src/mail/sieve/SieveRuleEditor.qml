// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.formcard as FormCard
import org.kde.ki18n
import org.kde.merkuro.mail.sieve

FormCard.FormCardPage {
    id: root

    required property SieveManager manager
    property string script
    property int row: -1
    /*! Whether the page was opened on its own instead of from the list of rules. */
    property bool dialog: false
    property bool ready: true
    property bool saved: false
    readonly property bool unsavedChanges: root.draft.modified && !root.saved
    readonly property SieveRuleDraft draft: SieveRuleDraft {}
    readonly property bool canSearchBody: root.draft.canSearchBody
    readonly property bool canSave: root.ready && !root.saved && root.draft.valid && (root.draft.modified || root.row === -1) && root.manager.connectedToServer && !root.manager.busy

    title: root.row === -1 ? KI18n.i18nc("@title", "New Rule") : KI18n.i18nc("@title", "Edit Rule")

    function closePage(): void {
        if (root.dialog) {
            root.Kirigami.PageStack.closeDialog();
        } else {
            root.Kirigami.PageStack.pop();
        }
    }

    Component.onCompleted: root.draft.load(root.manager.scriptModel, root.script, root.row)

    onBackRequested: event => {
        if (root.unsavedChanges) {
            event.accepted = true;
            discardDialog.open();
        }
    }

    header: SieveMessages {
        manager: root.manager

        Kirigami.InlineMessage {
            Layout.fillWidth: true
            position: Kirigami.InlineMessage.Position.Header
            visible: root.dialog && root.ready && !root.saved && root.script !== root.manager.activeScript
            type: Kirigami.MessageType.Warning
            text: KI18n.i18nc("@info", "The script “%1” is inactive. The rule won't be applied until you activate the script in the settings.", root.script)
        }
    }

    Connections {
        target: root.manager
        function onRulesSaved(): void {
            root.saved = true;
        }
        // The first script still has to be activated after saving it.
        function onChanged(): void {
            if (root.saved && !root.manager.busy && root.manager.errorMessage.length === 0) {
                root.closePage();
            }
        }
    }

    QQC2.Dialog {
        id: discardDialog

        parent: root.QQC2.Overlay.overlay
        anchors.centerIn: parent
        modal: true
        title: KI18n.i18nc("@title:dialog", "Discard Changes?")
        standardButtons: QQC2.Dialog.Discard | QQC2.Dialog.Cancel
        onDiscarded: {
            close();
            root.closePage();
        }
    }

    QQC2.Dialog {
        id: deleteDialog

        parent: root.QQC2.Overlay.overlay
        anchors.centerIn: parent
        modal: true
        title: KI18n.i18nc("@title:dialog", "Delete Rule?")
        standardButtons: QQC2.Dialog.Yes | QQC2.Dialog.Cancel
        onAccepted: root.manager.removeRule(root.script, root.row)

        QQC2.Label {
            text: KI18n.i18nc("@info", "This can't be undone.")
        }
    }

    FormCard.FormHeader {
        visible: root.ready
        title: KI18n.i18nc("@title:group", "Conditions")
    }

    FormCard.FormCard {
        visible: root.ready
        autoSeparators: true

        FormCard.FormComboBoxDelegate {
            text: KI18n.i18nc("@label:listbox", "Apply this rule if")
            model: [
                KI18n.i18nc("@item:inlistbox Apply this rule if", "All conditions match"),
                KI18n.i18nc("@item:inlistbox Apply this rule if", "Any condition matches")
            ]
            visible: root.draft.count > 1
            currentIndex: root.draft.matchAll ? 0 : 1
            onActivated: index => root.draft.matchAll = index === 0
        }

        Repeater {
            model: root.draft

            FormCard.AbstractFormDelegate {
                id: condition

                required property var model
                required property int index

                background: null
                focusPolicy: Qt.NoFocus

                contentItem: GridLayout {
                    columns: condition.width > Kirigami.Units.gridUnit * 28 ? 4 : 2
                    columnSpacing: Kirigami.Units.smallSpacing
                    rowSpacing: Kirigami.Units.smallSpacing

                    QQC2.ComboBox {
                        Layout.fillWidth: parent.columns === 2
                        textRole: "text"
                        valueRole: "value"
                        model: [
                            ...(root.canSearchBody ? [{ text: KI18n.i18nc("@item:inlistbox Part of an email", "Anywhere"), value: SieveRuleDraft.Anywhere }] : []),
                            { text: KI18n.i18nc("@item:inlistbox Part of an email", "From"), value: SieveRuleDraft.From },
                            { text: KI18n.i18nc("@item:inlistbox Part of an email", "To or CC"), value: SieveRuleDraft.Recipient },
                            { text: KI18n.i18nc("@item:inlistbox Part of an email", "Subject"), value: SieveRuleDraft.Subject },
                            { text: KI18n.i18nc("@item:inlistbox Part of an email", "Mailing list"), value: SieveRuleDraft.MailingList },
                            ...(root.canSearchBody ? [{ text: KI18n.i18nc("@item:inlistbox Part of an email", "Body"), value: SieveRuleDraft.Body }] : []),
                            { text: KI18n.i18nc("@item:inlistbox Part of an email", "Other header"), value: SieveRuleDraft.Header }
                        ]
                        // The model depends on the server, which resets the index.
                        onModelChanged: currentIndex = Qt.binding(() => model.findIndex(field => field.value === condition.model.field))
                        currentIndex: model.findIndex(field => field.value === condition.model.field)
                        Accessible.name: KI18n.i18nc("@label:listbox", "Part of the message")
                        onActivated: condition.model.field = currentValue
                    }

                    QQC2.ComboBox {
                        Layout.fillWidth: parent.columns === 2
                        textRole: "text"
                        valueRole: "value"
                        model: [
                            { text: KI18n.i18nc("@item:inlistbox Filter condition", "contains"), value: SieveRuleDraft.Contains },
                            { text: KI18n.i18nc("@item:inlistbox Filter condition", "does not contain"), value: SieveRuleDraft.DoesNotContain },
                            { text: KI18n.i18nc("@item:inlistbox Filter condition", "is"), value: SieveRuleDraft.Is },
                            { text: KI18n.i18nc("@item:inlistbox Filter condition", "is not"), value: SieveRuleDraft.IsNot },
                            { text: KI18n.i18nc("@item:inlistbox Filter condition with * and ? as wildcards", "matches"), value: SieveRuleDraft.Matches },
                            { text: KI18n.i18nc("@item:inlistbox Filter condition with * and ? as wildcards", "does not match"), value: SieveRuleDraft.DoesNotMatch },
                            ...(root.draft.hasDomain(condition.model.field) ? [
                                { text: KI18n.i18nc("@item:inlistbox Filter condition", "domain is"), value: SieveRuleDraft.DomainIs },
                                { text: KI18n.i18nc("@item:inlistbox Filter condition", "domain is not"), value: SieveRuleDraft.DomainIsNot }
                            ] : [])
                        ]
                        // The model depends on the field, which resets the index.
                        onModelChanged: currentIndex = Qt.binding(() => condition.model.match)
                        currentIndex: condition.model.match
                        Accessible.name: KI18n.i18nc("@label:listbox", "Comparison")
                        onActivated: condition.model.match = currentValue
                    }

                    QQC2.TextField {
                        Layout.fillWidth: true
                        Layout.columnSpan: parent.columns === 2 ? 2 : 1
                        visible: condition.model.field === SieveRuleDraft.Header
                        text: condition.model.header
                        placeholderText: KI18n.i18nc("@info:placeholder", "Header name")
                        Accessible.name: placeholderText
                        onTextEdited: condition.model.header = text
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Layout.columnSpan: parent.columns === 2 ? 2 : 1
                        spacing: Kirigami.Units.smallSpacing

                        QQC2.TextField {
                            Layout.fillWidth: true
                            text: condition.model.value
                            placeholderText: KI18n.i18nc("@info:placeholder", "Text to search for")
                            Accessible.name: placeholderText
                            onTextEdited: condition.model.value = text
                        }

                        QQC2.ToolButton {
                            text: KI18n.i18nc("@action:button", "Remove Condition")
                            icon.name: "list-remove-symbolic"
                            display: QQC2.AbstractButton.IconOnly
                            enabled: root.draft.count > 1
                            onClicked: root.draft.removeCondition(condition.index)

                            QQC2.ToolTip.text: text
                            QQC2.ToolTip.visible: hovered
                            QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
                        }
                    }
                }
            }
        }

        FormCard.FormButtonDelegate {
            text: KI18n.i18nc("@action:button", "Add Condition")
            icon.name: "list-add-symbolic"
            onClicked: root.draft.addCondition()
        }
    }

    FormCard.FormHeader {
        visible: root.ready
        title: KI18n.i18nc("@title:group Actions of a filter rule", "Then")
    }

    FormCard.FormCard {
        visible: root.ready
        autoSeparators: true

        FormCard.FormCheckDelegate {
            visible: root.draft.canSetFlags
            text: KI18n.i18nc("@option:check", "Mark as read")
            checked: root.draft.markRead
            onToggled: root.draft.markRead = checked
        }

        FormCard.FormCheckDelegate {
            visible: root.draft.canSetFlags
            text: KI18n.i18nc("@option:check", "Mark as important")
            checked: root.draft.flag
            onToggled: root.draft.flag = checked
        }

        FormCard.FormCheckDelegate {
            visible: root.draft.canMove
            text: KI18n.i18nc("@option:check", "Move to a folder")
            checked: root.draft.move
            enabled: !root.draft.discard
            onToggled: root.draft.move = checked
        }

        FormCard.FormComboBoxDelegate {
            id: folder

            // Keep folders which don't exist anymore selectable.
            readonly property list<string> folders: root.draft.folder.length === 0 || root.manager.folders.includes(root.draft.folder)
                ? root.manager.folders : [root.draft.folder, ...root.manager.folders]

            visible: root.draft.move
            text: KI18n.i18nc("@label:listbox", "Folder")
            model: folder.folders
            currentIndex: folder.folders.indexOf(root.draft.folder)
            onActivated: index => root.draft.folder = folder.folders[index]
        }

        FormCard.FormCheckDelegate {
            visible: root.draft.move && root.draft.canCreateFolder
            text: KI18n.i18nc("@option:check", "Create the folder if it doesn't exist")
            checked: root.draft.createFolder
            onToggled: root.draft.createFolder = checked
        }

        FormCard.FormCheckDelegate {
            text: KI18n.i18nc("@option:check", "Forward")
            checked: root.draft.copy
            onToggled: root.draft.copy = checked
        }

        FormCard.FormTextFieldDelegate {
            visible: root.draft.copy
            label: KI18n.i18nc("@label:textbox", "Forward to")
            placeholderText: KI18n.i18nc("@info:placeholder", "email@example.com")
            inputMethodHints: Qt.ImhEmailCharactersOnly
            text: root.draft.copyTo
            onTextEdited: root.draft.copyTo = text
        }

        FormCard.FormCheckDelegate {
            visible: root.draft.copy && !root.draft.move && !root.draft.discard
            text: KI18n.i18nc("@option:check", "Keep a copy in the mailbox")
            description: root.draft.canKeepCopy ? "" : KI18n.i18nc("@info", "Not supported by the server. The message will only be forwarded.")
            enabled: root.draft.canKeepCopy
            checked: root.draft.keepCopy
            onToggled: root.draft.keepCopy = checked
        }

        FormCard.FormCheckDelegate {
            visible: root.draft.canReply
            text: KI18n.i18nc("@option:check", "Reply automatically")
            checked: root.draft.reply
            onToggled: root.draft.reply = checked
        }

        FormCard.FormTextFieldDelegate {
            visible: root.draft.reply
            label: KI18n.i18nc("@label:textbox", "Subject")
            placeholderText: KI18n.i18nc("@info:placeholder", "Optional")
            text: root.draft.replySubject
            onTextEdited: root.draft.replySubject = text
        }

        FormCard.FormTextAreaDelegate {
            visible: root.draft.reply
            label: KI18n.i18nc("@label:textbox", "Message")
            text: root.draft.replyMessage
            onTextChanged: root.draft.replyMessage = text
        }

        FormCard.FormSpinBoxDelegate {
            visible: root.draft.reply
            label: KI18n.i18nc("@label:spinbox", "Days between replies to the same sender (0 for the server's default)")
            from: 0
            to: 365
            value: root.draft.replyDays
            onValueChanged: root.draft.replyDays = value
        }

        FormCard.FormTextFieldDelegate {
            visible: root.draft.reply
            label: KI18n.i18nc("@label:textbox", "Your addresses")
            placeholderText: KI18n.i18nc("@info:placeholder", "Optional, separated by commas")
            inputMethodHints: Qt.ImhEmailCharactersOnly
            text: root.draft.replyAddresses
            onTextEdited: root.draft.replyAddresses = text
        }

        FormCard.FormCheckDelegate {
            text: KI18n.i18nc("@option:check", "Delete permanently")
            description: KI18n.i18nc("@info", "The message won't be moved to the trash.")
            checked: root.draft.discard
            enabled: !root.draft.move
            onToggled: root.draft.discard = checked
        }

        FormCard.FormCheckDelegate {
            text: KI18n.i18nc("@option:check", "Continue to apply other rules")
            checked: root.draft.continueProcessing
            onToggled: root.draft.continueProcessing = checked
        }
    }

    FormCard.FormHeader {
        visible: root.ready
        title: KI18n.i18nc("@title:group", "Rule")
    }

    FormCard.FormCard {
        visible: root.ready
        autoSeparators: true

        FormCard.FormTextFieldDelegate {
            label: KI18n.i18nc("@label:textbox", "Name")
            placeholderText: KI18n.i18nc("@info:placeholder", "Optional")
            text: root.draft.name
            onTextEdited: root.draft.name = text
        }

        FormCard.FormSwitchDelegate {
            text: KI18n.i18nc("@option:check", "Enabled")
            checked: root.draft.ruleEnabled
            onToggled: root.draft.ruleEnabled = checked
        }

        FormCard.FormButtonDelegate {
            visible: root.row !== -1
            text: KI18n.i18nc("@action:button", "Delete Rule…")
            icon.name: "edit-delete"
            enabled: root.manager.connectedToServer && !root.manager.busy
            onClicked: deleteDialog.open()
        }
    }

    footer: QQC2.ToolBar {
        contentItem: QQC2.DialogButtonBox {
            standardButtons: QQC2.DialogButtonBox.Save | QQC2.DialogButtonBox.Cancel
            onAccepted: root.manager.saveRule(root.draft)
            onRejected: {
                if (root.unsavedChanges) {
                    discardDialog.open();
                } else {
                    root.closePage();
                }
            }
            Component.onCompleted: standardButton(QQC2.DialogButtonBox.Save).enabled = Qt.binding(() => root.canSave)
        }
    }
}
