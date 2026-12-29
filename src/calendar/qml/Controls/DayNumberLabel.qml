// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

import QtQuick
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami

/*!
   \qmltype DayNumberLabel
   \inqmlmodule org.kde.merkuro.calendar
   \brief Number of a day, in a filled circle when it is today.
 */
QQC2.Label {
    id: root

    required property int day
    required property bool isToday

    width: Math.ceil(Kirigami.Units.gridUnit * 1.5)
    height: width
    horizontalAlignment: Text.AlignHCenter
    verticalAlignment: Text.AlignVCenter
    font.bold: isToday
    color: isToday ? Kirigami.Theme.highlightedTextColor : Kirigami.Theme.textColor
    text: day
    background: Rectangle {
        visible: root.isToday
        radius: height / 2
        color: Kirigami.Theme.highlightColor
    }
}
