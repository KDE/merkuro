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
    required property int ruleRow
    required property string title
    required property string summary
    required property bool ruleEnabled
    required property bool editable
    required property bool outOfOffice
    property bool reorderable: true

    /*!
     * Emitted while the rule is dragged over the row \a index of the view, or with -1 once it is dropped.
     */
    signal draggedOver(index: int)
    /*!
     * Emitted to move the rule by \a offset rows.
     */
    signal moveRequested(offset: int)

    text: root.title

    // Only a child of the delegate can be dragged.
    contentItem: Item {
        implicitHeight: layout.implicitHeight

        RowLayout {
            id: layout

            width: parent.width
            spacing: Kirigami.Units.largeSpacing

            Kirigami.ListItemDragHandle {
                visible: root.reorderable
                listItem: layout
                listView: root.ListView.view
                incrementalMoves: false
                onMoveRequested: (oldIndex, newIndex) => {
                    if (dragActive) {
                        root.draggedOver(newIndex);
                    } else {
                        root.moveRequested(newIndex - oldIndex);
                    }
                }
                onDropped: (oldIndex, newIndex) => {
                    root.draggedOver(-1);
                    root.moveRequested(newIndex - oldIndex);
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: Kirigami.Units.smallSpacing
                opacity: root.ruleEnabled ? 1 : 0.6

                QQC2.Label {
                    Layout.fillWidth: true
                    text: root.title
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                }

                QQC2.Label {
                    Layout.fillWidth: true
                    text: root.summary
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    font: Kirigami.Theme.smallFont
                    color: Kirigami.Theme.disabledTextColor
                }
            }

            QQC2.Switch {
                visible: root.editable
                checked: root.ruleEnabled
                Accessible.name: KI18n.i18nc("@option:check %1 is the name of a filter rule", "Enable %1", root.title)
                onToggled: {
                    root.manager.setRuleEnabled(root.scriptName, root.ruleRow, checked);
                    checked = Qt.binding(() => root.ruleEnabled);
                }
            }
        }
    }
}
