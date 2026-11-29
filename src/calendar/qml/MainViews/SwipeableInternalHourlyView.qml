// SPDX-FileCopyrightText: 2022 Claudio Cambra <claudio.cambra@gmail.com>
// SPDX-License-Identifier: GPL-2.0-or-later

pragma ComponentBehavior: Bound

import QtQuick

import org.kde.merkuro.calendar as Calendar
import org.kde.merkuro.components as MerkuroComponents

Calendar.DatePager {
    id: root

    required property Item dragOverlay
    required property var openOccurrence
    required property int daysToShow
    required property bool dragDropEnabled
    property real firstVisibleMinute: Math.max(0, MerkuroComponents.KDateTimeFactory.now().hour - 1) * 60

    scale: switch (daysToShow) {
    case 1:
        return Calendar.InfiniteMerkuroCalendarViewModel.DayScale;
    case 3:
        return Calendar.InfiniteMerkuroCalendarViewModel.ThreeDayScale;
    case 5:
        return Calendar.InfiniteMerkuroCalendarViewModel.WorkWeekScale;
    default:
        return Calendar.InfiniteMerkuroCalendarViewModel.WeekScale;
    }

    onSavePageState: (page) => {
        const hourlyPage = page as Calendar.BasicInternalHourlyView;
        root.firstVisibleMinute = hourlyPage.hourScrollView.firstVisibleMinute;
    }
    onRestorePageState: (page) => {
        const hourlyPage = page as Calendar.BasicInternalHourlyView;
        hourlyPage.hourScrollView.scrollToMinute(root.firstVisibleMinute);
    }

    pageComponent: BasicInternalHourlyView {
        readonly property Calendar.DatePagerLoader pageLoader: parent as Calendar.DatePagerLoader

        width: root.width
        height: root.height
        openOccurrence: root.openOccurrence
        daysToShow: root.daysToShow
        startDate: pageLoader.startDate
        dragDropEnabled: root.dragDropEnabled
        dragOverlay: root.dragOverlay
        isCurrentItem: pageLoader.isCurrentPage
        autoScrollToCurrentTime: false
    }
}
