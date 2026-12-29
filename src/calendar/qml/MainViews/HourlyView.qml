// SPDX-FileCopyrightText: 2021 Claudio Cambra <claudio.cambra@gmail.com>
// SPDX-License-Identifier: GPL-2.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami

import org.kde.merkuro.calendar as Calendar

Kirigami.Page {
    id: root

    readonly property Item dragOverlay: QQC2.Overlay.overlay
    objectName: switch(daysToShow) {
        case 1:
            return "dayView";
        case 3:
            return "threeDayView";
        case 5:
            return "workWeekView";
        case 7:
        default:
            return "weekView";
    }

    property int daysToShow: 7
    property bool dragDropEnabled: true

    // Navigation steps by page size: the work week shows five days but
    // pages in whole calendar weeks, so it steps seven days, not five.
    readonly property int navigationStep: daysToShow === 5 ? 7 : daysToShow

    readonly property var openOccurrence: applicationWindow().openOccurrence
    readonly property var mode: switch(daysToShow) {
        case 1:
            return Calendar.CalendarApplication.Day;
        case 3:
            return Calendar.CalendarApplication.ThreeDay;
        case 5:
            return Calendar.CalendarApplication.WorkWeek;
        case 7:
        default:
            return Calendar.CalendarApplication.Week;
    }

    required property QQC2.Action createEventAction

    readonly property bool swipeable: Calendar.Config.hourlyViewMode === Calendar.Config.SwipeableInternalHourlyView
    // On mobile, swiping replaces the buttons
    readonly property bool navigationButtonsVisible: !Kirigami.Settings.isMobile || !swipeable

    // Otherwise the page row takes the touch away from the pager during fast swipes
    Kirigami.ColumnView.preventStealing: swipeable

    readonly property Kirigami.Action previousAction: Kirigami.Action {
        icon.name: "go-previous"
        visible: root.navigationButtonsVisible
        text: switch (root.daysToShow) {
            case 1:
                return i18n("Previous Day")
            case 3:
                return i18n("Previous Three Days")
            case 5:
                return i18n("Previous Work Week")
            case 7:
                return i18n("Previous Week")
        }
        shortcut: StandardKey.MoveToPreviousPage
        onTriggered: Calendar.DateTimeState.addDays(-root.navigationStep)
        displayHint: Kirigami.DisplayHint.IconOnly
    }
    readonly property Kirigami.Action nextAction: Kirigami.Action {
        icon.name: "go-next"
        visible: root.navigationButtonsVisible
        text: switch (root.daysToShow) {
            case 1:
                return i18n("Next Day")
            case 3:
                return i18n("Next Three Days")
            case 5:
                return i18n("Next Work Week")
            case 7:
                return i18n("Next Week")
        }
        shortcut: StandardKey.MoveToNextPage
        onTriggered: Calendar.DateTimeState.addDays(root.navigationStep)
        displayHint: Kirigami.DisplayHint.IconOnly
    }
    readonly property Kirigami.Action todayAction: Kirigami.Action {
        icon.name: "go-jump-today"
        text: i18n("Now")
        shortcut: StandardKey.MoveToStartOfLine
        onTriggered: Calendar.DateTimeState.resetTime();
    }
    readonly property Kirigami.Action weekAction: Kirigami.Action {
        fromQAction: Calendar.CalendarApplication.action("open_week_view")
        text: i18nc("@action:inmenu open week view", "Week")
        checkable: true
        QQC2.ActionGroup.group: viewModeGroup
        checked: root.mode === Calendar.CalendarApplication.Week
    }
    readonly property Kirigami.Action workWeekAction: Kirigami.Action {
        fromQAction: Calendar.CalendarApplication.action("open_workweek_view")
        text: i18nc("@action:inmenu open work week view", "Work Week")
        checkable: true
        QQC2.ActionGroup.group: viewModeGroup
        checked: root.mode === Calendar.CalendarApplication.WorkWeek
    }
    readonly property Kirigami.Action threeDayAction: Kirigami.Action {
        fromQAction: Calendar.CalendarApplication.action("open_threeday_view")
        text: i18nc("@action:inmenu open 3 days view", "3 Days")
        checkable: true
        QQC2.ActionGroup.group: viewModeGroup
        checked: root.mode === Calendar.CalendarApplication.ThreeDay
    }
    readonly property Kirigami.Action dayAction: Kirigami.Action {
        fromQAction: Calendar.CalendarApplication.action("open_day_view")
        text: i18nc("@action:inmenu open day view", "Day")
        checkable: true
        QQC2.ActionGroup.group: viewModeGroup
        checked: root.mode === Calendar.CalendarApplication.Day
    }

    // Not using autoExclusive as it makes the buttons of ActionToolBar uncheck each other endlessly
    QQC2.ActionGroup {
        id: viewModeGroup
    }

    Kirigami.Theme.inherit: false
    Kirigami.Theme.colorSet: Kirigami.Theme.View

    background: Rectangle {
        color: Kirigami.Theme.backgroundColor
    }

    actions: [
        previousAction,
        nextAction,
        todayAction,
        createEventAction,
        weekAction,
        workWeekAction,
        threeDayAction,
        dayAction
    ]

    padding: 0

    titleDelegate: Calendar.ViewTitleDelegate {
        titleDateButton {
            range: true
            lastDate: Calendar.DateTimeState.selectedDate.addDays(root.daysToShow - 1)
        }
    }

    Calendar.CreateIncidenceButton {
        page: root
    }

    Loader {
        id: swipeableViewLoader

        anchors.fill: parent
        active: root.swipeable

        sourceComponent: SwipeableInternalHourlyView {
            anchors.fill: parent

            daysToShow: root.daysToShow
            dragDropEnabled: root.dragDropEnabled
            dragOverlay: root.dragOverlay
            openOccurrence: root.openOccurrence
        }
    }

    Loader {
        id: basicViewLoader

        anchors.fill: parent
        active: Calendar.Config.hourlyViewMode === Calendar.Config.BasicInternalHourlyView

        sourceComponent: BasicInternalHourlyView {
            anchors.fill: parent

            startDate: root.daysToShow === 7 ? Calendar.DateTimeState.firstDayOfWeek
                       : root.daysToShow === 5 ? (Qt.locale().firstDayOfWeek === Qt.Monday ? Calendar.DateTimeState.firstDayOfWeek
                                                  : Calendar.DateTimeState.firstDayOfWeek.addDays(1))
                       : Calendar.DateTimeState.selectedDate
            daysToShow: root.daysToShow
            dragDropEnabled: root.dragDropEnabled
            dragOverlay: root.dragOverlay
            openOccurrence: root.openOccurrence
        }
    }
}
