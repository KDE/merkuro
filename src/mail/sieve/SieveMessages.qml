// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.merkuro.mail.sieve

ColumnLayout {
    id: root

    required property SieveManager manager

    spacing: 0

    Kirigami.InlineMessage {
        Layout.fillWidth: true
        position: Kirigami.InlineMessage.Position.Header
        visible: text.length > 0
        type: Kirigami.MessageType.Error
        text: root.manager.errorMessage
    }

    Kirigami.InlineMessage {
        Layout.fillWidth: true
        position: Kirigami.InlineMessage.Position.Header
        visible: text.length > 0 && root.manager.errorMessage.length === 0
        type: Kirigami.MessageType.Information
        text: root.manager.statusMessage
    }

    QQC2.ProgressBar {
        Layout.fillWidth: true
        visible: root.manager.busy
        indeterminate: true
    }
}
