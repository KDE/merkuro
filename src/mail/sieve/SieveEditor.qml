// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami
import org.kde.ki18n
import org.kde.merkuro.mail.sieve

Kirigami.Page {
    id: root

    required property SieveManager manager
    readonly property bool activeScript: manager.selectedScript === manager.activeScript

    title: root.manager.selectedScript
    actions: [
        Kirigami.Action {
            text: KI18n.i18nc("@action", "Check")
            icon.name: "checkmark"
            enabled: !root.manager.busy && root.manager.selectedScript.length > 0
            onTriggered: root.manager.checkScript()
        },
        Kirigami.Action {
            text: KI18n.i18nc("@action", "Save")
            icon.name: "document-save"
            enabled: root.manager.dirty && !root.manager.busy
            onTriggered: root.manager.saveScript()
        },
        Kirigami.Action {
            text: KI18n.i18nc("@action", "Active")
            checkable: true
            checked: root.activeScript
            enabled: !root.manager.busy && !root.manager.dirty
            onTriggered: {
                root.manager.setScriptActive(root.manager.selectedScript, !root.activeScript);
                checked = Qt.binding(() => root.activeScript);
            }
        },
        Kirigami.Action {
            text: KI18n.i18nc("@action", "Delete Script…")
            icon.name: "edit-delete"
            enabled: !root.activeScript && !root.manager.dirty && !root.manager.busy
            displayHint: Kirigami.DisplayHint.AlwaysHide
            onTriggered: deleteDialog.open()
        }
    ]

    QQC2.Dialog {
        id: discardDialog

        parent: root.QQC2.Overlay.overlay
        anchors.centerIn: parent
        modal: true
        title: KI18n.i18nc("@title:dialog", "Discard Changes?")
        standardButtons: QQC2.Dialog.Discard | QQC2.Dialog.Cancel
        onDiscarded: {
            close();
            root.manager.discardChanges();
            root.Kirigami.PageStack.pop();
        }
    }

    QQC2.Dialog {
        id: deleteDialog

        parent: root.QQC2.Overlay.overlay
        anchors.centerIn: parent
        modal: true
        title: KI18n.i18nc("@title:dialog", "Delete Script?")
        standardButtons: QQC2.Dialog.Yes | QQC2.Dialog.Cancel
        onAccepted: {
            root.manager.deleteScript();
            root.Kirigami.PageStack.pop();
        }

        QQC2.Label {
            width: Math.min(implicitWidth, Kirigami.Units.gridUnit * 20)
            wrapMode: Text.WordWrap
            textFormat: Text.PlainText
            text: KI18n.i18nc("@info", "Delete “%1” from the server?", root.manager.selectedScript)
        }
    }

    header: SieveMessages {
        manager: root.manager
    }

    padding: 0

    contentItem: QQC2.ScrollView {
        QQC2.TextArea {
            text: root.manager.scriptText
            textFormat: TextEdit.PlainText
            wrapMode: TextEdit.NoWrap
            font: Kirigami.Theme.fixedWidthFont
            enabled: !root.manager.busy && root.manager.selectedScript.length > 0
            background: null
            Accessible.name: KI18n.i18nc("@label", "Sieve script")
            onTextChanged: root.manager.scriptText = text
            Component.onCompleted: root.manager.highlight(textDocument, Kirigami.Theme.backgroundColor.hslLightness < 0.5)
        }
    }

    background: Rectangle {
        Kirigami.Theme.colorSet: Kirigami.Theme.View
        Kirigami.Theme.inherit: false
        color: Kirigami.Theme.backgroundColor
    }


    onBackRequested: function(event): void {
        if (root.manager.dirty) {
            event.accepted = true;
            discardDialog.open();
        }
    }
}
