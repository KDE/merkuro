// SPDX-FileCopyrightText: 2026 Carl Schwan <carlschwan@kde.org>
// SPDX-License-Identifier: GPL-2.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import org.kde.merkuro.calendar as Calendar
import org.kde.merkuro.components as MerkuroComponents

Loader {
    id: root

    required property Calendar.DatePager pager
    required property int index
    required property MerkuroComponents.KDateTime startDate
    required property MerkuroComponents.KDateTime firstDayOfMonth
    property bool pooled: false
    readonly property bool isCurrentPage: !pooled && index === pager.currentIndex

    width: pager.width
    height: pager.height
    sourceComponent: pager.pageComponent
    // Not before the pager shows the selected date, as the first page of the model would be created for nothing
    active: pager.pagePositioned
    asynchronous: !isCurrentPage
    visible: !pooled && status === Loader.Ready

    Component.onDestruction: active = false

    onLoaded: if (isCurrentPage) Qt.callLater(pager.restoreCurrentPage)
    onIsCurrentPageChanged: if (isCurrentPage) Qt.callLater(pager.restoreCurrentPage)
    ListView.onPooled: pooled = true
    ListView.onReused: pooled = false
}
