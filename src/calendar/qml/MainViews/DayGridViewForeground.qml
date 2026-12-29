// SPDX-FileCopyrightText: 2024 Claudio Cambra <claudio.cambra@kde.org>
// SPDX-License-Identifier: GPL-2.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami

import org.kde.merkuro.calendar as Calendar
import org.kde.merkuro.components as MerkuroComponents

Column {
    id: root

    required property Item dragOverlay

    readonly property bool isDark: Calendar.CalendarUiUtils.darkMode

    required property MerkuroComponents.KDateTime startDate

    required property bool isCurrentView
    required property bool showDayIndicator
    required property bool dragDropEnabled

    required property int month
    required property int daysToShow
    required property real dayWidth
    required property real dayHeight
    required property int listViewSpacing

    required property var openOccurrence

    property int numberOfLinesShown: 0

    property bool compact: false
    readonly property real lineHeight: Kirigami.Units.gridUnit + Kirigami.Units.smallSpacing
    // Space for the number of the day
    readonly property real dayNumberHeight: compact ? Math.ceil(Kirigami.Units.gridUnit * 1.5) + Kirigami.Units.smallSpacing
        : Kirigami.Units.gridUnit + Kirigami.Units.largeSpacing * 1.5
    readonly property int maximumLines: Math.max(1, Math.floor((dayHeight - dayNumberHeight) / (lineHeight + listViewSpacing)))

    // Weeks
    Repeater {
        model: Calendar.MultiDayIncidenceModel {
            id: weeksModel
            periodLength: 7
            showTodos: Calendar.Config.showTodosInCalendarViews
            showSubTodos: Calendar.Config.showSubtodosInCalendarViews
            active: root.isCurrentView
            model: Calendar.IncidenceOccurrenceModel {
                start: root.startDate
                length: root.daysToShow
                calendar: Calendar.CalendarManager.calendar
                filter: Calendar.Filter
            }
        }

        // One row => one week
        Item {
            id: weekDelegate

            required property int index
            required property var incidences
            required property MerkuroComponents.KDateTime periodStartDate

            width: parent.width
            height: root.dayHeight
            clip: true

            // When not everything fits, the last line is for the number of hidden incidences
            readonly property int shownLines: incidences.length <= root.maximumLines ? incidences.length : root.maximumLines - 1
            readonly property list<int> hiddenIncidences: shownLines < incidences.length ? weeksModel.hiddenIncidencesPerDay(incidences, shownLines) : []

            ListView {
                id: linesRepeater

                anchors {
                    fill: parent
                    // Offset for date
                    topMargin: root.showDayIndicator ? root.dayNumberHeight : 0
                    rightMargin: spacing
                }

                clip: true
                interactive: false
                spacing: root.listViewSpacing

                onCountChanged: root.numberOfLinesShown = count

                model: weekDelegate.incidences
                delegate: Item {
                    id: line

                    required property int index
                    required property var modelData

                    height: root.lineHeight
                    width: ListView.view.width
                    visible: index < weekDelegate.shownLines

                    // Incidences
                    Repeater {
                        id: incidencesRepeater

                        // Not the list itself: Qt would create a role for each property of the incidences, for every line
                        model: line.modelData.length
                        delegate: Calendar.DayGridViewIncidenceDelegate {
                            required property int index

                            incidenceData: line.modelData[index]
                            month: root.month
                            themeTextColor: root.Kirigami.Theme.textColor
                            defaultFont: root.Kirigami.Theme.defaultFont
                            smallFont: root.Kirigami.Theme.smallFont
                            isDark: root.isDark

                            dayWidth: root.dayWidth
                            compact: root.compact
                            enabled: !root.compact || !Kirigami.Settings.isMobile
                            height: line.height
                            parentViewSpacing: root.spacing
                            horizontalSpacing: linesRepeater.spacing
                            openOccurrenceId: root.openOccurrence && root.openOccurrence.incidenceId ? root.openOccurrence.incidenceId : ""
                            dragDropEnabled: root.dragDropEnabled
                            dragOverlay: root.dragOverlay
                        }
                    }
                }

                Calendar.DayTapHandler {
                    id: listViewMenu
                    enabled: !root.compact || !Kirigami.Settings.isMobile
                    addDate: {
                        const baseDate = weekDelegate.periodStartDate
                        const rowDayIndex = Math.floor(clickX / root.dayWidth)
                        return baseDate.addDays(rowDayIndex)
                    }
                    onDeselect: Calendar.CalendarUiUtils.appMain.incidenceInfoViewer.close()
                }
            }

            Repeater {
                model: weekDelegate.hiddenIncidences.length

                QQC2.AbstractButton {
                    id: hiddenButton

                    required property int index
                    readonly property int count: weekDelegate.hiddenIncidences[index] ?? 0

                    x: index * (root.dayWidth + root.spacing)
                    y: linesRepeater.y + weekDelegate.shownLines * (root.lineHeight + linesRepeater.spacing)
                    width: root.dayWidth
                    height: root.lineHeight
                    visible: count > 0
                    text: i18nc("@action:button number of events that are not shown", "+%1", count)
                    Accessible.name: i18ncp("@action:button", "Show %1 more entry", "Show %1 more entries", count)

                    contentItem: QQC2.Label {
                        text: hiddenButton.text
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        font.pointSize: Kirigami.Theme.smallFont.pointSize
                        font.underline: hiddenButton.hovered
                        color: Kirigami.Theme.disabledTextColor
                    }

                    HoverHandler {
                        cursorShape: Qt.PointingHandCursor
                    }

                    onClicked: Calendar.CalendarUiUtils.openDayLayer(weekDelegate.periodStartDate.addDays(index))
                }
            }
        }
    }
}
