// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "kdatetimefactory.h"

KDateTimeFactory::KDateTimeFactory(QObject *parent)
    : QObject(parent)
{
}

Merkuro::KDateTime KDateTimeFactory::now() const
{
    return Merkuro::KDateTime(QDateTime::currentDateTime());
}

Merkuro::KDateTime KDateTimeFactory::fromDateTime(const QDateTime &dateTime) const
{
    return Merkuro::KDateTime(dateTime);
}

Merkuro::KDateTime KDateTimeFactory::fromLocaleTimeString(const QString &value, QLocale::FormatType format) const
{
    const QLocale locale;
    QTime time = locale.toTime(value, format);
    // The strict parse drops a time typed without the locale's
    // AM/PM marker; try its other formats, then a 24-hour clock.
    for (const auto fallback : {QLocale::LongFormat, QLocale::ShortFormat, QLocale::NarrowFormat}) {
        if (!time.isValid() && fallback != format) {
            time = locale.toTime(value, fallback);
        }
    }
    if (!time.isValid()) {
        time = QTime::fromString(value, QStringLiteral("HH:mm"));
    }
    if (!time.isValid()) {
        time = QTime::fromString(value, QStringLiteral("H:mm"));
    }
    if (!time.isValid()) {
        // "05:00am": marker typed against the minutes.
        time = QTime::fromString(value.simplified().remove(u' '), QStringLiteral("h:mmap"));
    }
    return time.isValid() ? Merkuro::KDateTime(QDateTime(QDate::currentDate(), time)) : Merkuro::KDateTime();
}

Merkuro::KDateTime KDateTimeFactory::invalid() const
{
    return Merkuro::KDateTime();
}
