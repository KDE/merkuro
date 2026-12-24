// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.components as Components
import org.kde.kirigamiaddons.formcard as FormCard
import org.kde.ki18n
import org.kde.merkuro.mail.sieve

/*!
 * \brief Base of the pages editing a rule.
 */
FormCard.FormCardPage {
    id: root

    required property SieveManager manager
    property string script
    property int row: -1
    /*! Whether the page was opened on its own instead of from the list of rules. */
    property bool dialog: false
    property bool warnInactive: root.dialog
    property bool ready: true
    property bool saved: false
    readonly property bool unsavedChanges: root.draft.modified && !root.saved
    readonly property SieveRuleDraft draft: SieveRuleDraft {}
    readonly property bool canSave: root.ready && !root.saved && root.draft.valid && (root.draft.modified || root.row === -1) && root.manager.connectedToServer && !root.manager.busy

    function closePage(): void {
        if (root.dialog) {
            root.Kirigami.PageStack.closeDialog();
        } else {
            root.Kirigami.PageStack.pop();
        }
    }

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
            visible: root.warnInactive && root.ready && !root.saved && root.script !== root.manager.activeScript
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

    Components.MessageDialog {
        id: discardDialog

        parent: root.QQC2.Overlay.overlay
        dialogType: Components.MessageDialog.Warning
        title: KI18n.i18nc("@title:dialog", "Discard Changes?")
        subtitle: KI18n.i18nc("@info", "Your changes to this rule haven't been saved.")
        standardButtons: QQC2.Dialog.Discard | QQC2.Dialog.Cancel
        onDiscarded: {
            close();
            root.closePage();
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
