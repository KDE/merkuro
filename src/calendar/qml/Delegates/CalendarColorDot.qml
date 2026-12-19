// SPDX-FileCopyrightText: 2026 Till Adam <till.adam@kdab.com>
// SPDX-License-Identifier: GPL-2.0-or-later

import QtQuick

// A dot with one slice per calendar, for a timed event in the month grid
Canvas {
    id: root

    required property list<color> colors

    onColorsChanged: requestPaint()
    onWidthChanged: requestPaint()

    onPaint: {
        const ctx = getContext("2d");
        ctx.reset();
        const radius = Math.min(width, height) / 2;
        const slice = 2 * Math.PI / root.colors.length;
        for (let i = 0; i < root.colors.length; ++i) {
            ctx.beginPath();
            ctx.moveTo(radius, radius);
            ctx.arc(radius, radius, radius, -Math.PI / 2 + i * slice, -Math.PI / 2 + (i + 1) * slice, false);
            ctx.closePath();
            ctx.fillStyle = root.colors[i];
            ctx.fill();
        }
    }
}
