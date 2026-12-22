// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.delegates as Delegates
import org.kde.ki18n
import org.kde.merkuro.mail.sieve

Delegates.RoundedTreeDelegate {
    id: root

    required property SieveManager manager
    required property string scriptName
    required property bool active
    required property bool editable
    required property string error

    signal editRequested()
    signal ruleRequested()

    text: root.scriptName

    contentItem: RowLayout {
        spacing: Kirigami.Units.smallSpacing

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0

            QQC2.Label {
                Layout.fillWidth: true
                text: root.scriptName
                textFormat: Text.PlainText
                font.bold: true
                elide: Text.ElideRight
            }

            QQC2.Label {
                Layout.fillWidth: true
                text: root.error.length > 0 ? root.error
                    : root.active ? KI18n.i18nc("@info:status", "Active") : KI18n.i18nc("@info:status", "Inactive")
                textFormat: Text.PlainText
                elide: Text.ElideRight
                font: Kirigami.Theme.smallFont
                color: root.error.length > 0 ? Kirigami.Theme.negativeTextColor : Kirigami.Theme.disabledTextColor
            }
        }

        QQC2.ToolButton {
            text: KI18n.i18nc("@action:button", "Create Rule")
            icon.name: "list-add"
            display: QQC2.AbstractButton.IconOnly
            enabled: root.editable
            onClicked: root.ruleRequested()

            QQC2.ToolTip.text: text
            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
        }

        QQC2.ToolButton {
            text: KI18n.i18nc("@action:button", "Edit Script")
            icon.name: "document-edit"
            display: QQC2.AbstractButton.IconOnly
            onClicked: root.editRequested()

            QQC2.ToolTip.text: text
            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
        }

        QQC2.Switch {
            checked: root.active
            Accessible.name: KI18n.i18nc("@option:check %1 is the name of a script", "Activate %1", root.scriptName)
            onToggled: {
                root.manager.setScriptActive(root.scriptName, checked);
                checked = Qt.binding(() => root.active);
            }
        }
    }
}
