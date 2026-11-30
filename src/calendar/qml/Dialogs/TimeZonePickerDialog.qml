// SPDX-FileCopyrightText: 2026 Christian McHugh
// SPDX-License-Identifier: LGPL-2.1-or-later

pragma ComponentBehavior: Bound

import QtQuick
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.delegates as Delegates
import org.kde.merkuro.calendar as Calendar

Kirigami.SearchDialog {
    id: root

    property string currentZone: ""
    signal picked(string zoneId)

    searchFieldPlaceholderText: root.title
    emptyText: i18n("No timezones found")

    onOpened: {
        const view = root.currentItem?.ListView.view;
        const row = zoneModel.getTimeZoneRow(root.currentZone);
        if (view && row >= 0) {
            view.currentIndex = row;
            view.positionViewAtIndex(row, ListView.Center);
        }
    }

    onAccepted: {
        const item = root.currentItem as Delegates.RoundedItemDelegate;
        if (item && (root.text !== "" || item.ListView.view.activeFocus)) {
            item.clicked();
        }
    }

    model: Calendar.TimeZoneFilterProxyModel {
        id: zoneModel

        filterText: root.text
        sourceModel: Calendar.TimeZoneListModel {}
    }

    delegate: Delegates.RoundedItemDelegate {
        id: zoneDelegate

        required property string displayName
        required property var model

        width: ListView.view.width
        text: zoneDelegate.displayName
        highlighted: ListView.isCurrentItem || zoneDelegate.model.id === root.currentZone
        onClicked: {
            root.picked(zoneDelegate.model.id);
            root.close();
        }
    }
}
