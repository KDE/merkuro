// SPDX-FileCopyrightText: 2022 Claudio Cambra <claudio.cambra@gmail.com>
// SPDX-License-Identifier: GPL-2.0-or-later

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami

import org.kde.merkuro.calendar as Calendar
import org.kde.merkuro.components as MerkuroComponents

Column {
    id: viewColumn

    required property Item dragOverlay

    required property var openOccurrence
    required property int daysToShow
    required property MerkuroComponents.KDateTime startDate

    readonly property MerkuroComponents.KDateTime startDateTime: startDate
    readonly property MerkuroComponents.KDateTime endDate: startDateTime.addDays(viewColumn.daysToShow)

    readonly property MerkuroComponents.KDateTime currentDate: Calendar.DateTimeState.currentDate
    readonly property int daysFromWeekStart: Calendar.Utils.fullDaysBetweenDates(startDateTime, currentDate) - 1

    readonly property int minutesFromStartOfDay: (currentDate.hour * 60) + currentDate.minute
    readonly property bool isDark: Calendar.CalendarUiUtils.darkMode
    property bool dragDropEnabled: true

    property int allDayViewDelegateHeight: Kirigami.Units.gridUnit + Kirigami.Units.smallSpacing

    property int periodLength: 15
    property real scrollbarWidth: 0
    readonly property real dayWidth: ((width - hourLabelWidth - leftPadding - scrollbarWidth) / daysToShow) - gridLineWidth
    readonly property real incidenceSpacing: Kirigami.Units.smallSpacing / 2
    readonly property real gridLineWidth: 1.0
    readonly property bool compact: width < Kirigami.Units.gridUnit * 30
    readonly property bool compactHeadings: compact && daysToShow > 1
    readonly property bool compactIncidences: compact && dayWidth < Kirigami.Units.gridUnit * 4
    readonly property font hourLabelFont: compact ? Kirigami.Theme.smallFont : Kirigami.Theme.defaultFont
    readonly property real hourLabelWidth: compact ?
        // 12 PM is one of the widest labels
        Math.ceil(hourLabelMetrics.boundingRect(hourLabels[11]).width) + Kirigami.Units.smallSpacing * 3 :
        hourLabelMetrics.boundingRect(hourLabels[0]).width + Kirigami.Units.largeSpacing * 2.5
    readonly property real periodHeight: Kirigami.Units.gridUnit

    property int multiDayLinesShown: 0
    property bool isCurrentItem: true

    property bool autoScrollToCurrentTime: true
    property bool completed: false

    property MerkuroComponents.KDateTime newEventStart: MerkuroComponents.KDateTimeFactory.invalid()

    function clearNewEvent(): void {
        newEventStart = MerkuroComponents.KDateTimeFactory.invalid();
    }

    onOpenOccurrenceChanged: clearNewEvent()
    onIsCurrentItemChanged: clearNewEvent()

    readonly property alias hourScrollView: hourlyView
    readonly property var hourLabels: compact ? Calendar.Utils.hourlyViewCompactHourLabels : Calendar.Utils.hourlyViewLocalisedHourLabels

    spacing: 0

    Connections {
        target: Calendar.DateTimeState
        function onSelectedDateChanged() {
            if (viewColumn.autoScrollToCurrentTime) {
                viewColumn.hourScrollView.setToCurrentTime();
            }
        }
    }

    function updateHolidays(): void {
        if (Calendar.Config.showHolidaysInCalendarViews) {
            Calendar.HolidayModel.loadDateRange(viewColumn.startDate, viewColumn.daysToShow);
            holidayRow.checkHolidays();
        }
    }

    onStartDateChanged: {
        clearNewEvent();
        if (completed) {
            updateHolidays();
        }
    }
    onDaysToShowChanged: if (completed) updateHolidays()

    Component.onCompleted: {
        completed = true;
        updateHolidays();
        if (viewColumn.autoScrollToCurrentTime) {
            viewColumn.hourScrollView.setToCurrentTime();
        }
    }

    Connections {
        target: Calendar.Config
        function onShowHolidaysInCalendarViewsChanged(): void {
            viewColumn.updateHolidays();
        }
    }

    Calendar.IncidenceOccurrenceModel {
        id: occurrences
        start: viewColumn.startDate
        length: viewColumn.daysToShow
        calendar: Calendar.CalendarManager.calendar
        filter: Calendar.Filter
    }

    FontMetrics {
        id: hourLabelMetrics
        font.family: viewColumn.hourLabelFont.family
        font.pointSize: viewColumn.hourLabelFont.pointSize
        font.bold: true
    }

    FontMetrics {
        id: fontMetrics
    }

    Row {
        id: headingRow
        width: viewColumn.width
        spacing: viewColumn.gridLineWidth

        Kirigami.Heading {
            id: weekNumberHeading

            width: viewColumn.hourLabelWidth - viewColumn.gridLineWidth
            anchors.bottom: parent.bottom
            horizontalAlignment: Text.AlignRight
            padding: Kirigami.Units.smallSpacing
            level: viewColumn.compactHeadings ? 4 : 2
            text: Calendar.Utils.weekNumber(viewColumn.startDate)
            color: Kirigami.Theme.disabledTextColor
            background: Rectangle {
                color: Kirigami.Theme.backgroundColor
            }
        }

        Repeater {
            id: dayHeadings

            model: viewColumn.daysToShow
            delegate: Rectangle {
                id: dayDelegate

                required property int index

                readonly property MerkuroComponents.KDateTime headingDate: viewColumn.startDate.addDays(index)
                readonly property bool isToday: headingDate.sameDay(viewColumn.currentDate)

                width: viewColumn.dayWidth
                implicitHeight: viewColumn.compactHeadings ? compactDayHeading.implicitHeight + Kirigami.Units.smallSpacing : dayHeading.implicitHeight
                color: Kirigami.Theme.backgroundColor

                Column {
                    id: compactDayHeading

                    visible: viewColumn.compactHeadings
                    width: parent.width

                    QQC2.Label {
                        width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        font: Kirigami.Theme.smallFont
                        color: dayDelegate.isToday ? Kirigami.Theme.highlightColor : Kirigami.Theme.disabledTextColor
                        text: dayDelegate.headingDate.toLocaleDateString("ddd")
                    }

                    QQC2.Label {
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: Math.ceil(Kirigami.Units.gridUnit * 1.5)
                        height: width
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        font.bold: true
                        color: dayDelegate.isToday ? Kirigami.Theme.highlightedTextColor : Kirigami.Theme.textColor
                        text: dayDelegate.headingDate.day
                        background: Rectangle {
                            visible: dayDelegate.isToday
                            radius: height / 2
                            color: Kirigami.Theme.highlightColor
                        }
                    }
                }

                Kirigami.Heading { // Heading is out of the button so the color isn't disabled when the button is
                    id: dayHeading

                    visible: !viewColumn.compactHeadings
                    width: parent.width
                    horizontalAlignment: Text.AlignRight
                    padding: Kirigami.Units.smallSpacing
                    level: 2
                    color: isToday ? Kirigami.Theme.highlightColor : Kirigami.Theme.textColor
                    text: {
                        const longText = dayDelegate.headingDate.toLocaleDateString("dddd <b>d</b>");
                        const mediumText = dayDelegate.headingDate.toLocaleDateString("ddd <b>d</b>");
                        const shortText = mediumText.slice(0,1) + " " + dayDelegate.headingDate.toLocaleDateString("<b>d</b>");


                        if (fontMetrics.boundingRect(longText).width < width) {
                            return longText;
                        } else if(fontMetrics.boundingRect(mediumText).width < width) {
                            return mediumText;
                        } else {
                            return shortText;
                        }
                    }
                }

                QQC2.Button {
                    height: parent.height
                    width: parent.width
                    activeFocusOnTab: viewColumn.isCurrentItem

                    flat: true
                    enabled: viewColumn.daysToShow === 7
                    Accessible.name: dayHeading.text.replace(/<\/?b>/g, '')
                    onClicked: {
                        Calendar.DateTimeState.selectedDate = dayDelegate.headingDate;
                        applicationWindow().pageStack.layers.push(Qt.resolvedUrl("HourlyView.qml"), {
                            daysToShow: 1,
                            createEventAction: applicationWindow().createAction
                        });
                    }
                }
            }
        }
        Rectangle { // Cover up the shadow of headerTopSeparator above the scrollbar
            color: Kirigami.Theme.backgroundColor
            height: parent.height
            width: viewColumn.scrollbarWidth
        }
    }

    WeekViewHolidayRow {
        id: holidayRow
        startDate: viewColumn.startDate
        daysToShow: viewColumn.daysToShow
        dayWidth: viewColumn.dayWidth
        hourLabelWidth: viewColumn.hourLabelWidth
        scrollbarWidth: viewColumn.scrollbarWidth
        showHolidaysConfig: Calendar.Config.showHolidaysInCalendarViews
    }

    Kirigami.Separator {
        id: headerTopSeparator
        width: viewColumn.width
        height: viewColumn.gridLineWidth
        z: -1
    }

    Item {
        id: allDayHeader
        width: viewColumn.width
        height: actualHeight
        visible: allDayViewLoader.active

        readonly property int minHeight: Kirigami.Units.gridUnit *2
        readonly property int maxHeight: viewColumn.height / 3
        readonly property int lineHeight: viewColumn.multiDayLinesShown > 0 ?
            viewColumn.multiDayLinesShown * (viewColumn.allDayViewDelegateHeight + viewColumn.incidenceSpacing) + Kirigami.Units.smallSpacing :
            0
        readonly property int defaultHeight: Math.min(lineHeight, maxHeight)
        property int actualHeight: {
            if (Calendar.Config.weekViewAllDayHeaderHeight === -1) {
                return defaultHeight;
            } else {
                return Calendar.Config.weekViewAllDayHeaderHeight;
            }
        }

        NumberAnimation {
            id: resetAnimation
            target: allDayHeader
            property: "height"
            to: allDayHeader.defaultHeight
            duration: Kirigami.Units.longDuration
            easing.type: Easing.InOutQuad
            onFinished: {
                Calendar.Config.weekViewAllDayHeaderHeight = -1;
                Calendar.Config.save();
                allDayHeader.actualHeight = allDayHeader.defaultHeight;
            }
        }

        Rectangle {
            id: headerBackground
            anchors.fill: parent
            color: Kirigami.Theme.backgroundColor
        }

        Kirigami.ShadowedRectangle {
            anchors.left: parent.left
            anchors.top: parent.bottom
            width: viewColumn.hourLabelWidth
            height: Calendar.Config.weekViewAllDayHeaderHeight !== -1 ?
                resetHeaderHeightButton.height :
                0
            visible: height !== 0
            z: -1
            corners.bottomRightRadius: Kirigami.Units.smallSpacing
            shadow.size: Kirigami.Units.largeSpacing
            shadow.color: Qt.rgba(0.0, 0.0, 0.0, 0.2)
            shadow.yOffset: 2
            shadow.xOffset: 2
            color: Kirigami.Theme.backgroundColor
            border.width: viewColumn.gridLineWidth
            border.color: headerBottomSeparator.color

            Behavior on height { NumberAnimation {
                duration: Kirigami.Units.shortDuration
                easing.type: Easing.InOutQuad
            } }

            Item {
                width: viewColumn.hourLabelWidth
                height: parent.height
                clip: true

                QQC2.ToolButton {
                    id: resetHeaderHeightButton
                    width: viewColumn.hourLabelWidth
                    text: i18nc("@action:button", "Reset")
                    onClicked: resetAnimation.start()
                }
            }
        }

        QQC2.Label {
            width: viewColumn.hourLabelWidth
            height: parent.height
            padding: Kirigami.Units.smallSpacing
            leftPadding: Kirigami.Units.largeSpacing
            verticalAlignment: Text.AlignTop
            horizontalAlignment: Text.AlignRight
            text: viewColumn.compact ? i18nc("@label events lasting the whole day", "All day") : i18n("All day or Multi day")
            wrapMode: Text.Wrap
            elide: Text.ElideRight
            font: Kirigami.Theme.smallFont
            color: Kirigami.Theme.disabledTextColor
        }

        Loader {
            id: allDayViewLoader
            anchors.fill: parent
            anchors.leftMargin: viewColumn.hourLabelWidth
            asynchronous: !viewColumn.isCurrentItem

            sourceComponent: Item {
                id: allDayViewItem
                implicitHeight: allDayHeader.actualHeight
                clip: true

                Repeater {
                    model: Calendar.MultiDayIncidenceModel {
                        periodLength: viewColumn.daysToShow
                        filters: Calendar.MultiDayIncidenceModel.AllDayOnly | Calendar.MultiDayIncidenceModel.MultiDayOnly
                        showTodos: Calendar.Config.showTodosInCalendarViews
                        showSubTodos: Calendar.Config.showSubtodosInCalendarViews
                        active: viewColumn.isCurrentItem
                        model: occurrences
                    }

                    Layout.topMargin: Kirigami.Units.largeSpacing

                    // One row => one week
                    Item {
                        id: weekDelegate

                        required property int index
                        required property var incidences
                        required property MerkuroComponents.KDateTime periodStartDate

                        width: allDayViewItem.width
                        implicitHeight: allDayHeader.actualHeight
                        clip: true

                        RowLayout {
                            width: parent.width
                            height: parent.height
                            spacing: viewColumn.gridLineWidth

                            Item {
                                readonly property MerkuroComponents.KDateTime startDate: weekDelegate.periodStartDate

                                Layout.fillWidth: true
                                Layout.fillHeight: true

                                QQC2.ScrollView {
                                    id: linesListViewScrollView

                                    anchors.fill: parent

                                    QQC2.ScrollBar.horizontal.policy: QQC2.ScrollBar.AlwaysOff

                                    ListView {
                                        id: linesRepeater
                                        Layout.fillWidth: true
                                        Layout.rightMargin: spacing

                                        clip: true
                                        spacing: viewColumn.incidenceSpacing

                                        model: weekDelegate.incidences
                                        onCountChanged: viewColumn.multiDayLinesShown = count
                                        delegate: Item {
                                            id: line

                                            required property var modelData

                                            height: Kirigami.Units.gridUnit + Kirigami.Units.smallSpacing
                                            width: ListView.view.width

                                            // Incidences
                                            Repeater {
                                                id: allDayIncidencesRepeater

                                                // Not the list itself: Qt would create a role for each property of the incidences, for every line
                                                model: line.modelData.length

                                                delegate: Calendar.DayGridViewIncidenceDelegate {
                                                    required property int index

                                                    incidenceData: line.modelData[index]
                                                    themeTextColor: viewColumn.Kirigami.Theme.textColor
                                                    defaultFont: viewColumn.Kirigami.Theme.defaultFont
                                                    smallFont: viewColumn.Kirigami.Theme.smallFont
                                                    dayWidth: viewColumn.dayWidth
                                                    compact: viewColumn.compactIncidences
                                                    height: viewColumn.allDayViewDelegateHeight
                                                    parentViewSpacing: viewColumn.gridLineWidth
                                                    horizontalSpacing: linesRepeater.spacing
                                                    openOccurrenceId: viewColumn.openOccurrence?.incidenceId ?? ""
                                                    isDark: viewColumn.isDark
                                                    reactToCurrentMonth: false
                                                    dragDropEnabled: viewColumn.dragDropEnabled
                                                    dragOverlay: viewColumn.dragOverlay
                                                }
                                            }
                                        }

                                        ListView {
                                            id: allDayIncidencesBackgroundView
                                            anchors.fill: parent
                                            spacing: viewColumn.gridLineWidth
                                            orientation: Qt.Horizontal
                                            z: -1

                                            Kirigami.Separator {
                                                anchors.fill: parent
                                                anchors.rightMargin: viewColumn.scrollbarWidth
                                                z: -1
                                            }

                                            model: viewColumn.daysToShow
                                            delegate: Rectangle {
                                                id: multiDayViewBackground

                                                required property int index

                                                readonly property MerkuroComponents.KDateTime date: viewColumn.startDate.addDays(index)
                                                readonly property bool isToday: date.sameDay(viewColumn.currentDate)
                                                readonly property bool isHoliday: Calendar.HolidayModel.revision >= 0 && Calendar.HolidayModel.isHoliday(date)
                                                readonly property color bgColor: {
                                                    if (Calendar.Config.showHolidaysInCalendarViews && isHoliday) {
                                                        return Kirigami.Theme.negativeBackgroundColor
                                                    } else if (multiDayViewIncidenceDropArea.containsDrag) {
                                                        return Kirigami.Theme.positiveBackgroundColor
                                                    } else if (isToday) {
                                                        return Kirigami.Theme.activeBackgroundColor
                                                    }
                                                    return Kirigami.Theme.backgroundColor
                                                }

                                                width: viewColumn.dayWidth
                                                height: linesListViewScrollView.height
                                                color: multiDayViewBackground.bgColor

                                                Calendar.DayTapHandler {
                                                    id: listViewMenu

                                                    addDate: parent.date
                                                    onDeselect: applicationWindow().incidenceInfoViewer.close()
                                                }

                                                DropArea {
                                                    id: multiDayViewIncidenceDropArea
                                                    anchors.fill: parent
                                                    z: 9999
                                                    onDropped: (drop) => {
                                                        if (!viewColumn.isCurrentItem) {
                                                            return;
                                                        }

                                                        const pos = mapToItem(viewColumn.dragOverlay, x, y);
                                                        drop.source.caughtX = pos.x + viewColumn.incidenceSpacing;
                                                        drop.source.caughtY = pos.y;
                                                        drop.source.caught = true;

                                                        const incidenceWrapper = Calendar.CalendarManager.createIncidenceWrapper();
                                                        incidenceWrapper.incidenceItem = Calendar.CalendarManager.incidenceItem(drop.source.incidencePtr);

                                                        let sameTimeOnDate = listViewMenu.addDate;
                                                        sameTimeOnDate.hour = drop.source.occurrenceDate.hour;
                                                        sameTimeOnDate.minute = drop.source.occurrenceDate.minute;
                                                        const offset = drop.source.occurrenceDate.msecsTo(sameTimeOnDate);
                                                        /* There are 2 possibilities here: we move multiday incidence between days or we move hourly incidence
                                                         * to convert it into multiday incidence
                                                         */
                                                        if (drop.source.objectName === 'hourlyIncidenceDelegateBackgroundBackground') {
                                                            // This is conversion from non-multiday to multiday
                                                            Calendar.CalendarUiUtils.setUpIncidenceDateChange(incidenceWrapper, offset, offset, drop.source.occurrenceDate, drop.source, true)
                                                        } else {
                                                            Calendar.CalendarUiUtils.setUpIncidenceDateChange(incidenceWrapper, offset, offset, drop.source.occurrenceDate, drop.source)
                                                        }
                                                    }
                                                }
                                            }
                                        }

                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    Calendar.ResizerSeparator {
        id: headerBottomSeparator
        width: viewColumn.width
        height: viewColumn.gridLineWidth
        oversizeMouseAreaVertical: 5
        z: Infinity
        visible: allDayViewLoader.active

        function setPos() {
            Calendar.Config.weekViewAllDayHeaderHeight = allDayHeader.actualHeight;
            Calendar.Config.save();
        }

        onDragBegin:  setPos()
        onDragReleased: setPos()
        onDragPositionChanged: (changeX, changeY) => allDayHeader.actualHeight = Math.min(allDayHeader.maxHeight, Math.max(allDayHeader.minHeight, Calendar.Config.weekViewAllDayHeaderHeight + changeY))
    }

    QQC2.ScrollView {
        id: hourlyView
        width: viewColumn.width
        height: actualHeight
        contentWidth: availableWidth
        z: -2
        QQC2.ScrollBar.horizontal.policy: QQC2.ScrollBar.AlwaysOff

        readonly property real periodsPerHour: 60 / viewColumn.periodLength
        readonly property real daySections: (60 * 24) / viewColumn.periodLength
        readonly property real dayHeight: (daySections * viewColumn.periodHeight) + (viewColumn.gridLineWidth * 23)
        readonly property real hourHeight: periodsPerHour * viewColumn.periodHeight
        readonly property real minuteHeight: hourHeight / 60

        property int actualHeight: {
            let h = viewColumn.height - headerBottomSeparator.height - headerTopSeparator.height - headingRow.height;
            if (allDayHeader.visible) {
                h -= allDayHeader.height;
            }
            return h;
        }

        readonly property Flickable flickable: contentItem as Flickable
        readonly property real firstVisibleMinute: flickable ? flickable.contentY / (dayHeight / 1440) : 0

        function scrollToMinute(minute: real): void {
            if (flickable) {
                flickable.contentY = Math.max(0, Math.min(dayHeight - availableHeight, minute * dayHeight / 1440));
            }
        }

        function setToCurrentTime(): void {
            scrollToMinute(Math.max(0, MerkuroComponents.KDateTimeFactory.now().hour - 1) * 60);
        }

        Component.onCompleted: {
            if (!Kirigami.Settings.isMobile) {
                viewColumn.scrollbarWidth = hourlyView.QQC2.ScrollBar.vertical.width;
            }

            if (viewColumn.autoScrollToCurrentTime) {
                setToCurrentTime();
            }
        }

        FrameAnimation {
            id: edgeScroller

            readonly property MouseArea source: viewColumn.isCurrentItem ? Calendar.CalendarUiUtils.dragSource : null
            readonly property Calendar.HourlyIncidenceDelegate incidence: source?.parent as Calendar.HourlyIncidenceDelegate
            readonly property real hoursPerSecond: 8
            property real startY: 0

            function pointerY(): real {
                return source.mapToItem(hourlyView, source.mouseX, source.mouseY).y;
            }

            running: incidence !== null
            onRunningChanged: if (running) startY = pointerY()
            onTriggered: {
                const pointer = pointerY();
                const top = incidence.mapToItem(hourlyView, 0, 0).y;
                const speed = Calendar.Utils.edgeScrollSpeed(top, pointer, pointer - startY, hourlyView.height, Kirigami.Units.gridUnit * 3);
                if (speed !== 0) {
                    hourlyView.scrollToMinute(hourlyView.firstVisibleMinute + speed * hoursPerSecond * 60 * Math.min(frameTime, 0.05));
                    incidence.updateDropTarget();
                }
            }
        }

        Binding {
            target: hourlyView.flickable
            property: "interactive"
            value: false
            when: Calendar.CalendarUiUtils.liftedSource !== null
        }

        Connections {
            target: hourlyView.QQC2.ScrollBar.vertical
            function onWidthChanged() {
                if(!Kirigami.Settings.isMobile) viewColumn.scrollbarWidth = hourlyView.QQC2.ScrollBar.vertical.width;
            }
        }

        Item {
            id: hourlyViewContents
            width: parent.width
            implicitHeight: hourlyView.dayHeight

            clip: true

            Item {
                id: hourLabelsColumn

                property real currentTimeLabelTop: currentTimeLabelLoader.active ?
                    currentTimeLabelLoader.item.y
                    : 0
                property real currentTimeLabelBottom: currentTimeLabelLoader.active ?
                    currentTimeLabelLoader.item.y + fontMetrics.height
                    : 0

                anchors.left: parent.left
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: viewColumn.hourLabelWidth

                Loader {
                    id: currentTimeLabelLoader

                    // Too wide for the compact labels
                    active: currentTimeMarkerLoader.active && !viewColumn.compact
                    sourceComponent: QQC2.Label {
                        id: currentTimeLabel

                        width: viewColumn.hourLabelWidth
                        color: Kirigami.Theme.highlightColor
                        font.weight: Font.DemiBold
                        horizontalAlignment: Text.AlignRight
                        rightPadding: Kirigami.Units.smallSpacing
                        y: Math.max(0, (viewColumn.currentDate.hour * viewColumn.gridLineWidth) + (hourlyView.minuteHeight * viewColumn.minutesFromStartOfDay) - (implicitHeight / 2)) - (viewColumn.gridLineWidth / 2)
                        z: 100

                        text: viewColumn.currentDate.toLocaleTimeString(Locale.NarrowFormat)

                    }
                }

                Repeater {
                    model: viewColumn.hourLabels

                    delegate: QQC2.Label {
                        property real textYTop: y
                        property real textYBottom: y + fontMetrics.height
                        property bool overlapWithCurrentTimeLabel: currentTimeLabelLoader.active &&
                            ((hourLabelsColumn.currentTimeLabelTop <= textYTop && hourLabelsColumn.currentTimeLabelBottom >= textYTop) ||
                            (hourLabelsColumn.currentTimeLabelTop < textYBottom && hourLabelsColumn.currentTimeLabelBottom > textYBottom) ||
                            (hourLabelsColumn.currentTimeLabelTop >= textYTop && hourLabelsColumn.currentTimeLabelBottom <= textYBottom))

                        y: ((viewColumn.periodHeight * hourlyView.periodsPerHour) * (index + 1)) + (viewColumn.gridLineWidth * (index + 1)) -
                            (fontMetrics.height / 2) - (viewColumn.gridLineWidth / 2)
                        width: viewColumn.hourLabelWidth
                        height: fontMetrics.height
                        rightPadding: Kirigami.Units.smallSpacing
                        verticalAlignment: Text.AlignVCenter
                        font: viewColumn.hourLabelFont
                        horizontalAlignment: Text.AlignRight
                        text: modelData
                        color: Kirigami.Theme.disabledTextColor
                        visible: !overlapWithCurrentTimeLabel
                    }
                }
            }

            Item {
                id: innerWeekView
                anchors {
                    left: hourLabelsColumn.right
                    top: parent.top
                    bottom: parent.bottom
                    right: parent.right
                }
                clip: true

                Kirigami.Separator {
                    anchors.fill: parent
                }

                Row {
                    id: dayColumnRow
                    anchors.fill: parent
                    spacing: viewColumn.gridLineWidth

                    Repeater {
                        id: dayColumnRepeater
                        model: Calendar.HourlyIncidenceModel {
                           periodLength: viewColumn.periodLength
                           filters: Calendar.MultiDayIncidenceModel.AllDayOnly | Calendar.MultiDayIncidenceModel.MultiDayOnly
                           showTodos: Calendar.Config.showTodosInCalendarViews
                           showSubTodos: Calendar.Config.showSubtodosInCalendarViews
                           active: viewColumn.isCurrentItem
                           model: occurrences
                        }

                        delegate: Item {
                            id: dayColumn

                            required property int index
                            required property var incidences
                            required property MerkuroComponents.KDateTime periodStartDateTime

                            readonly property MerkuroComponents.KDateTime columnDate: viewColumn.startDate.addDays(index)
                            readonly property bool isHoliday: Calendar.HolidayModel.revision >= 0 && Calendar.HolidayModel.isHoliday(columnDate)
                            readonly property bool isToday: columnDate.sameDay(viewColumn.currentDate)

                            width: viewColumn.dayWidth
                            height: hourlyView.dayHeight
                            clip: true

                            Loader {
                                anchors.fill: parent
                                asynchronous: !viewColumn.isCurrentItem

                                Calendar.HourlyDayGrid {
                                    id: dayGrid

                                    anchors.fill: parent
                                    date: dayColumn.columnDate
                                    hourHeight: hourlyView.hourHeight
                                    gridLineWidth: viewColumn.gridLineWidth
                                    color: {
                                        if (Calendar.Config.showHolidaysInCalendarViews && dayColumn.isHoliday) {
                                            return Kirigami.Theme.negativeBackgroundColor;
                                        } else if (dayColumn.isToday) {
                                            return Kirigami.Theme.activeBackgroundColor;
                                        }
                                        return Kirigami.Theme.backgroundColor;
                                    }

                                    newEventStart: viewColumn.newEventStart

                                    onDeselect: Calendar.CalendarUiUtils.appMain.incidenceInfoViewer.close()
                                    onHourTapped: start => {
                                        if (Kirigami.Settings.isMobile) {
                                            viewColumn.newEventStart = start;
                                        }
                                    }
                                    onNewEventRequested: start => {
                                        viewColumn.clearNewEvent();
                                        Calendar.IncidenceEditorManager.openNewIncidenceEditorDialog(QQC2.ApplicationWindow.window as Kirigami.ApplicationWindow, Calendar.IncidenceWrapper.TypeEvent, start, 0, true);
                                    }

                                    onDropped: function(drop: DragEvent, slotStart: MerkuroComponents.KDateTime, slotRect: rect): void {
                                        if (!viewColumn.isCurrentItem) {
                                            return;
                                        }

                                        let incidenceWrapper = Calendar.CalendarManager.createIncidenceWrapper();
                                        /* So when we drop the entire incidence card somewhere, we are dropping the delegate with object name "hourlyIncidenceDelegateBackgroundBackground" or "multiDayIncidenceDelegateBackgroundBackground" in case when all day event is converted to the hour incidence.
                                         * However, when we are simply resizing, we are actually dropping the specific mouseArea within the delegate that handles
                                         * the dragging for the incidence's bottom edge which has name "endDtResizeMouseArea". Hence why we check the object names
                                         */
                                        if (drop.source.objectName === "hourlyIncidenceDelegateBackgroundBackground") {
                                            incidenceWrapper.incidenceItem = Calendar.CalendarManager.incidenceItem(drop.source.incidencePtr);

                                            // We want the date as if it were "from the top" of the slot
                                            if (drop.source.occurrenceDate.sameDay(slotStart)
                                                && drop.source.occurrenceDate.sameTime(slotStart)) {
                                                drop.source.droppedInPlace();
                                                return;
                                            }

                                            const pos = dayGrid.mapToItem(viewColumn.dragOverlay, slotRect.x, slotRect.y);
                                            drop.source.caughtX = pos.x + viewColumn.incidenceSpacing;
                                            drop.source.caughtY = pos.y + viewColumn.incidenceSpacing;
                                            drop.source.caught = true;

                                            const startOffset = drop.source.occurrenceDate.msecsTo(slotStart);
                                            Calendar.CalendarUiUtils.setUpIncidenceDateChange(incidenceWrapper, startOffset, startOffset, drop.source.occurrenceDate, drop.source);
                                        } else if (drop.source.objectName === "multiDayIncidenceDelegateBackgroundBackground") {
                                            incidenceWrapper.incidenceItem = Calendar.CalendarManager.incidenceItem(drop.source.incidencePtr);

                                            const pos = dayGrid.mapToItem(viewColumn.dragOverlay, slotRect.x, slotRect.y);
                                            drop.source.caughtX = pos.x + viewColumn.incidenceSpacing;
                                            drop.source.caughtY = pos.y + viewColumn.incidenceSpacing;
                                            drop.source.caught = true;

                                            const startOffset = drop.source.occurrenceDate.msecsTo(slotStart);
                                            // An all-day incidence becomes a timed one of 1h, a timed one over several days keeps its duration
                                            const endOffset = drop.source.allDay ? drop.source.occurrenceEndDate.msecsTo(slotStart.addSecs(60 * 60)) : startOffset;

                                            Calendar.CalendarUiUtils.setUpIncidenceDateChange(incidenceWrapper, startOffset, endOffset, drop.source.occurrenceDate, drop.source, false);
                                        } else { // The resize affects the end time
                                            const resizedDelegate = drop.source.resizerSeparator.incidenceDelegate;
                                            incidenceWrapper.incidenceItem = Calendar.CalendarManager.incidenceItem(resizedDelegate.incidencePtr);

                                            const pos = dayGrid.mapToItem(resizedDelegate, slotRect.x, slotRect.y);
                                            resizedDelegate.caughtHeight = (pos.y + slotRect.height - viewColumn.incidenceSpacing);
                                            resizedDelegate.caught = true;

                                            // We want the date as if it were "from the bottom" of the slot
                                            const posDate = slotStart.addSecs(dayGrid.slotMinutes * 60);
                                            const endOffset = resizedDelegate.occurrenceEndDate.msecsTo(posDate);

                                            Calendar.CalendarUiUtils.setUpIncidenceDateChange(incidenceWrapper, 0, endOffset, resizedDelegate.occurrenceDate, resizedDelegate);
                                        }
                                    }
                                }
                            }

                            Loader {
                                anchors.fill: parent
                                asynchronous: !viewColumn.isCurrentItem
                                Repeater {
                                    id: hourlyIncidencesRepeater

                                    readonly property var incidences: dayColumn.incidences
                                    property var shownIncidences: []

                                    // Create the delegates again, as dragging one breaks its position bindings.
                                    // The model is not the list itself: Qt would create a role for each property of the incidences.
                                    function reload(): void {
                                        model = 0;
                                        shownIncidences = incidences;
                                        model = shownIncidences.length;
                                    }

                                    onIncidencesChanged: reload()

                                    delegate: Calendar.HourlyIncidenceDelegate {
                                        required property int index

                                        incidenceData: hourlyIncidencesRepeater.shownIncidences[index]
                                        dragOverlay: viewColumn.dragOverlay
                                        dragDropEnabled: viewColumn.dragDropEnabled
                                        openOccurrenceId: viewColumn.openOccurrence?.incidenceId ?? ""
                                        isDark: viewColumn.isDark
                                        dayWidth: viewColumn.dayWidth
                                        compact: viewColumn.compactIncidences
                                        periodHeight: viewColumn.periodHeight
                                        periodsPerHour: hourlyView.periodsPerHour
                                        incidenceSpacing: viewColumn.incidenceSpacing
                                        gridLineWidth: viewColumn.gridLineWidth
                                        defaultFont: viewColumn.Kirigami.Theme.defaultFont
                                        smallFont: viewColumn.Kirigami.Theme.smallFont

                                        onDroppedInPlace: Qt.callLater(hourlyIncidencesRepeater.reload)
                                    }
                                }
                            }
                        }
                    }
                }

                Loader {
                    id: currentTimeMarkerLoader

                                                    active: viewColumn.startDateTime.msecsTo(viewColumn.currentDate) >= 0 &&
                                                        viewColumn.currentDate.msecsTo(viewColumn.endDate) > 0

                    sourceComponent: Rectangle {
                        id: currentTimeMarker

                        width: viewColumn.dayWidth
                        height: viewColumn.gridLineWidth * 2
                        color: Kirigami.Theme.highlightColor
                        x: (viewColumn.daysFromWeekStart * viewColumn.dayWidth) + (viewColumn.daysFromWeekStart * viewColumn.gridLineWidth)
                                                                y: (viewColumn.currentDate.hour * viewColumn.gridLineWidth) + (hourlyView.minuteHeight * viewColumn.minutesFromStartOfDay) -
                            (height / 2) - (viewColumn.gridLineWidth / 2)
                        z: 100

                        Rectangle {
                            anchors.left: parent.left
                            anchors.top: parent.top
                            anchors.topMargin: -(height / 2) + (parent.height / 2)
                            width: height
                            height: parent.height * 5
                            radius: 100
                            color: Kirigami.Theme.highlightColor
                        }
                    }
                }
            }
        }
    }
}
