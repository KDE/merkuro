// SPDX-FileCopyrightText: 2024 Claudio Cambra <claudio.cambra@kde.org>
// SPDX-License-Identifier: GPL-2.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami

import org.kde.merkuro.calendar as Calendar
import org.kde.merkuro.components as MerkuroComponents

Column {
    id: root

    required property Item dragOverlay

    readonly property alias dayLabelsBar: dayLabelsBarComponent
    required property Item parentGridView

    required property MerkuroComponents.KDateTime startDate
    required property int month

    readonly property MerkuroComponents.KDateTime currentDate: Calendar.DateTimeState.currentDate
    // Getting the components once makes this faster when we need them repeatedly
    readonly property int currentDay: currentDate.day
    readonly property int currentMonth: currentDate.month - 1
    readonly property int currentYear: currentDate.year

    required property real dayWidth
    required property real dayHeight
    required property int daysToShow
    required property int daysPerRow
    required property int numberOfRows
    required property int listViewSpacing

    required property bool isCurrentView
    required property bool showDayIndicator

    required property double weekHeaderWidth

    required property bool compact

    property bool completed: false

    function updateHolidays(): void {
        if (Calendar.Config.showHolidaysInCalendarViews) {
            Calendar.HolidayModel.loadDateRange(root.startDate, root.daysToShow);
        }
    }

    Component.onCompleted: {
        completed = true;
        updateHolidays();
    }
    onStartDateChanged: if (completed) updateHolidays()
    onDaysToShowChanged: if (completed) updateHolidays()

    Connections {
        target: Calendar.Config

        function onShowHolidaysInCalendarViewsChanged(): void {
            root.updateHolidays();
        }
    }

    anchors.fill: parent

    Calendar.DayLabelsBar {
        id: dayLabelsBarComponent

        startDate: root.startDate
        dayWidth: root.dayWidth
        daysToShow: root.daysPerRow
        spacing: root.spacing
        compact: root.compact

        anchors {
            leftMargin: Calendar.Config.showWeekNumbers ? root.weekHeaderWidth + root.spacing : 0
            left: parent.left
            right: parent.right
        }
    }

    Item {
        width: parent.width
        height: root.numberOfRows * (root.dayHeight + root.spacing) - root.spacing

        Calendar.MonthGridBackground {
            id: grid

            x: Calendar.Config.showWeekNumbers ? root.weekHeaderWidth + root.spacing : 0
            width: root.daysPerRow * (root.dayWidth + root.spacing) - root.spacing
            height: parent.height

            startDate: root.startDate
            currentDate: root.currentDate
            month: root.month + 1
            rows: root.numberOfRows
            columns: root.daysPerRow
            cellWidth: root.dayWidth
            cellHeight: root.dayHeight
            spacing: root.spacing
            holidayModel: Calendar.Config.showHolidaysInCalendarViews ? Calendar.HolidayModel : null
            dropCell: dropArea.containsDrag ? cellAt(dropArea.drag.x, dropArea.drag.y) : -1

            Kirigami.Theme.inherit: false
            Kirigami.Theme.colorSet: Kirigami.Theme.View
            color: Kirigami.Theme.backgroundColor
            otherMonthColor: Kirigami.Theme.alternateBackgroundColor
            todayColor: Kirigami.Theme.activeBackgroundColor
            holidayColor: Kirigami.Theme.negativeBackgroundColor
            dropColor: Kirigami.Theme.positiveBackgroundColor

            DropArea {
                id: dropArea

                anchors.fill: parent
                onDropped: drop => {
                    if (!root.isCurrentView) {
                        return;
                    }
                    const cell = grid.cellAt(drop.x, drop.y);
                    const date = grid.dateAt(cell);
                    if (date.sameDay(drop.source.occurrenceDate)) {
                        return;
                    }
                    const rect = grid.cellRect(cell);
                    const pos = mapToItem(root.dragOverlay, rect.x, rect.y);
                    drop.source.caughtX = pos.x + root.listViewSpacing;
                    drop.source.caughtY = root.showDayIndicator ?
                        pos.y + Kirigami.Units.gridUnit + Kirigami.Units.largeSpacing * 1.5 :
                        pos.y;
                    drop.source.caught = true;

                    const incidenceWrapper = Calendar.CalendarManager.createIncidenceWrapper();
                    incidenceWrapper.incidenceItem = Calendar.CalendarManager.incidenceItem(drop.source.incidencePtr);

                    let sameTimeOnDate = date;
                    sameTimeOnDate.hour = drop.source.occurrenceDate.hour;
                    sameTimeOnDate.minute = drop.source.occurrenceDate.minute;
                    const offset = drop.source.occurrenceDate.msecsTo(sameTimeOnDate);
                    Calendar.CalendarUiUtils.setUpIncidenceDateChange(incidenceWrapper, offset, offset, drop.source.occurrenceDate, drop.source)
                }
            }
        }

        // Week numbers
        Repeater {
            model: Calendar.Config.showWeekNumbers ? root.numberOfRows : 0

            QQC2.Label {
                required property int index

                y: index * (root.dayHeight + root.spacing)
                width: root.weekHeaderWidth
                height: root.dayHeight
                padding: Kirigami.Units.smallSpacing
                verticalAlignment: Qt.AlignTop
                horizontalAlignment: Qt.AlignHCenter
                text: Calendar.Utils.weekNumber(root.startDate.addDays(index * root.daysPerRow))
                background: Rectangle {
                    Kirigami.Theme.inherit: false
                    Kirigami.Theme.colorSet: Kirigami.Theme.View
                    color: Kirigami.Theme.backgroundColor
                }
            }
        }

        // Day numbers
        Repeater {
            model: root.showDayIndicator ? root.numberOfRows * root.daysPerRow : 0

            QQC2.Button {
                id: dayButton

                required property int index

                readonly property MerkuroComponents.KDateTime date: root.startDate.addDays(index)
                readonly property int day: date.day
                readonly property int month: date.month - 1
                readonly property bool isToday: day === root.currentDay && month === root.currentMonth && date.year === root.currentYear
                readonly property bool isCurrentMonth: month === root.month
                readonly property bool isHoliday: Calendar.Config.showHolidaysInCalendarViews
                    && Calendar.HolidayModel.revision >= 0
                    && Calendar.HolidayModel.isHoliday(date)
                readonly property string holidayText: isHoliday ? Calendar.HolidayModel.holidayNames(date).join("\n") : ""

                x: grid.x + (index % root.daysPerRow) * (root.dayWidth + root.spacing)
                y: Math.floor(index / root.daysPerRow) * (root.dayHeight + root.spacing)
                width: root.dayWidth
                // The incidences are too small to be tapped with a finger, the whole day is a button instead
                implicitHeight: root.compact && Kirigami.Settings.isMobile ? root.dayHeight :
                    root.compact ? compactDateLabel.height : dayNumberLayout.implicitHeight

                // The labels have their own padding, which aligns them with the names of the days
                padding: 0
                flat: true
                enabled: root.daysToShow > 1
                onClicked: Calendar.CalendarUiUtils.openDayLayer(dayButton.date)
                activeFocusOnTab: root.isCurrentView

                Accessible.name: dayButton.isToday && dayButton.width > Kirigami.Units.gridUnit * 5 ? todayLabel.text.replace(/<b>/g, '').replace(/<\/b>/g, '') : dayButton.date.toLocaleDateString(Locale.LongFormat)

                Calendar.DayNumberLabel {
                    id: compactDateLabel

                    anchors {
                        top: parent.top
                        topMargin: Math.round(Kirigami.Units.smallSpacing / 2)
                        horizontalCenter: parent.horizontalCenter
                    }
                    visible: root.compact
                    day: dayButton.day
                    isToday: dayButton.isToday
                    opacity: dayButton.isCurrentMonth ? 1 : 0.5
                }

                contentItem: RowLayout {
                    id: dayNumberLayout

                    QQC2.Label {
                        id: todayLabel

                        Layout.alignment: Qt.AlignLeft | Qt.AlignTop
                        padding: Kirigami.Units.smallSpacing
                        text: i18n("<b>Today</b>")
                        renderType: Text.QtRendering
                        color: Kirigami.Theme.highlightColor
                        visible: !root.compact && dayButton.isToday && dayButton.width > Kirigami.Units.gridUnit * 5
                    }
                    QQC2.Label {
                        id: holidayLabel

                        Layout.fillWidth: true
                        visible: !root.compact && Calendar.Config.showHolidaysInCalendarViews
                        text: dayButton.holidayText
                        color: Kirigami.Theme.negativeTextColor
                        font.bold: true
                        elide: Text.ElideRight
                        padding: Kirigami.Units.smallSpacing
                    }
                    QQC2.Label {
                        id: dateLabel

                        visible: !root.compact
                        Layout.alignment: Qt.AlignRight | Qt.AlignTop
                        text: dayButton.date.toLocaleDateString(dayButton.day == 1 ?
                        "d MMM" : "d")
                        renderType: Text.QtRendering
                        padding: Kirigami.Units.smallSpacing
                        color: dayButton.isToday ?
                            Kirigami.Theme.highlightColor :
                            (!dayButton.isCurrentMonth ? Kirigami.Theme.disabledTextColor : Kirigami.Theme.textColor)
                        font.bold: dayButton.isToday
                    }
                }
            }
        }
    }
}
