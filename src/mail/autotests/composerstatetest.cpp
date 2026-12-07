// SPDX-FileCopyrightText: 2026 Carl Schwan <carlschwan@kde.org>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "../composerstate.h"

#include <KLocalizedString>
#include <QSignalSpy>
#include <QTemporaryFile>
#include <QTest>

using namespace Qt::Literals::StringLiterals;

class ComposerStateTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        KLocalizedString::setLanguages({u"en_US"_s});
    }

    void snapshotOwnsContent()
    {
        QTemporaryFile file;
        QVERIFY(file.open());
        const QByteArray content("attachment\0\xff\r\n", 14);
        QCOMPARE(file.write(content), content.size());
        QVERIFY(file.flush());
        const auto url = QUrl::fromLocalFile(file.fileName());

        ComposerState state;
        state.setIdentityUoid(42);
        state.setSubject(u"Subject"_s);
        state.setBody(u"Body"_s);
        state.setSign(true);
        state.setEncrypt(true);
        state.setCryptoProtocol(ComposerState::SMime);
        state.headerModel()->setValue(0, u"Alice <alice@example.org>"_s);
        state.headerModel()->setType(1, MailHeaderModel::BCC);
        state.headerModel()->setValue(1, u"hidden@example.org"_s);
        state.headerModel()->setType(2, MailHeaderModel::ReplyTo);
        state.headerModel()->setValue(2, u"reply@example.org"_s);
        QVERIFY(state.attachmentModel()->addAttachment(url));

        const auto snapshot = state.snapshot();
        QVERIFY(file.remove());
        state.setSubject(u"Changed"_s);
        state.setBody(u"Changed"_s);
        state.setSign(false);
        state.headerModel()->setValue(0, u"bob@example.org"_s);
        state.attachmentModel()->remove(0);

        QCOMPARE(snapshot.identityUoid, 42U);
        QCOMPARE(snapshot.subject, u"Subject"_s);
        QCOMPARE(snapshot.body, u"Body"_s);
        QVERIFY(snapshot.cryptography.sign);
        QVERIFY(snapshot.cryptography.encrypt);
        QCOMPARE(snapshot.cryptography.protocol, ComposerState::SMime);
        QCOMPARE(snapshot.to, QStringList{u"Alice <alice@example.org>"_s});
        QCOMPARE(snapshot.bcc, QStringList{u"hidden@example.org"_s});
        QCOMPARE(snapshot.replyTo, QStringList{u"reply@example.org"_s});
        QVERIFY(snapshot.cc.isEmpty());
        QCOMPARE(snapshot.attachments.size(), 1);
        QCOMPARE(snapshot.attachments.constFirst().data, content);
        QCOMPARE(snapshot.attachments.constFirst().fileName, url.fileName());
        QCOMPARE(snapshot.attachments.constFirst().url, url);
        QVERIFY(!snapshot.attachments.constFirst().mimeType.isEmpty());

        QVERIFY(state.attachmentModel()->attachments().isEmpty());
    }

    void sendWarnings_data()
    {
        QTest::addColumn<QString>("subject");
        QTest::addColumn<QString>("body");
        QTest::addColumn<QString>("signature");
        QTest::addColumn<bool>("hasAttachment");
        QTest::addColumn<int>("warningCount");

        QTest::newRow("complete") << u"Hello"_s << u"How are you?"_s << QString() << false << 0;
        QTest::newRow("missing-subject") << u" \t"_s << u"Hello"_s << QString() << false << 1;
        QTest::newRow("missing-body") << u"Hello"_s << u" \n"_s << QString() << false << 1;
        QTest::newRow("both-empty") << QString() << QString() << QString() << false << 2;
        QTest::newRow("signature-only") << u"Hello"_s << u"\n\n-- \nAttached by Example"_s << u"\n\n-- \nAttached by Example"_s << false << 1;
        QTest::newRow("missing-attachment") << u"Hello"_s << u"Please see the ATTACHED report."_s << QString() << false << 1;
        QTest::newRow("subject-mentions-attachment") << u"Attachment"_s << QString() << QString() << false << 2;
        QTest::newRow("attachment-present") << u"Hello"_s << u"Please see the attached report."_s << QString() << true << 0;
        QTest::newRow("quoted-attachment") << u"Re: Attachment"_s << u"Thanks!\n> Please see the attached report."_s << QString() << false << 0;
    }

    void sendWarnings()
    {
        QFETCH(QString, subject);
        QFETCH(QString, body);
        QFETCH(QString, signature);
        QFETCH(bool, hasAttachment);
        QFETCH(int, warningCount);

        ComposerState state;
        QTemporaryFile file;
        if (hasAttachment) {
            QVERIFY(file.open());
            QVERIFY(state.attachmentModel()->addAttachment(QUrl::fromLocalFile(file.fileName())));
        }
        QCOMPARE(state.sendWarnings(subject, body, signature).size(), warningCount);
    }

    void attachmentLoading()
    {
        AttachmentModel model(nullptr);
        QSignalSpy inserted(&model, &QAbstractItemModel::rowsInserted);
        QVERIFY(!model.addAttachment(QUrl(u"https://example.org/file"_s)));
        QTemporaryFile file;
        QVERIFY(file.open());
        const auto url = QUrl::fromLocalFile(file.fileName());
        QVERIFY(file.remove());
        QVERIFY(!model.addAttachment(url));
        QCOMPARE(model.rowCount(), 0);
        QCOMPARE(inserted.count(), 0);

        // A readable empty attachment is valid, unlike a failed read.
        QVERIFY(file.open());
        QVERIFY(model.addAttachment(QUrl::fromLocalFile(file.fileName())));
        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(inserted.count(), 1);
        QVERIFY(model.attachments().constFirst().data.isEmpty());
        QVERIFY(!model.data({}, Qt::DisplayRole).isValid());
        model.remove(-1);
        model.remove(1);
        QCOMPARE(model.rowCount(), 1);
    }
};

QTEST_GUILESS_MAIN(ComposerStateTest)
#include "composerstatetest.moc"
