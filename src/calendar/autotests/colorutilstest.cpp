// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "colorutils.h"

#include <KColorUtils>
#include <QTest>

using namespace Qt::StringLiterals;

class ColorUtilsTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void labelIsReadable_data()
    {
        QTest::addColumn<QColor>("view");
        QTest::addColumn<qreal>("dimLevel");

        const QColor dark(u"#1b1e20"_s);
        QTest::newRow("light") << QColor(Qt::white) << 0.0;
        QTest::newRow("dark") << dark << 0.0;
        QTest::newRow("light, past event") << QColor(Qt::white) << 0.4;
        QTest::newRow("dark, past event") << dark << 0.4;
    }

    void labelIsReadable()
    {
        QFETCH(const QColor, view);
        QFETCH(const qreal, dimLevel);

        const Merkuro::KDateTime end(QDateTime::currentDateTime().addDays(-1));
        for (const auto &name : {u"black"_s,
                                 u"white"_s,
                                 u"#2f6b05"_s,
                                 u"#103000"_s,
                                 u"#1abc9c"_s,
                                 u"#1f6f63"_s,
                                 u"#a08a9a"_s,
                                 u"#f1e8c8"_s,
                                 u"#ffcc00"_s,
                                 u"#9be32c"_s,
                                 u"#3daee9"_s,
                                 u"#0000ff"_s,
                                 u"#ff0000"_s,
                                 u"#7a0019"_s}) {
            const QColor color(name);
            const QColor bar = ColorUtils::incidenceBackgroundColor(color, ColorUtils::isDarkColor(view), end, dimLevel);
            const QColor label = ColorUtils::incidenceLabelColor(color, view, end, dimLevel);
            QCOMPARE(label.alpha(), 255);
            QVERIFY2(KColorUtils::contrastRatio(label, KColorUtils::overlayColors(view, bar)) >= 4.5, qPrintable(name));
            QVERIFY2(KColorUtils::contrastRatio(ColorUtils::readableColor(color, view), view) >= 4.5, qPrintable(name));
        }
    }

    void readableColorIsKept()
    {
        const QColor color(u"#2f6b05"_s);
        QCOMPARE(ColorUtils::readableColor(color, Qt::white), color);
    }

    void onlyPastEventsAreDimmed()
    {
        const QColor color(u"#1abc9c"_s);
        const QColor normal = ColorUtils::incidenceBackgroundColor(color, false);
        const auto now = QDateTime::currentDateTime();
        QCOMPARE(ColorUtils::incidenceBackgroundColor(color, false, Merkuro::KDateTime(now.addDays(1)), 0.4), normal);
        QVERIFY(ColorUtils::incidenceBackgroundColor(color, false, Merkuro::KDateTime(now.addDays(-1)), 0.4).alpha() < normal.alpha());
    }
};

QTEST_GUILESS_MAIN(ColorUtilsTest)

#include "colorutilstest.moc"
