// SPDX-FileCopyrightText: 2021 Claudio Cambra <claudio.cambra@gmail.com>
// SPDX-License-Identifier: GPL-2.0-or-later

import QtQuick
import org.kde.kirigami as Kirigami
import org.kde.merkuro.calendar as Calendar
import org.kde.merkuro.components as MerkuroComponents

Kirigami.ShadowedRectangle {
    id: root

    required property color incidenceColor
    /*! The end of the incidence, to dim past incidences. */
    property MerkuroComponents.KDateTime incidenceEnd
    property bool isInDayGridView: false
    property bool isOpenOccurrence: false
    property bool reactToCurrentMonth: false
    property bool isInCurrentMonth: true
    property bool isDark: Calendar.CalendarUiUtils.darkMode
    property bool allDay: false
    property list<color> calendarColors
    // Width of the calendar color bar, for the delegate's left margin
    readonly property real contentInset: colorBar.active ? Kirigami.Units.smallSpacing : 0
    
    anchors.fill: parent
    color: isOpenOccurrence ? incidenceColor :
        Calendar.ColorUtils.incidenceBackgroundColor(incidenceColor, isDark, incidenceEnd, Calendar.Config.pastEventsTransparencyLevel)
    Behavior on color { ColorAnimation { duration: Kirigami.Units.shortDuration; easing.type: Easing.OutCubic } }
    opacity: !isInDayGridView || isOpenOccurrence || (isInCurrentMonth && allDay) ? 1 : 0
    Behavior on opacity { NumberAnimation { duration: Kirigami.Units.shortDuration; easing.type: Easing.OutCubic } }

    radius: Kirigami.Units.smallSpacing

    shadow.size: Kirigami.Units.largeSpacing
    shadow.color: Qt.rgba(0.0, 0.0, 0.0, 0.2)
    shadow.yOffset: 2

    border.width: 1
    border.color: Kirigami.ColorUtils.tintWithAlpha(color, Kirigami.Theme.textColor, 0.2)

    Loader {
        id: colorBar
        anchors {
            left: parent.left
            top: parent.top
            bottom: parent.bottom
            margins: root.border.width
        }
        width: root.contentInset
        active: root.calendarColors.length > 1
        sourceComponent: Calendar.CalendarColorBar {
            colors: root.calendarColors
            radius: Math.max(0, root.radius - root.border.width)
        }
    }
}
