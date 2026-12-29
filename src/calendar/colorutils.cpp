// SPDX-FileCopyrightText: 2021 Claudio Cambra <claudio.cambra@gmail.com>
// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "colorutils.h"

#include <KColorUtils>

namespace
{
constexpr qreal minimumContrast = 4.5;

qreal darkness(const QColor &color)
{
    // https://forum.qt.io/topic/106362/best-way-to-set-text-color-for-maximum-contrast-on-background-color/
    return 1.0 - (0.299 * color.redF() + 0.587 * color.greenF() + 0.114 * color.blueF());
}

// Same as Qt.lighter() and Qt.darker()
QColor lighter(const QColor &color, qreal factor)
{
    return color.lighter(qRound(factor * 100));
}

QColor darker(const QColor &color, qreal factor)
{
    return color.darker(qRound(factor * 100));
}
}

ColorUtils::ColorUtils(QObject *parent)
    : QObject(parent)
{
}

bool ColorUtils::isDarkColor(const QColor &color)
{
    return color.alpha() > 0 && darkness(color) >= 0.4;
}

QColor ColorUtils::incidenceBackgroundColor(const QColor &color, bool darkMode, const Merkuro::KDateTime &end, qreal pastDimLevel)
{
    const qreal colorDarkness = darkness(color);
    qreal alpha = 0.7;
    if (darkMode) {
        alpha = colorDarkness >= 0.5 ? 0.6 : 0.4;
    }
    if (pastDimLevel > 0 && end.isValid() && end.dateTime() < QDateTime::currentDateTimeUtc()) {
        alpha = qMax(0.0, alpha - pastDimLevel);
    }

    QColor background = colorDarkness > 0.9 ? lighter(color, 1.5) : color;
    background.setAlphaF(alpha);
    return background;
}

QColor ColorUtils::incidenceLabelColor(const QColor &color, const QColor &viewColor, const Merkuro::KDateTime &end, qreal pastDimLevel)
{
    const QColor bar = incidenceBackgroundColor(color, isDarkColor(viewColor), end, pastDimLevel);
    return readableColor(color, KColorUtils::overlayColors(viewColor, bar));
}

QColor ColorUtils::readableColor(const QColor &color, const QColor &background)
{
    const bool darken = KColorUtils::contrastRatio(Qt::black, background) >= KColorUtils::contrastRatio(Qt::white, background);
    const qreal colorDarkness = darkness(color);

    QColor shade;
    if (darken) {
        shade = colorDarkness >= 0.68 ? color : darker(color, 2.1);
    } else if (colorDarkness >= 0.9) {
        shade = Qt::white;
    } else {
        shade = lighter(color, colorDarkness >= 0.5 ? 2.1 : 1.5);
    }

    const QColor target = darken ? Qt::black : Qt::white;
    QColor result = shade;
    for (int step = 1; step <= 10 && KColorUtils::contrastRatio(result, background) < minimumContrast; ++step) {
        result = KColorUtils::mix(shade, target, step / 10.0);
    }
    return result;
}

#include "moc_colorutils.cpp"
