// SPDX-FileCopyrightText: 2026 Till Adam <till.adam@kdab.com>
// SPDX-License-Identifier: GPL-2.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import org.kde.kirigami as Kirigami

// One segment per calendar, top to bottom, for an event that is in several calendars
Column {
    id: root

    required property list<color> colors
    property real radius: 0

    Repeater {
        model: root.colors

        Kirigami.ShadowedRectangle {
            required property color modelData
            required property int index

            width: root.width
            height: root.height / root.colors.length
            color: modelData
            corners.topLeftRadius: index === 0 ? root.radius : 0
            corners.bottomLeftRadius: index === root.colors.length - 1 ? root.radius : 0
            corners.topRightRadius: 0
            corners.bottomRightRadius: 0
        }
    }
}
