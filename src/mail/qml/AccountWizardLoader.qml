// SPDX-FileCopyrightText: 2026 KDE Contributors
// SPDX-License-Identifier: LGPL-2.0-or-later

pragma ComponentBehavior: Bound

import QtQuick
import org.kde.pim.accountwizard as AccountWizard

Loader {
    id: root

    required property Window hostWindow

    active: false
    visible: false
    sourceComponent: AccountWizard.AccountWizardWindow {
        id: wizard

        transientParent: root.hostWindow
        visible: true

        onVisibleChanged: {
            if (!wizard.visible) {
                root.active = false;
            }
        }
    }
}
