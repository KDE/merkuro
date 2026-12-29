// SPDX-FileCopyrightText: 2026 Carl Schwan <carlschwan@kde.org>
// SPDX-License-Identifier: GPL-2.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import org.kde.kirigami as Kirigami
import org.kde.merkuro.calendar as Calendar

ListView {
    id: root

    required property int scale
    required property Component pageComponent
    property bool positioning: false
    property bool initialized: false
    property bool pagePositioned: false

    signal savePageState(Item page)
    signal restorePageState(Item page)

    orientation: ListView.Horizontal
    snapMode: ListView.SnapOneItem
    highlightRangeMode: ListView.StrictlyEnforceRange
    preferredHighlightBegin: 0
    preferredHighlightEnd: 0
    highlightMoveDuration: 0
    boundsBehavior: Flickable.StopAtBounds
    interactive: (Kirigami.Settings.tabletMode || Kirigami.Settings.isMobile) && !Calendar.CalendarUiUtils.liftedSource
    cacheBuffer: width
    reuseItems: true
    clip: true
    focus: true

    model: Calendar.InfiniteMerkuroCalendarViewModel {
        id: dateModel
        scale: root.scale
        firstDayOfWeek: Calendar.DateTimeState.weekStartDay
    }

    function saveCurrentPage(): void {
        const loader = currentItem as Calendar.DatePagerLoader;
        if (pagePositioned && loader && loader.status === Loader.Ready) {
            savePageState(loader.item);
        }
    }

    function moveToSelectedDate(): void {
        if (!initialized || positioning) {
            return;
        }
        saveCurrentPage();
        positioning = true;
        cancelFlick();
        currentIndex = dateModel.indexForDate(Calendar.DateTimeState.selectedDate);
        currentIndex = dateModel.maintainRange(currentIndex);
        positionViewAtIndex(currentIndex, ListView.Beginning);
        positioning = false;
        pagePositioned = true;
        restoreCurrentPage();
    }

    function restoreCurrentPage(): void {
        const loader = currentItem as Calendar.DatePagerLoader;
        if (loader && loader.status === Loader.Ready) {
            restorePageState(loader.item);
        }
    }

    function settle(): void {
        if (!initialized || positioning || moving || currentIndex < 0) {
            return;
        }
        positioning = true;
        const date = dateModel.dateAt(currentIndex);
        currentIndex = dateModel.maintainRange(currentIndex);
        positionViewAtIndex(currentIndex, ListView.Beginning);
        Calendar.DateTimeState.setSelectedDate(date);
        positioning = false;
        restoreCurrentPage();
    }

    function previousPage(): void {
        saveCurrentPage();
        decrementCurrentIndex();
        settle();
    }

    function nextPage(): void {
        saveCurrentPage();
        incrementCurrentIndex();
        settle();
    }

    Keys.onLeftPressed: previousPage()
    Keys.onRightPressed: nextPage()

    onMovementStarted: saveCurrentPage()
    onMovementEnded: settle()
    onScaleChanged: Qt.callLater(moveToSelectedDate)
    onWidthChanged: if (initialized) positionViewAtIndex(currentIndex, ListView.Beginning)
    Component.onCompleted: {
        initialized = true;
        moveToSelectedDate();
    }

    delegate: Calendar.DatePagerLoader {
        pager: root
    }

    Connections {
        target: Calendar.DateTimeState
        function onSelectedDateChanged(): void {
            root.moveToSelectedDate();
        }
    }
}
