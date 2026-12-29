// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

import QtQuick
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami
import org.kde.kirigamiaddons.components as Components
import org.kde.merkuro.calendar as Calendar
import org.kde.merkuro.components as MerkuroComponents

/*!
   \qmltype CreateIncidenceButton
   \inqmlmodule org.kde.merkuro.calendar
   \brief Floating button creating an event or a task, only visible on mobile.
 */
Components.FloatingButton {
    id: root

    required property Kirigami.Page page
    property int incidenceType: Calendar.IncidenceWrapper.TypeEvent
    property MerkuroComponents.KDateTime date: Calendar.DateTimeState.selectedDate
    property int collectionId: -1

    parent: page
    z: 1
    anchors {
        right: parent.right
        bottom: parent.bottom
        bottomMargin: page.footer?.visible ? page.footer.height : 0
    }
    margins: Kirigami.Units.largeSpacing
    visible: Kirigami.Settings.isMobile

    icon.name: "list-add-symbolic"
    text: incidenceType === Calendar.IncidenceWrapper.TypeTodo ? i18nc("@action:button", "New Task…") : i18nc("@action:button", "New Event…")

    onClicked: Calendar.IncidenceEditorManager.openNewIncidenceEditorDialog(page.QQC2.ApplicationWindow.window, incidenceType, date, collectionId, false)
}
