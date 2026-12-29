// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

import QtQuick
import QtQuick.Templates as T
import org.kde.kirigami as Kirigami
import org.kde.merkuro.components as MerkuroComponents

/*!
   \qmltype NewEventSlot
   \inqmlmodule org.kde.merkuro.calendar
   \brief Placeholder in the hourly view for an event that can be created with a tap.
 */
T.AbstractButton {
    id: root

    required property MerkuroComponents.KDateTime start

    text: i18nc("@action:button %1 is a time", "New Event at %1", start.toLocaleTimeString(Locale.NarrowFormat))

    background: Rectangle {
        radius: Kirigami.Units.smallSpacing
        color: Kirigami.ColorUtils.tintWithAlpha(Kirigami.Theme.backgroundColor, Kirigami.Theme.highlightColor, root.down ? 0.4 : 0.2)
        border.width: 1
        border.color: Kirigami.Theme.highlightColor
    }

    contentItem: Item {
        Kirigami.Icon {
            anchors.centerIn: parent
            width: Kirigami.Units.iconSizes.smallMedium
            height: width
            source: "list-add-symbolic"
            color: Kirigami.Theme.highlightColor
            isMask: true
        }
    }
}
