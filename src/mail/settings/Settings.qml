// SPDX-FileCopyrightText: 2023 Claudio Cambra <claudio.cambra@kde.org>
// SPDX-License-Identifier: LGPL-2.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import org.kde.kirigamiaddons.settings as KirigamiSettings
import org.kde.ki18n
import org.kde.merkuro.mail.sieve as Sieve

KirigamiSettings.ConfigurationView {
    id: root

    objectName: "settingsPage"
    modules: [
        KirigamiSettings.ConfigurationModule {
            moduleId: "accounts"
            text: KI18n.i18nc("@title", "Accounts")
            icon.name: "preferences-system-users"
            page: function(): Component {
                return Qt.createComponent("AccountSettingsPage.qml");
            }
        },
        KirigamiSettings.ConfigurationModule {
            moduleId: "sieve"
            text: KI18n.i18nc("@title", "Server Filters")
            icon.name: "view-filter"
            page: function(): Component {
                return root.sievePage;
            }
        },
        KirigamiSettings.ConfigurationModule {
            moduleId: "messageViewer"
            text: KI18n.i18nc("@title", "Message Viewer")
            icon.name: "mail-read"
            page: function(): Component {
                return Qt.createComponent("MessageViewerSettingsPage.qml");
            }
        }
    ]

    readonly property Component sievePage: Component {
        Sieve.SieveSettingsPage {}
    }
}
