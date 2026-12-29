// SPDX-FileCopyrightText: 2022 Claudio Cambra <claudio.cambra@gmail.com>

// SPDX-License-Identifier: GPL-2.0-or-later

import QtQuick
import org.kde.kirigami as Kirigami
import org.kde.merkuro.calendar as Calendar
import org.kde.merkuro.components

ColoredCheckbox {
    id: todoCheckbox

    property bool todoCompleted
    property int todoCompletion
    property var todoPtr

    color: incidenceColor
    radius: 100
    checked: todoCompleted || todoCompletion === 100
    onClicked: Calendar.CalendarUiUtils.completeTodo(todoPtr)

    indicator: Item {
        implicitHeight: Kirigami.Units.iconSizes.smallMedium
        implicitWidth: implicitHeight
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.verticalCenter: parent.verticalCenter

        // The icon draws the circle and progress when not checked,
        // the rectangle draws the background.

        Kirigami.Icon {
            isMask: true
            color: todoCheckbox.color
            anchors.fill: parent
            anchors.margins: parent.height * -0.16
            visible: !todoCheckbox.checked
            source: {
                if (todoCheckbox.todoCompletion >= 75) {
                    return 'task-process-3';
                }
                if (todoCheckbox.todoCompletion >= 50) {
                    return 'task-process-2';
                }
                if (todoCheckbox.todoCompletion >= 25) {
                    return 'task-process-1';
                }
                return 'task-process-0';
            }
        }
        Rectangle {
            anchors.fill: parent
            radius: todoCheckbox.radius
            border.color: todoCheckbox.checked ? todoCheckbox.color : Qt.rgba(0,0,0,0)
            color: todoCheckbox.checked ? todoCheckbox.color : Qt.alpha(todoCheckbox.color, 0.1)

            Kirigami.Icon {
                anchors.fill: parent
                anchors.margins: Math.round(parent.height * 0.15)
                source: "checkmark-symbolic"
                isMask: true
                color: Kirigami.ColorUtils.brightnessForColor(todoCheckbox.color) === Kirigami.ColorUtils.Light ? "black" : "white"
                visible: todoCheckbox.checked
            }
        }
    }
}
