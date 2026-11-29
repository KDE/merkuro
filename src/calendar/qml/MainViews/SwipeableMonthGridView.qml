// SPDX-FileCopyrightText: 2022 Claudio Cambra <claudio.cambra@gmail.com>
// SPDX-License-Identifier: GPL-2.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import org.kde.merkuro.calendar as Calendar

Calendar.DatePager {
    id: root

    required property Item dragOverlay
    property bool dragDropEnabled: true
    property var openOccurrence: null

    scale: Calendar.InfiniteMerkuroCalendarViewModel.MonthScale
    pageComponent: DayGridView {
        readonly property Calendar.DatePagerLoader pageLoader: parent as Calendar.DatePagerLoader

        width: root.width
        height: root.height
        isCurrentView: pageLoader.isCurrentPage
        dragDropEnabled: root.dragDropEnabled
        dragOverlay: root.dragOverlay
        startDate: pageLoader.startDate
        firstDayOfMonth: pageLoader.firstDayOfMonth
        openOccurrence: root.openOccurrence
    }
}
