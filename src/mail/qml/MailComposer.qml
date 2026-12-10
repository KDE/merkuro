// SPDX-FileCopyrightText: 2023 Aakarsh MJ <mj.akarsh@gmail.com>
// SPDX-FileCopyrightText: 2021 Carl Schwan <carlschwan@kde.org>
// SPDX-License-Identifier: LGPL-2.1-only OR LGPL-3.0-only OR LicenseRef-KDE-Accepted-LGPL

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Dialogs
import QtQuick.Layouts
import org.kde.akonadi as Akonadi
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.components as Components
import org.kde.kirigamiaddons.formcard as FormCard
import QtQuick.Controls as QQC2
import org.kde.merkuro.mail
import org.kde.merkuro.components as MerkuroComponents
// The identity model is registered at runtime but omitted from the dependency's QML type metadata.
// qmllint disable unused-imports
import org.kde.kidentitymanagement 1.0 as KIdentityManagement
// qmllint enable unused-imports
import org.kde.ki18n

Kirigami.ScrollablePage {
    id: mailComposition
    title: initialSubject.length > 0 ? initialSubject : editingDraft
        ? KI18n.i18nc("@title:window", "Edit Draft")
        : KI18n.i18nc("@title:window", "New Message")
    leftPadding: 0
    rightPadding: 0
    bottomPadding: 0
    topPadding: Kirigami.Units.largeSpacing

    property Akonadi.item draftItem
    property bool editingDraft: false
    property bool draftLoadFailed: false
    signal draftChanged()

    property string initialTo: ""
    property string initialCc: ""
    property string initialSubject: ""
    property string initialBody: ""
    property string insertedSignature: ""
    property string errorMessage: ""
    property bool closeApproved: false
    readonly property Kirigami.ApplicationWindow appWindow: mailComposition.QQC2.ApplicationWindow.window as Kirigami.ApplicationWindow

    function finishClosing(): void {
        mailComposition.closeApproved = true;
        mailComposition.Kirigami.PageStack.closeDialog();
    }

    function hasDraftChanges(): bool {
        return mailClient.hasDraftChanges(identity.currentValue ?? 0, subjectText.text, mailContent.text);
    }

    function requestClose(): void {
        if (mailClient.busy || closeWarning.visible) {
            return;
        }
        if (mailComposition.hasDraftChanges()) {
            closeWarning.openDialog();
        } else {
            mailComposition.finishClosing();
        }
    }

    onBackRequested: function(event: var): void {
        if (Kirigami.Settings.isMobile) {
            event.accepted = true;
            mailComposition.requestClose();
        }
    }

    // PageRow also connects Escape directly to closing the layer.
    Keys.forwardTo: Kirigami.Settings.isMobile ? [backKeys] : []

    Item {
        id: backKeys

        Keys.onPressed: function(event: KeyEvent): void {
            if (event.key === Qt.Key_Escape || event.key === Qt.Key_Back) {
                event.accepted = true;
                mailComposition.requestClose();
            }
        }
    }

    Connections {
        target: Kirigami.Settings.isMobile ? null : mailComposition.appWindow

        function onClosing(event: CloseEvent): void {
            if (!mailComposition.closeApproved && (mailClient.busy || mailComposition.hasDraftChanges())) {
                event.accepted = false;
                mailComposition.requestClose();
            }
        }
    }

    function updateSignature(): void {
        const cursorPosition = mailContent.cursorPosition;
        if (mailComposition.insertedSignature.length > 0 && mailContent.text.endsWith(mailComposition.insertedSignature)) {
            mailContent.remove(mailContent.length - mailComposition.insertedSignature.length, mailContent.length);
        }
        const signature = mailClient.signature(identity.currentValue);
        mailComposition.insertedSignature = signature.length > 0 ? "\n\n" + signature : "";
        mailContent.insert(mailContent.length, mailComposition.insertedSignature);
        mailContent.cursorPosition = Math.min(cursorPosition, mailContent.length);
    }

    function requestSend(sendLater: bool): void {
        const warnings = mailClient.state.sendWarnings(subjectText.text, mailContent.text, mailComposition.insertedSignature);
        if (warnings.length === 0) {
            mailComposition.continueSending(sendLater);
            return;
        }

        sendWarningLoader.sendLater = sendLater;
        sendWarningLoader.warnings = warnings.join("\n\n");
        sendWarningLoader.active = true;
    }

    function continueSending(sendLater: bool): void {
        if (sendLater) {
            const dialog = mailComposition.sendLaterDialogComponent.createObject(mailComposition, {
                mailClient: mailClient,
                identity: identity.currentValue,
                subject: subjectText.text,
                mailContent: mailContent.text
            }) as QQC2.Dialog;
            dialog.open();
        } else {
            mailClient.setDeliveryMode(MailClient.DeliveryMode.Now);
            mailClient.send(identity.currentValue, subjectText.text, mailContent.text);
        }
    }

    Component.onCompleted: {
        if (mailComposition.editingDraft) {
            const error = mailClient.loadDraft(mailComposition.draftItem);
            if (error.length > 0) {
                mailComposition.draftLoadFailed = true;
                mailComposition.errorMessage = error;
            } else {
                mailComposition.initialSubject = mailClient.state.subject;
                mailComposition.initialBody = mailClient.state.body;
                identity.currentIndex = identity.indexOfValue(mailClient.state.identityUoid);
                const signature = mailClient.signature(identity.currentValue ?? 0);
                if (signature.length > 0 && mailComposition.initialBody.endsWith("\n\n" + signature)) {
                    mailComposition.insertedSignature = "\n\n" + signature;
                }
            }
        } else {
            mailClient.headerModel.setRecipients([mailComposition.initialTo], [mailComposition.initialCc], [], []);
            mailComposition.updateSignature();
        }
        mailClient.captureInitialDraft(identity.currentValue ?? 0, subjectText.text, mailContent.text);
    }

    function showNotification(message: string): void {
        const window = (mailComposition.appWindow?.transientParent as Kirigami.ApplicationWindow) ?? mailComposition.appWindow;
        window?.showPassiveNotification(message);
    }

    MailClient {
        id: mailClient

        onDraftSaved: function(folderName: string): void {
            mailComposition.showNotification(folderName.length > 0
                ? KI18n.i18nc("@info", "Draft saved to %1", folderName)
                : KI18n.i18nc("@info", "Draft saved"));
            mailComposition.draftChanged();
        }

        onDraftRemoved: mailComposition.draftChanged()
        onDraftCleanupFailed: function(error: string): void {
            mailComposition.showNotification(error);
        }

        onFinished: function(result: int, errorString: string): void {
            if (result === MailClient.ResultSuccess) {
                mailComposition.finishClosing();
            } else if (result !== MailClient.ResultCancelled) {
                mailComposition.errorMessage = errorString;
            }
        }
        onSendStateChanged: {
            if (mailClient.busy) {
                mailComposition.errorMessage = "";
            }
        }
    }

    GridLayout {
        enabled: !mailClient.busy && !mailComposition.draftLoadFailed
        columns: 2
        anchors.fill: parent

        QQC2.Label {
            text: KI18n.i18n("From:")
            Layout.leftMargin: Kirigami.Units.largeSpacing
        }

        QQC2.ComboBox {
            id: identity
            // qmllint disable import
            model: KIdentityManagement.IdentityModel {}
            // qmllint enable import
            textRole: "fullEmailAddress"
            valueRole: "uoid"
            delegate: QQC2.ItemDelegate {
                id: identityDelegate
                required property int index
                required property var model
                width: identity.width
                text: identityDelegate.model.display
                highlighted: identity.highlightedIndex === identityDelegate.index
            }
            onActivated: mailComposition.updateSignature()
            Layout.rightMargin: Kirigami.Units.largeSpacing
            Layout.fillWidth: true
        }

        Repeater {
            model: mailClient.headerModel
            QQC2.ComboBox {
                id: control
                required property int index
                required property int type
                Layout.row: control.index + 1
                Layout.column: 0
                Layout.leftMargin: Kirigami.Units.largeSpacing
                textRole: "text"
                valueRole: "value"
                Component.onCompleted: control.currentIndex = control.indexOfValue(control.type)
                onActivated: mailClient.headerModel.setType(control.index, control.currentValue)
                model: [
                    { value: MailHeaderModel.To, text: KI18n.i18n("To:") },
                    { value: MailHeaderModel.CC, text: KI18n.i18n("CC:") },
                    { value: MailHeaderModel.BCC, text: KI18n.i18n("BCC:") },
                    { value: MailHeaderModel.ReplyTo, text: KI18n.i18n("Reply-To:") },
                ]
            }
        }
        Repeater {
            model: mailClient.headerModel
            MerkuroComponents.RecipientField {
                id: controlsText
                required property int index
                required property string value
                Layout.row: controlsText.index + 1
                Layout.column: 1
                Layout.fillWidth: true
                Layout.rightMargin: Kirigami.Units.largeSpacing
                Accessible.name: KI18n.i18nc("@label", "Recipient")
                KeyNavigation.priority: KeyNavigation.BeforeItem
                onTextChanged: mailClient.headerModel.setValue(controlsText.index, controlsText.text)
                Component.onCompleted: controlsText.text = controlsText.value
            }
        }

        QQC2.Label {
            id: subject
            text: KI18n.i18n("Subject:")
            Layout.leftMargin: Kirigami.Units.largeSpacing
        }
        QQC2.TextField {
            id: subjectText
            text: mailComposition.initialSubject
            Layout.fillWidth: true
            Layout.rightMargin: Kirigami.Units.largeSpacing
            wrapMode: Text.Wrap
            KeyNavigation.priority: KeyNavigation.BeforeItem
            KeyNavigation.tab: mailContent
        }

        QQC2.Label {
            text: KI18n.i18nc("@label", "Security:")
            Layout.leftMargin: Kirigami.Units.largeSpacing
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.rightMargin: Kirigami.Units.largeSpacing

            QQC2.CheckBox {
                text: KI18n.i18nc("@option:check", "Sign message")
                checked: mailClient.state.sign
                onToggled: mailClient.state.sign = checked
            }

            QQC2.CheckBox {
                text: KI18n.i18nc("@option:check", "Encrypt message")
                checked: mailClient.state.encrypt
                onToggled: mailClient.state.encrypt = checked
            }

            QQC2.ComboBox {
                visible: mailClient.state.sign || mailClient.state.encrypt
                Accessible.name: KI18n.i18nc("@label", "Cryptography protocol")
                textRole: "text"
                valueRole: "value"
                model: [
                    { value: ComposerState.OpenPGP, text: KI18n.i18nc("@item:inlistbox", "OpenPGP") },
                    { value: ComposerState.SMime, text: KI18n.i18nc("@item:inlistbox", "S/MIME") },
                ]
                currentIndex: mailClient.state.cryptoProtocol === ComposerState.SMime ? 1 : 0
                onActivated: mailClient.state.cryptoProtocol = currentValue
            }

            Item {
                Layout.fillWidth: true
            }
        }

        QQC2.TextArea {
            id: mailContent
            text: mailComposition.initialBody
            Layout.columnSpan: 2
            Layout.fillWidth: true
            Layout.fillHeight: true
            background: Rectangle {
                color: Kirigami.Theme.backgroundColor
            }

            Kirigami.Theme.colorSet: Kirigami.Theme.View
            Kirigami.Theme.inherit: false

            textFormat: TextEdit.PlainText
            textMargin: 0
            padding: Kirigami.Units.largeSpacing
            wrapMode: TextEdit.Wrap
            KeyNavigation.priority: KeyNavigation.BeforeItem
            KeyNavigation.tab: attachment
        }
    }

    footer: QQC2.ToolBar {
        contentItem: ColumnLayout {
            Kirigami.InlineMessage {
                Layout.fillWidth: true
                visible: mailComposition.errorMessage.length > 0
                type: Kirigami.MessageType.Error
                text: mailComposition.errorMessage
            }

            RowLayout {
                visible: mailClient.busy
                Layout.fillWidth: true

                QQC2.BusyIndicator {
                    running: mailClient.busy
                }

                QQC2.Label {
                    Layout.fillWidth: true
                    text: mailClient.statusMessage
                }

                QQC2.ToolButton {
                    text: KI18n.i18nc("@action:button", "Cancel")
                    enabled: mailClient.canCancel
                    onClicked: mailClient.cancel()
                }
            }

            Flow {
                enabled: !mailClient.busy
                visible: attachments.count > 0
                spacing: Kirigami.Units.smallSpacing
                Repeater {
                    id: attachments
                    model: mailClient.attachmentModel
                    delegate: Kirigami.Chip {
                        required property string fileName
                        required property int index
                        required property url url
                        text: fileName

                        onRemoved: mailClient.attachmentModel.remove(index)
                        onClicked: if (url.toString().length > 0) Qt.openUrlExternally(url)
                    }
                }
            }
            RowLayout {
                enabled: !mailComposition.draftLoadFailed

                QQC2.ToolButton {
                    id: attachment
                    enabled: !mailClient.busy
                    icon.name: 'document-import'
                    KeyNavigation.priority: KeyNavigation.BeforeItem
                    KeyNavigation.tab: sendButton

                    text: KI18n.i18nc("@action:button", "Attach Document")
                    onClicked: attachmentFileDialog.open()

                    FileDialog {
                        id: attachmentFileDialog
                        onAccepted: mailClient.attachmentModel.addAttachment(attachmentFileDialog.selectedFile)
                    }
                }
                Item {
                    Layout.fillWidth: true
                }
                QQC2.Button {
                    id: sendButton
                    highlighted: true
                    enabled: !mailClient.busy
                    text: KI18n.i18n("Send")
                    icon.name: 'document-send'
                    onClicked: mailComposition.requestSend(false)
                }
                QQC2.ToolButton {
                    id: sendLaterButton
                    enabled: !mailClient.busy
                    text: KI18n.i18nc("@action:button", "Send Later")
                    icon.name: 'mail-queue-symbolic'
                    onClicked: mailComposition.requestSend(true)
                }
            }
        }
    }

    Components.MessageDialog {
        id: closeWarning

        parent: QQC2.Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(parent.width - 2 * Kirigami.Units.largeSpacing, Kirigami.Units.gridUnit * 26)
        closePolicy: QQC2.Popup.CloseOnEscape
        dialogType: Components.MessageDialog.Warning
        title: KI18n.i18nc("@title:dialog", "Save Draft?")
        subtitle: mailClient.state.encrypt
            ? KI18n.i18nc("@info", "Save this message to Drafts without encryption before closing?")
            : KI18n.i18nc("@info", "Save this message to Drafts before closing?")
        standardButtons: QQC2.Dialog.Save | QQC2.Dialog.Discard | QQC2.Dialog.Cancel

        Component.onCompleted: {
            closeWarning.standardButton(QQC2.Dialog.Save).text = KI18n.i18nc("@action:button", "Save Draft");
            closeWarning.standardButton(QQC2.Dialog.Cancel).text = KI18n.i18nc("@action:button", "Keep Editing");
        }

        onOpened: closeWarning.standardButton(QQC2.Dialog.Cancel).forceActiveFocus()
        onAccepted: mailClient.saveDraft(identity.currentValue, subjectText.text, mailContent.text)
        onDiscarded: {
            closeWarning.close();
            mailComposition.finishClosing();
        }
    }

    Loader {
        id: sendWarningLoader

        property bool sendLater
        property string warnings

        active: false
        onLoaded: {
            if (sendWarningLoader.status === Loader.Ready) {
                (sendWarningLoader.item as Components.MessageDialog).openDialog();
            }
        }

        sourceComponent: Components.MessageDialog {
            id: sendWarningDialog

            parent: QQC2.Overlay.overlay
            anchors.centerIn: parent
            width: Math.min(mailComposition.width - 2 * Kirigami.Units.largeSpacing, 25 * Kirigami.Units.gridUnit)
            dialogType: Components.MessageDialog.Warning
            title: KI18n.i18nc("@title:dialog", "Review Message Before Sending")
            subtitle: sendWarningLoader.warnings
            standardButtons: QQC2.Dialog.Ok | QQC2.Dialog.Cancel

            Component.onCompleted: {
                sendWarningDialog.standardButton(QQC2.Dialog.Ok).text = sendWarningLoader.sendLater
                    ? KI18n.i18nc("@action:button", "Continue to Schedule")
                    : KI18n.i18nc("@action:button", "Send Anyway");
                sendWarningDialog.standardButton(QQC2.Dialog.Cancel).text = KI18n.i18nc("@action:button", "Keep Editing");
            }
            onAccepted: mailComposition.continueSending(sendWarningLoader.sendLater)
            onClosed: sendWarningLoader.active = false
        }
    }

    property Component sendLaterDialogComponent: FormCard.FormCardDialog {
        id: sendLaterDialog
        autoSeparators: true

        property MailClient mailClient
        property int identity
        property string subject
        property string mailContent

        title: KI18n.i18nc("@title:dialog", "Schedule Send")
        standardButtons: QQC2.Dialog.Cancel | QQC2.Dialog.Ok

        onAccepted: {
            const mode = sendLaterManual.checked ? MailClient.DeliveryMode.Manual : MailClient.DeliveryMode.Scheduled;
            mailClient.setDeliveryMode(mode, sendLaterDatePicker.value);
            mailClient.send(identity, subject, mailContent);
        }
        onRejected: sendLaterDialog.close()
        onClosed: sendLaterDialog.destroy()

        FormCard.FormCheckDelegate {
            id: sendLaterManual
            text: KI18n.i18nc("@label", "Manual mode")
        }

        FormCard.FormDateTimeDelegate {
            id: sendLaterDatePicker
            enabled: !sendLaterManual.checked
            text: KI18n.i18nc("@label", "Send Date and Time")
        }
    }
}
