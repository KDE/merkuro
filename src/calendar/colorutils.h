// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

#pragma once

#include <QColor>
#include <QObject>
#include <merkurokdatetime.h>
#include <qqmlregistration.h>

/*!
 * \brief The colors used to display incidences.
 */
class ColorUtils : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    explicit ColorUtils(QObject *parent = nullptr);

    /*! Returns whether white text is preferred over black text on \a color. */
    Q_INVOKABLE static bool isDarkColor(const QColor &color);

    /*!
     * Returns the translucent color of the bar behind an incidence.
     *
     * The bar is more transparent by \a pastDimLevel when \a end is in the past.
     */
    Q_INVOKABLE static QColor
    incidenceBackgroundColor(const QColor &color, bool darkMode, const Merkuro::KDateTime &end = Merkuro::KDateTime{}, qreal pastDimLevel = 0.0);

    /*! Returns the color of the text on top of incidenceBackgroundColor(), in a view with the color \a viewColor. */
    Q_INVOKABLE static QColor
    incidenceLabelColor(const QColor &color, const QColor &viewColor, const Merkuro::KDateTime &end = Merkuro::KDateTime{}, qreal pastDimLevel = 0.0);

    /*! Returns a shade of \a color that is readable on the opaque \a background. */
    Q_INVOKABLE static QColor readableColor(const QColor &color, const QColor &background);
};
