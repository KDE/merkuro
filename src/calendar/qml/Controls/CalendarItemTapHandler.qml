// SPDX-FileCopyrightText: 2021 Claudio Cambra <claudio.cambra@gmail.com>
// SPDX-License-Identifier: GPL-2.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import org.kde.kirigami as Kirigami
import org.kde.merkuro.calendar as Calendar
import org.kde.akonadi as Akonadi

TapHandler {
    id: root

    required property var checkState
    required property Akonadi.collection collection
    property Akonadi.AgentConfiguration agentConfiguration
    property bool allCollectionsChecked
    /*! Whether a tap opens the menu, instead of only a long press or a right click. */
    property bool menuOnTap: Kirigami.Settings.isMobile

    signal leftClicked
    signal closeParentDrawer
    signal toggled
    signal showAllCollections(bool shown)

    acceptedButtons: Qt.LeftButton | Qt.RightButton

    onTapped: (eventPoint, button) => {
        // Touch events don't have a button
        if (button === Qt.RightButton || root.menuOnTap) {
            root.openMenu();
        } else {
            root.leftClicked();
        }
    }

    onLongPressed: if (point.device.type === PointerDevice.TouchScreen) {
        root.openMenu();
    }

    function openMenu(): void {
        if (Kirigami.Settings.isMobile) {
            root.closeParentDrawer();
        }
        const item = calendarActions.createObject(applicationWindow(), {});
        item.popup(applicationWindow());
    }

    property Component calendarActions: Calendar.CalendarItemMenu {
        parent: root.parent

        checkState: root.checkState
        collectionId: root.collection.id
        collectionDetails: Calendar.CalendarManager.getCollectionDetails(root.collection.id)
        agentConfiguration: root.agentConfiguration
        allCollectionsChecked: root.allCollectionsChecked
        onToggled: root.toggled()
        onShowAllCollections: (shown) => root.showAllCollections(shown)
    }
}
