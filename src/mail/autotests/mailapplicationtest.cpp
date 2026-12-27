// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "mailapplication.h"

#include <KConfigGroup>
#include <KSharedConfig>
#include <KirigamiActionCollection>
#include <QAction>
#include <QStandardPaths>
#include <QTest>

using namespace Qt::Literals::StringLiterals;

class MailApplicationTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
    }

    void cleanup()
    {
        KSharedConfig::openConfig()->deleteGroup(u"Shortcuts"_s);
    }

    void defaultShortcutsAreUnique()
    {
        MailApplication application;

        QHash<QKeySequence, QString> seen;
        const auto collections = application.actionCollections();
        for (const auto collection : collections) {
            const auto actions = collection->actions();
            for (const auto action : actions) {
                const auto shortcuts = KirigamiActionCollection::defaultShortcuts(action);
                for (const auto &shortcut : shortcuts) {
                    if (shortcut.isEmpty()) {
                        continue;
                    }
                    QVERIFY2(
                        !seen.contains(shortcut),
                        qPrintable(u"%1 is the default shortcut of both %2 and %3"_s.arg(shortcut.toString(), seen.value(shortcut), action->objectName())));
                    seen.insert(shortcut, action->objectName());
                }
            }
        }
        QCOMPARE(seen.value(QKeySequence(Qt::Key_N)), u"go_next_message"_s);
        QCOMPARE(seen.value(QKeySequence(Qt::Key_R)), u"mail_reply"_s);
        QCOMPARE(seen.value(QKeySequence(Qt::CTRL | Qt::Key_R)), u"mark_read"_s);
    }

    void shortcutsAreConfigurable()
    {
        KSharedConfig::openConfig()->group(u"Shortcuts"_s).writeEntry("go_next_message", u"J"_s);

        MailApplication application;
        QCOMPARE(application.action(u"go_next_message"_s)->shortcuts(), QList<QKeySequence>{QKeySequence(Qt::Key_J)});

        // The other actions keep their default shortcuts.
        const QList<QKeySequence> previous{QKeySequence(Qt::Key_P), QKeySequence(Qt::Key_Left)};
        QCOMPARE(application.action(u"go_prev_message"_s)->shortcuts(), previous);
        QCOMPARE(application.action(u"mail_reply"_s)->shortcut(), QKeySequence(Qt::Key_R));
    }
};

QTEST_MAIN(MailApplicationTest)
#include "mailapplicationtest.moc"
