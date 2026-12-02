// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "../subjectutil.h"

#include <KMime/Message>
#include <QTest>

using namespace Qt::Literals::StringLiterals;

class SubjectUtilTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void replySubject_data()
    {
        QTest::addColumn<QByteArray>("subject");
        QTest::addColumn<QString>("expected");

        QTest::newRow("plain") << "Hello"_ba << u"Re: Hello"_s;
        QTest::newRow("existing") << "Re: Hello"_ba << u"Re: Hello"_s;
        QTest::newRow("lowercase") << "re: Hello"_ba << u"Re: Hello"_s;
        QTest::newRow("space before colon") << "RE : Hello"_ba << u"Re: Hello"_s;
        QTest::newRow("counter") << "Re[2]: Hello"_ba << u"Re: Hello"_s;
        QTest::newRow("numbered") << "Re3: Hello"_ba << u"Re: Hello"_s;
        QTest::newRow("repeated") << "Re: Re: Re: Hello"_ba << u"Re: Hello"_s;
        QTest::newRow("leading whitespace") << "  Re: Hello"_ba << u"Re: Hello"_s;
        QTest::newRow("forward kept") << "Fwd: Hello"_ba << u"Re: Fwd: Hello"_s;
        QTest::newRow("prefix inside word") << "Rebase: Hello"_ba << u"Re: Rebase: Hello"_s;
    }

    void replySubject()
    {
        QFETCH(QByteArray, subject);
        QFETCH(QString, expected);

        KMime::Message message;
        message.setContent("Subject: " + subject + "\n\nBody\n");
        message.parse();
        QCOMPARE(SubjectUtil::replySubject(message), expected);
    }

    void forwardSubject_data()
    {
        QTest::addColumn<QByteArray>("subject");
        QTest::addColumn<QString>("expected");

        QTest::newRow("plain") << "Hello"_ba << u"Fwd: Hello"_s;
        QTest::newRow("existing") << "Fwd: Hello"_ba << u"Fwd: Hello"_s;
        QTest::newRow("outlook") << "FW: Hello"_ba << u"Fwd: Hello"_s;
        QTest::newRow("mixed") << "fw: Fwd: Hello"_ba << u"Fwd: Hello"_s;
        QTest::newRow("reply kept") << "Re: Hello"_ba << u"Fwd: Re: Hello"_s;
    }

    void forwardSubject()
    {
        QFETCH(QByteArray, subject);
        QFETCH(QString, expected);

        KMime::Message message;
        message.setContent("Subject: " + subject + "\n\nBody\n");
        message.parse();
        QCOMPARE(SubjectUtil::forwardSubject(message), expected);
    }

    void stripOffPrefixes_data()
    {
        QTest::addColumn<QString>("subject");
        QTest::addColumn<QString>("expected");

        QTest::newRow("plain") << u"Hello"_s << u"Hello"_s;
        QTest::newRow("reply") << u"Re: Hello"_s << u"Hello"_s;
        QTest::newRow("forward") << u"Fwd: Hello"_s << u"Hello"_s;
        QTest::newRow("mixed") << u"RE: fw: Re[2]: Hello"_s << u"Hello"_s;
        QTest::newRow("prefix inside word") << u"Rebase: Hello"_s << u"Rebase: Hello"_s;
        QTest::newRow("prefix later") << u"Hello Re: World"_s << u"Hello Re: World"_s;
    }

    void stripOffPrefixes()
    {
        QFETCH(QString, subject);
        QFETCH(QString, expected);

        QCOMPARE(SubjectUtil::stripOffPrefixes(subject), expected);
    }

    void missingSubject()
    {
        KMime::Message message;
        message.setContent("From: author@example.org\n\nBody\n");
        message.parse();
        QCOMPARE(SubjectUtil::replySubject(message), QString());
        QCOMPARE(SubjectUtil::forwardSubject(message), QString());
    }
};

QTEST_GUILESS_MAIN(SubjectUtilTest)
#include "subjectutiltest.moc"
