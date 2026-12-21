// SPDX-FileCopyrightText: 2022 Claudio Cambra <claudio.cambra@gmail.com>
// SPDX-License-Identifier: GPL-2.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQml.Models
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.delegates as Delegates
import org.kde.merkuro.calendar as Calendar
import org.kde.merkuro.components as MerkuroComponents

Kirigami.Page {
    id: root

    required property QQC2.Action createEventAction
    required property var openOccurrence
    property bool dragDropEnabled: true
    readonly property int mode: Calendar.CalendarApplication.Schedule

    readonly property Item dragOverlay: QQC2.Overlay.overlay
    readonly property bool isDark: Calendar.CalendarUiUtils.darkMode
    readonly property alias visibleDate: scheduleListView.visibleDate
    readonly property alias agendaModel: agenda
    readonly property alias listView: scheduleListView
    property MerkuroComponents.KDateTime pendingDate: Calendar.DateTimeState.selectedDate
    property bool waitingForLoad: false
    property MerkuroComponents.KDateTime anchorDate
    property string anchorKey
    property real anchorOffset: 0
    property int revision: 0
    property bool extending: false
    property bool restoringPosition: false

    readonly property Kirigami.Action previousAction: Kirigami.Action {
        icon.name: "go-previous"
        text: i18n("Previous Month")
        shortcut: StandardKey.MoveToPreviousPage
        onTriggered: Calendar.DateTimeState.setSelectedDate(root.visibleDate.addMonths(-1))
        displayHint: Kirigami.DisplayHint.IconOnly
    }
    readonly property Kirigami.Action nextAction: Kirigami.Action {
        icon.name: "go-next"
        text: i18n("Next Month")
        shortcut: StandardKey.MoveToNextPage
        onTriggered: Calendar.DateTimeState.setSelectedDate(root.visibleDate.addMonths(1))
        displayHint: Kirigami.DisplayHint.IconOnly
    }
    readonly property Kirigami.Action todayAction: Kirigami.Action {
        icon.name: "go-jump-today"
        text: i18n("Today")
        shortcut: StandardKey.MoveToStartOfLine
        onTriggered: Calendar.DateTimeState.resetTime();
    }

    Kirigami.Theme.inherit: false
    Kirigami.Theme.colorSet: Kirigami.Theme.View

    titleDelegate: Calendar.ViewTitleDelegate {
        displayDate: root.visibleDate
    }

    background: Rectangle {
        color: Kirigami.Theme.backgroundColor
    }

    actions: [
        previousAction,
        nextAction,
        todayAction,
        createEventAction
    ]

    padding: 0

    function addIncidence(type: int, eventDate: MerkuroComponents.KDateTime): void {
        Calendar.IncidenceEditorManager.openNewIncidenceEditorDialog(QQC2.ApplicationWindow.window, type, eventDate);
    }

    function viewIncidence(incidence: var, item: Item): void {
        Calendar.CalendarUiUtils.setUpView(incidence, item);
    }

    function deleteIncidence(incidence: var, occurrenceDate: MerkuroComponents.KDateTime): void {
        Calendar.CalendarUiUtils.setUpDelete(incidence, occurrenceDate);
    }

    function completeTodo(incidence: var): void {
        Calendar.CalendarUiUtils.completeTodo(incidence);
    }

    function moveToDate(date: MerkuroComponents.KDateTime): void {
        pendingDate = date;
        // During an extension the rows of the added month are not there yet.
        waitingForLoad = agenda.loadAround(date) || occurrences.loading || extending;
        // A queued restore must not move the view back.
        anchorKey = "";
        anchorDate = MerkuroComponents.KDateTimeFactory.invalid();
        restorePosition();
    }

    function restorePosition(): void {
        restoringPosition = true;
        scheduleListView.forceLayout();
        let index = pendingDate.isValid ? agenda.indexForDate(pendingDate) : agenda.indexForKey(anchorKey);
        if (index < 0 && anchorDate.isValid)
            index = agenda.indexForDate(anchorDate);
        if (index < 0) {
            restoringPosition = false;
            return;
        }
        if (pendingDate.isValid || !scheduleListView.itemAtIndex(index))
            scheduleListView.positionViewAtIndex(index, ListView.Beginning);
        if (!pendingDate.isValid) {
            scheduleListView.forceLayout();
            const item = scheduleListView.itemAtIndex(index);
            if (item)
                scheduleListView.contentY = item.y + anchorOffset;
        }
        if (!occurrences.loading && !waitingForLoad) {
            pendingDate = MerkuroComponents.KDateTimeFactory.invalid();
        }
        scheduleListView.previousContentY = scheduleListView.contentY;
        restoringPosition = false;
        if (scheduleListView.atYBeginning !== scheduleListView.atYEnd)
            Qt.callLater(scheduleListView.loadMoreIfNeeded);
    }

    function extendRange(forward: bool): void {
        if (extending || occurrences.loading)
            return;
        extending = true;
        agenda.extendRange(forward);
    }

    Component.onCompleted: moveToDate(Calendar.DateTimeState.selectedDate)

    Connections {
        target: Calendar.DateTimeState
        function onSelectedDateChanged(): void {
            root.moveToDate(Calendar.DateTimeState.selectedDate);
        }
    }

    Calendar.IncidenceOccurrenceModel {
        id: occurrences
        calendar: Calendar.CalendarManager.calendar
        filter: Calendar.Filter
        onLoadingChanged: if (!loading) {
            root.waitingForLoad = false;
            root.extending = false;
            Qt.callLater(root.restorePosition);
        }
    }

    Calendar.AgendaModel {
        id: agenda
        sourceModel: occurrences
        hideEmptyDays: Calendar.Config.hideEmptyDays
        showTodos: Calendar.Config.showTodosInCalendarViews
        showSubTodos: Calendar.Config.showSubtodosInCalendarViews

        onAboutToRebuild: {
            // The list has not laid out the previous rebuild yet, so its anchor stands.
            if (root.restoringPosition)
                return;
            root.restoringPosition = true;
            const index = scheduleListView.firstVisibleIndex();
            const item = scheduleListView.itemAtIndex(index);
            root.anchorKey = agenda.keyAt(index);
            root.anchorDate = agenda.dateAt(index);
            root.anchorOffset = item ? scheduleListView.contentY - item.y : 0;
        }
        onRebuilt: {
            ++root.revision;
            Qt.callLater(root.restorePosition);
        }
    }

    contentItem: QQC2.ScrollView {
        contentWidth: availableWidth
        QQC2.ScrollBar.horizontal.policy: QQC2.ScrollBar.AlwaysOff

        contentItem: ListView {
            id: scheduleListView

            readonly property real gutterWidth: Kirigami.Units.gridUnit * 4
            readonly property real agendaWidth: Math.min(width, Kirigami.Units.gridUnit * 40)
            readonly property real sideMargin: (width - agendaWidth) / 2 + Kirigami.Units.largeSpacing
            property real previousContentY: 0
            property bool scrollingForward: true
            property MerkuroComponents.KDateTime visibleDate: Calendar.DateTimeState.selectedDate

            clip: true
            reuseItems: true
            spacing: Kirigami.Units.smallSpacing
            model: agenda

            function firstVisibleIndex(): int {
                // indexAt() can hit a section or the space between rows.
                for (let y = contentY; y < contentY + height; y += Kirigami.Units.smallSpacing) {
                    const index = indexAt(width / 2, y);
                    if (index >= 0)
                        return index;
                }
                return -1;
            }

            onCurrentSectionChanged: {
                if (currentSection.length > 0) {
                    const parts = currentSection.split("-");
                    visibleDate = MerkuroComponents.KDateTimeFactory.fromDateTime(new Date(Number(parts[0]), Number(parts[1]) - 1, Number(parts[2])));
                }
            }

            function loadMoreIfNeeded(): void {
                if (root.restoringPosition || root.waitingForLoad || root.pendingDate.isValid)
                    return;
                if (atYEnd && !atYBeginning)
                    root.extendRange(true);
                else if (atYBeginning && !atYEnd)
                    root.extendRange(false);
                else if (scrollingForward && contentY + height >= originY + contentHeight - height)
                    root.extendRange(true);
                else if (!scrollingForward && contentY <= originY + height)
                    root.extendRange(false);
            }

            onMovementStarted: previousContentY = contentY
            onContentYChanged: {
                if (root.restoringPosition || root.extending || root.waitingForLoad || root.pendingDate.isValid)
                    return;
                if (contentY !== previousContentY)
                    scrollingForward = contentY > previousContentY;
                previousContentY = contentY;
                loadMoreIfNeeded();
            }
            onMovementEnded: {
                const index = firstVisibleIndex();
                if (index >= 0)
                    visibleDate = agenda.dateAt(index);
                loadMoreIfNeeded();
            }

            section.property: "dateKey"
            section.criteria: ViewSection.FullString
            section.delegate: ColumnLayout {
                id: heading
                required property string section
                readonly property MerkuroComponents.KDateTime date: MerkuroComponents.KDateTimeFactory.fromDateTime(
                    new Date(Number(section.slice(0, 4)), Number(section.slice(5, 7)) - 1, Number(section.slice(8, 10))))
                readonly property int firstIndex: {
                    root.revision;
                    return agenda.indexForDate(date);
                }
                readonly property MerkuroComponents.KDateTime previousDate: {
                    root.revision;
                    return agenda.dateAt(firstIndex - 1);
                }
                readonly property bool startsMonth: !previousDate.isValid || previousDate.month !== date.month || previousDate.year !== date.year

                width: scheduleListView.width
                height: implicitHeight + Kirigami.Units.largeSpacing
                spacing: Kirigami.Units.smallSpacing

                Kirigami.Heading {
                    id: monthHeading
                    Layout.fillWidth: true
                    Layout.leftMargin: scheduleListView.sideMargin + scheduleListView.gutterWidth
                    Layout.topMargin: Kirigami.Units.largeSpacing
                    visible: heading.startsMonth
                    topPadding: Kirigami.Units.smallSpacing
                    bottomPadding: Kirigami.Units.smallSpacing
                    textFormat: Text.StyledText
                    text: i18nc("%1 is month name, %2 is year", "<b>%1</b> %2",
                        Qt.locale().standaloneMonthName(heading.date.month - 1), String(heading.date.year))
                    Accessible.name: monthHeading.text.replace(/<\/?b>/g, '')
                }

            }

            component DayRow: QQC2.Control {
                id: row
                required property MerkuroComponents.KDateTime periodStartDate

                readonly property bool startsDay: ListView.section !== ListView.previousSection
                readonly property bool isToday: periodStartDate.sameDay(Calendar.DateTimeState.currentDate)

                width: scheduleListView.width
                leftPadding: scheduleListView.sideMargin + scheduleListView.gutterWidth
                rightPadding: scheduleListView.sideMargin
                topPadding: 0
                bottomPadding: 0
                implicitHeight: Math.max(implicitContentHeight, startsDay ? dayButton.implicitHeight : 0)

                QQC2.ToolButton {
                    id: dayButton
                    x: scheduleListView.sideMargin
                    width: scheduleListView.gutterWidth - Kirigami.Units.smallSpacing
                    visible: row.startsDay
                    background: null
                    Accessible.name: row.periodStartDate.toLocaleDateString(Locale.LongFormat)
                    onClicked: Calendar.CalendarUiUtils.openDayLayer(row.periodStartDate)

                    contentItem: ColumnLayout {
                        spacing: 0
                        QQC2.Label {
                            Layout.alignment: Qt.AlignHCenter
                            text: row.periodStartDate.toLocaleDateString("ddd")
                            color: row.isToday ? Kirigami.Theme.highlightColor : Kirigami.Theme.textColor
                        }
                        Rectangle {
                            Layout.alignment: Qt.AlignHCenter
                            Layout.preferredWidth: Kirigami.Units.gridUnit * 2
                            Layout.preferredHeight: Kirigami.Units.gridUnit * 2
                            radius: width / 2
                            color: row.isToday ? Kirigami.Theme.highlightColor : "transparent"
                            Rectangle {
                                anchors.fill: parent
                                anchors.margins: -Kirigami.Units.smallSpacing / 2
                                radius: width / 2
                                color: "transparent"
                                border.width: 1
                                border.color: Kirigami.Theme.highlightColor
                                visible: dayButton.hovered || dayButton.visualFocus
                                Accessible.ignored: true
                            }
                            Kirigami.Heading {
                                anchors.centerIn: parent
                                level: 1
                                text: row.periodStartDate.day
                                color: row.isToday ? Kirigami.Theme.highlightedTextColor : Kirigami.Theme.textColor
                            }
                        }
                    }
                }

                DropArea {
                    anchors.fill: parent
                    enabled: root.dragDropEnabled
                    onDropped: function(drop: DragEvent): void {
                        const source = drop.source;
                        if (!source || !source.occurrenceDate || row.periodStartDate.sameDay(source.periodStartDate))
                            return;
                        const wrapper = Calendar.CalendarManager.createIncidenceWrapper();
                        wrapper.incidenceItem = Calendar.CalendarManager.incidenceItem(source.incidencePtr);
                        const offset = source.periodStartDate.msecsTo(row.periodStartDate);
                        Calendar.CalendarUiUtils.setUpIncidenceDateChange(wrapper, offset, offset, source.occurrenceDate, source);
                    }
                }
            }

            delegate: DelegateChooser {
                role: "empty"
                DelegateChoice {
                    roleValue: true
                    delegate: DayRow {
                        id: emptyRow
                        contentItem: Delegates.RoundedItemDelegate {
                            id: emptyDayButton
                            listView: emptyRow.ListView
                            leftInset: 0
                            rightInset: 0
                            topInset: 0
                            bottomInset: 0
                            leftPadding: Kirigami.Units.largeSpacing
                            rightPadding: Kirigami.Units.largeSpacing
                            topPadding: Kirigami.Settings.isMobile ? Kirigami.Units.largeSpacing : Kirigami.Units.smallSpacing
                            bottomPadding: topPadding
                            text: !emptyRow.isToday ? i18nc("Date has no events or tasks set", "Clear day.")
                                : Kirigami.Settings.isMobile
                                    ? i18n("Nothing on the books today. Tap to add something.")
                                    : i18n("Nothing on the books today. Click to add something.")
                            contentItem: QQC2.Label {
                                text: emptyDayButton.text
                                wrapMode: Text.Wrap
                            }
                            onClicked: root.addIncidence(Calendar.IncidenceWrapper.TypeEvent, emptyRow.periodStartDate)
                        }
                    }
                }
                DelegateChoice {
                    delegate: DayRow {
                        id: eventRow
                        required property var incidenceData
                        contentItem: Item {
                            id: cardContainer
                            implicitHeight: card.implicitHeight
                            Calendar.MonthListViewIncidenceDelegate {
                                id: card
                                width: cardContainer.width
                                height: eventRow.incidenceData.allDay ? cardContainer.height : implicitHeight
                                schedulePage: root
                                modelData: eventRow.incidenceData
                                periodStartDate: eventRow.periodStartDate
                            }
                        }
                        ListView.onPooled: card.resetDragState()
                        ListView.onReused: card.resetDragState()
                    }
                }
            }
        }
    }
}
