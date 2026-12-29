#!/bin/sh
# SPDX-FileCopyrightText: 2020 Daniel Vrátil <dvratil@kde.org>
# SPDX-License-Identifier: GPL-2.0-or-later

# Use custom instance to avoid clash with system-wide instance
export AKONADI_INSTANCE="flatpak-merkuro"

# Flatpak sets the modification time of all files to 1970, so KService can't
# notice that an update of the app changed them. Update its cache ourselves.
kbuildsycoca6

# Both keep running after the launcher quits, so that reminders still work.
# Starting them again is harmless.
akonadictl --instance="${AKONADI_INSTANCE}" start
kalendarac &

# Used for the autostart at login
if [ "$1" = "--background" ]; then
    exit 0
fi

# .. aaaaand lift-off
merkurolauncher "$@"
