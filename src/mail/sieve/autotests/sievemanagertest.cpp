// SPDX-FileCopyrightText: 2026 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "../sievemanager.h"

#include <KLocalizedString>
#include <QAbstractItemModelTester>
#include <QHostAddress>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>

using namespace Qt::Literals::StringLiterals;

class FakeServer : public QTcpServer
{
    Q_OBJECT

public:
    QMap<QByteArray, QByteArray> scripts;
    QByteArray active;
    QByteArray rejected;
    QByteArray unreadable;
    QByteArray extensions;

    FakeServer()
    {
        connect(this, &QTcpServer::newConnection, this, [this] {
            auto socket = nextPendingConnection();
            socket->write("\"SASL\" \"PLAIN\"\r\n\"SIEVE\" \"" + extensions + "\"\r\nOK\r\n");
            connect(socket, &QTcpSocket::readyRead, this, [this, socket] {
                m_buffer += socket->readAll();
                while (handleCommand(socket)) { }
            });
        });
    }

private:
    bool handleCommand(QTcpSocket *socket)
    {
        const auto end = m_buffer.indexOf("\r\n");
        if (end < 0) {
            return false;
        }
        const auto line = m_buffer.first(end);
        const auto command = line.first(line.indexOf(' ') < 0 ? line.size() : line.indexOf(' '));
        const auto name = line.split('"').value(1);
        qsizetype consumed = end + 2;
        if (command == "PUTSCRIPT") {
            const auto length = line.sliced(line.lastIndexOf('{') + 1).chopped(2).toLongLong();
            if (m_buffer.size() < consumed + length + 2) {
                return false;
            }
            if (rejected.isEmpty()) {
                scripts[name] = m_buffer.sliced(consumed, length);
                socket->write("OK\r\n");
            } else {
                socket->write("NO \"" + rejected + "\"\r\n");
            }
            consumed += length + 2;
        } else if (command == "GETSCRIPT") {
            const auto script = scripts.value(name);
            socket->write(name == unreadable ? "NO \"unreadable\"\r\n"_ba : '{' + QByteArray::number(script.size()) + "}\r\n" + script + "\r\nOK\r\n");
        } else if (command == "LISTSCRIPTS") {
            for (const auto &script : scripts.keys()) {
                socket->write('"' + script + '"' + (script == active ? " ACTIVE" : "") + "\r\n");
            }
            socket->write("OK\r\n");
        } else {
            if (command == "SETACTIVE") {
                active = name;
            }
            socket->write("OK\r\n");
        }
        m_buffer.remove(0, consumed);
        return true;
    }

    QByteArray m_buffer;
};

class SieveManagerTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase();
    void init();
    void cleanup();
    void createFirstRule();
    void editRules();
    void inactiveScripts();
    void severalScripts();
    void refreshScripts();
    void rejectedRule();
    void invalidScript();
    void failedLoad();
    void loadDraft();
    void draftValidity();
    void supportedOptions();
    void ruleFromMessage();
    void outOfOffice();

private:
    void connectManager();

    std::unique_ptr<FakeServer> m_server;
    std::unique_ptr<SieveManager> m_manager;
};

void SieveManagerTest::initTestCase()
{
    qputenv("AKONADI_INSTANCE", "merkuro-sieve-manager-test");
    KLocalizedString::setApplicationDomain("merkuro");
}

void SieveManagerTest::init()
{
    m_server = std::make_unique<FakeServer>();
    QVERIFY(m_server->listen(QHostAddress::LocalHost));
    m_manager = std::make_unique<SieveManager>();
}

void SieveManagerTest::cleanup()
{
    m_manager.reset();
    m_server.reset();
}

void SieveManagerTest::connectManager()
{
    m_manager->m_server = QUrl(u"sieve://test:password@127.0.0.1?x-allow-unencrypted=true&x-mech=PLAIN"_s);
    m_manager->m_server.setPort(m_server->serverPort());
    m_manager->startOperation();
    m_manager->m_client.execute(m_manager->m_server, SieveClient::List);
    QTRY_VERIFY(!m_manager->busy());
}

void SieveManagerTest::createFirstRule()
{
    connectManager();
    QVERIFY(m_manager->canEditRules({}));
    QCOMPARE(m_manager->scriptModel()->rowCount(), 0);

    SieveRuleDraft draft;
    draft.load(m_manager->scriptModel(), {}, -1);
    QVERIFY(!draft.modified());
    QVERIFY(!draft.valid());
    QVERIFY(draft.setData(draft.index(0), u"failed"_s, SieveRuleDraft::ValueRole));
    draft.setMove(true);
    draft.setFolder(u"CI"_s);
    QVERIFY(draft.valid());

    QSignalSpy saved(m_manager.get(), &SieveManager::rulesSaved);
    m_manager->saveRule(&draft);
    QTRY_VERIFY(!m_manager->busy());
    QCOMPARE(saved.size(), 1);
    QCOMPARE(m_manager->errorMessage(), QString());
    QCOMPARE(m_manager->statusMessage(), QString());
    QCOMPARE(m_server->active, "Merkuro");
    QCOMPARE(m_manager->activeScript(), u"Merkuro"_s);
    QCOMPARE(m_manager->scripts(), QStringList{u"Merkuro"_s});
    QVERIFY(m_server->scripts.value("Merkuro").contains("fileinto \"CI\";\r\n"));
    const auto script = m_manager->scriptModel()->scriptIndex(u"Merkuro"_s);
    QCOMPARE(m_manager->scriptModel()->rowCount(script), 1);
    QVERIFY(script.data(SieveScriptModel::ActiveRole).toBool());
}

void SieveManagerTest::editRules()
{
    const QByteArray custom = "if   size :over 1M { discard; }";
    m_server->scripts = {{"main", custom + "\r\n# rule:[b]\r\nif header :contains \"subject\" \"b\" { stop; }\r\n"}, {"other", "keep;\r\n"}};
    m_server->active = "main";
    const auto model = m_manager->scriptModel();
    QAbstractItemModelTester tester(model);
    connectManager();
    const QPersistentModelIndex main = model->scriptIndex(u"main"_s);
    QCOMPARE(model->rowCount(), 2);
    QCOMPARE(model->rowCount(main), 2);
    QVERIFY(!model->index(0, 0, main).data(SieveScriptModel::EditableRole).toBool());
    QCOMPARE(model->index(1, 0, main).data(SieveScriptModel::TitleRole).toString(), u"b"_s);

    // Nothing to save.
    m_manager->moveRule(u"main"_s, 1, 5);
    QVERIFY(!m_manager->busy());

    m_manager->setRuleEnabled(u"main"_s, 1, false);
    QTRY_VERIFY(!m_manager->busy());
    QVERIFY(m_server->scripts.value("main").startsWith(custom));
    QVERIFY(m_server->scripts.value("main").contains("if false # allof (header :contains \"subject\" \"b\")"));

    const QPersistentModelIndex rule = model->index(1, 0, main);
    m_manager->moveRule(u"main"_s, 1, -3);
    QTRY_VERIFY(!m_manager->busy());
    QCOMPARE(rule.row(), 0);
    QCOMPARE(rule.data(SieveScriptModel::RuleRowRole).toInt(), 0);
    QVERIFY(m_server->scripts.value("main").trimmed().endsWith(custom));

    m_manager->removeRule(u"main"_s, 0);
    QTRY_VERIFY(!m_manager->busy());
    QCOMPARE(m_server->scripts.value("main").trimmed(), custom);
    QCOMPARE(m_server->scripts.value("other"), "keep;\r\n");
}

void SieveManagerTest::inactiveScripts()
{
    const QByteArray script = "if header :contains \"subject\" \"b\" { stop; }\r\n";
    m_server->scripts = {{"company-default", "keep;\r\n"}, {"forward", script}};
    m_server->active = "company-default";
    connectManager();
    const auto model = m_manager->scriptModel();
    const QPersistentModelIndex forward = model->scriptIndex(u"forward"_s);
    QCOMPARE(model->index(0, 0).data(SieveScriptModel::TitleRole).toString(), u"company-default"_s);
    QVERIFY(model->index(0, 0).data(SieveScriptModel::ActiveRole).toBool());
    QVERIFY(!forward.data(SieveScriptModel::ActiveRole).toBool());
    QVERIFY(model->index(0, 0, forward).data(SieveScriptModel::EditableRole).toBool());

    // Editing an inactive script must not activate it.
    m_manager->setRuleEnabled(u"forward"_s, 0, false);
    QTRY_VERIFY(!m_manager->busy());
    QVERIFY(m_server->scripts.value("forward").contains("if false #"));
    QCOMPARE(m_server->active, "company-default");

    m_manager->setScriptActive(u"forward"_s, true);
    QTRY_VERIFY(!m_manager->busy());
    QCOMPARE(m_server->active, "forward");
    QCOMPARE(m_manager->activeScript(), u"forward"_s);
    QVERIFY(forward.data(SieveScriptModel::ActiveRole).toBool());

    m_manager->setScriptActive(u"forward"_s, false);
    QTRY_VERIFY(!m_manager->busy());
    QCOMPARE(m_server->active, "");
    QVERIFY(!forward.data(SieveScriptModel::ActiveRole).toBool());

    m_manager->setRuleEnabled(u"forward"_s, 0, true);
    QTRY_VERIFY(!m_manager->busy());
    QCOMPARE(m_server->active, "");
}

void SieveManagerTest::severalScripts()
{
    m_server->scripts = {
        {"away",
         "require [\"variables\", \"vacation\"];\r\n"
         "if not address :domain \"From\" \"example.com\" { redirect \"other@example.com\"; stop; }\r\n"
         "if header :matches \"Subject\" \"*\" { set \"subjwas\" \": \"; }\r\n"
         "if address :domain \"From\" \"example.com\" { vacation :days 1 :addresses [\"a@example.com\"] \"Hello,\r\n\r\nI am away.\"; }\r\n"},
        {"lists",
         "require [\"mailbox\", \"fileinto\"];\r\n# Company list\r\n"
         "if header :contains \"List-Id\" \"company\" {\r\n"
         "    if header :matches \"Subject\" [\"*a*\", \"*b?c*\"] {\r\n        # Reports\r\n        fileinto :create \"Reports\";\r\n"
         "    } else {\r\n        fileinto :create \"Company\";\r\n    }\r\n}\r\n"},
    };
    connectManager();

    const auto model = m_manager->scriptModel();
    QCOMPARE(model->rowCount(model->scriptIndex(u"away"_s)), 3);
    QVERIFY(model->rule(u"away"_s, 0).editable);
    QVERIFY(!model->rule(u"away"_s, 1).editable);
    QCOMPARE(model->rule(u"away"_s, 2).replyMessage, u"Hello,\n\nI am away."_s);
    const auto lists = model->scriptIndex(u"lists"_s);
    QCOMPARE(model->rowCount(lists), 1);
    QCOMPARE(model->index(0, 0, lists).data(SieveScriptModel::TitleRole).toString(), u"Company list"_s);
    QCOMPARE(model->index(0, 0, lists).data(SieveScriptModel::ScriptNameRole).toString(), u"lists"_s);
}

void SieveManagerTest::refreshScripts()
{
    const QByteArray rule = "if header :contains \"subject\" \"b\" { stop; }\r\n";
    m_server->scripts = {{"a", rule}, {"b", rule + rule}, {"c", rule}};
    m_server->active = "b";
    const auto model = m_manager->scriptModel();
    QAbstractItemModelTester tester(model);
    connectManager();
    const QPersistentModelIndex child = model->index(0, 0, model->scriptIndex(u"b"_s));

    m_server->scripts = {{"b", rule}, {"c", rule + rule}, {"d", "keep;\r\n"}};
    connectManager();
    QCOMPARE(model->rowCount(), 3);
    QVERIFY(child.isValid());
    QCOMPARE(child.parent().row(), 0);
    QCOMPARE(model->rowCount(model->scriptIndex(u"b"_s)), 1);
    QCOMPARE(model->rowCount(model->scriptIndex(u"c"_s)), 2);

    // The text editor must show the rules saved in the meantime.
    m_manager->openScript(u"b"_s);
    QTRY_VERIFY(!m_manager->busy());
    m_manager->setRuleEnabled(u"b"_s, 0, false);
    QTRY_VERIFY(!m_manager->busy());
    m_manager->openScript(u"b"_s);
    QTRY_VERIFY(!m_manager->busy());
    QVERIFY(m_manager->scriptText().contains(u"if false #"_s));

    m_manager->openScript(u"d"_s);
    QTRY_VERIFY(!m_manager->busy());
    m_manager->deleteScript();
    QTRY_VERIFY(!m_manager->busy());
    QVERIFY(!model->scriptIndex(u"d"_s).isValid());
    QVERIFY(m_manager->canEditRules(u"b"_s));
}

void SieveManagerTest::rejectedRule()
{
    const QByteArray script = "# rule:[b]\r\nif header :contains \"subject\" \"b\" { stop; }\r\n";
    m_server->scripts = {{"main", script}};
    m_server->active = "main";
    m_server->rejected = "body is not supported";
    connectManager();

    SieveRuleDraft draft;
    draft.load(m_manager->scriptModel(), u"main"_s, 0);
    draft.setName(u"changed"_s);
    QSignalSpy saved(m_manager.get(), &SieveManager::rulesSaved);
    m_manager->saveRule(&draft);
    QTRY_VERIFY(!m_manager->busy());
    QCOMPARE(saved.size(), 0);
    QVERIFY(m_manager->errorMessage().contains(u"body is not supported"_s));
    const auto model = m_manager->scriptModel();
    QCOMPARE(model->index(0, 0, model->scriptIndex(u"main"_s)).data(SieveScriptModel::TitleRole).toString(), u"b"_s);
    QCOMPARE(m_server->scripts.value("main"), script);

    m_server->rejected.clear();
    m_manager->saveRule(&draft);
    QTRY_COMPARE(saved.size(), 1);
}

void SieveManagerTest::invalidScript()
{
    m_server->scripts = {{"main", "if {\r\n"}};
    m_server->active = "main";
    connectManager();
    QVERIFY(!m_manager->scriptModel()->scriptIndex(u"main"_s).data(SieveScriptModel::ErrorRole).toString().isEmpty());
    QCOMPARE(m_manager->scriptModel()->script(u"main"_s), u"if {\n"_s);
    QVERIFY(!m_manager->canEditRules(u"main"_s));
}

void SieveManagerTest::failedLoad()
{
    const QByteArray script = "if header :contains \"subject\" \"b\" { stop; }\r\n";
    m_server->scripts = {{"main", script}};
    m_server->active = "main";
    connectManager();
    QVERIFY(m_manager->canEditRules(u"main"_s));

    // The previously loaded rules might be outdated and must not be saved.
    m_server->unreadable = "main";
    connectManager();
    QVERIFY(!m_manager->errorMessage().isEmpty());
    QVERIFY(!m_manager->canEditRules(u"main"_s));
    m_manager->removeRule(u"main"_s, 0);
    QVERIFY(!m_manager->busy());
    QCOMPARE(m_server->scripts.value("main"), script);
}

void SieveManagerTest::loadDraft()
{
    SieveScriptModel model;
    model.setScripts({u"main"_s});
    model.setScript(u"main"_s,
                    u"if anyof (header :contains \"subject\" \"failed\", not header :contains \"from\" \"me\") { addflag \"\\\\Seen\"; }\n"
                    "if address :domain \"From\" \"example.com\" { vacation :days 1 :subject \"Away\" :addresses [\"a@example.com\", \"b@example.com\"] "
                    "\"Hello,\n\nI am away.\"; }\n"_s);

    SieveRuleDraft draft;
    draft.load(&model, u"main"_s, 0);
    QCOMPARE(draft.rowCount(), 2);
    QVERIFY(!draft.matchAll());
    QVERIFY(draft.markRead());
    QVERIFY(!draft.reply());
    QVERIFY(!draft.modified());
    QCOMPARE(draft.index(0).data(SieveRuleDraft::ValueRole).toString(), u"failed"_s);
    draft.setData(draft.index(0), u"passed"_s, SieveRuleDraft::ValueRole);
    QVERIFY(draft.modified());

    draft.load(&model, u"main"_s, 1);
    QVERIFY(!draft.modified());
    QCOMPARE(draft.index(0).data(SieveRuleDraft::MatchRole).toInt(), int(SieveRuleDraft::DomainIs));
    QVERIFY(draft.reply());
    QCOMPARE(draft.replyDays(), 1);
    QCOMPARE(draft.replySubject(), u"Away"_s);
    QCOMPARE(draft.replyMessage(), u"Hello,\n\nI am away."_s);
    QCOMPARE(draft.replyAddresses(), u"a@example.com, b@example.com"_s);
}

void SieveManagerTest::draftValidity()
{
    SieveRuleDraft draft;
    QAbstractItemModelTester tester(&draft);
    const auto value = draft.index(0);
    draft.setData(value, u"a"_s, SieveRuleDraft::ValueRole);
    QVERIFY(draft.valid());

    draft.setData(value, SieveRuleDraft::Header, SieveRuleDraft::FieldRole);
    QVERIFY(!draft.valid());
    draft.setData(value, u"X-Spam Flag"_s, SieveRuleDraft::HeaderRole);
    QVERIFY(!draft.valid());
    draft.setData(value, u"X-Spam-Flag"_s, SieveRuleDraft::HeaderRole);
    QVERIFY(draft.valid());

    draft.setMove(true);
    QVERIFY(!draft.valid());
    draft.setDiscard(true);
    QVERIFY(!draft.move());
    QVERIFY(draft.valid());
    draft.setCopy(true);
    QVERIFY(!draft.valid());
    draft.setCopyTo(u"a@kde.org"_s);
    QVERIFY(draft.valid());

    draft.addCondition();
    QVERIFY(!draft.valid());
    draft.removeCondition(1);
    QVERIFY(draft.valid());
    draft.removeCondition(0);
    QCOMPARE(draft.rowCount(), 1);

    draft.setData(value, SieveRuleDraft::DomainIsNot, SieveRuleDraft::MatchRole);
    draft.setData(value, SieveRuleDraft::Subject, SieveRuleDraft::FieldRole);
    QCOMPARE(value.data(SieveRuleDraft::MatchRole).toInt(), int(SieveRuleDraft::IsNot));

    draft.setReply(true);
    QVERIFY(!draft.valid());
    draft.setReplyMessage(u"Away\n"_s);
    draft.setReplyAddresses(u"a@kde.org, ,b@kde.org,"_s);
    QVERIFY(draft.valid());
    QCOMPARE(draft.rule().replyAddresses, (QStringList{u"a@kde.org"_s, u"b@kde.org"_s}));
    draft.setReply(false);
    QVERIFY(draft.rule().replyMessage.isEmpty());

    draft.setCopy(false);
    draft.setDiscard(false);
    draft.setContinueProcessing(true);
    QVERIFY(!draft.valid());
}

void SieveManagerTest::supportedOptions()
{
    m_server->extensions = "fileinto";
    m_server->scripts = {{"main", "if header :contains \"subject\" \"b\" { vacation \"Away\"; }\r\n"}};
    connectManager();
    QCOMPARE(m_manager->scriptModel()->extensions(), QStringList{u"fileinto"_s});

    SieveRuleDraft draft;
    QVERIFY(draft.canReply());
    draft.load(m_manager->scriptModel(), u"main"_s, -1);
    QVERIFY(draft.canMove());
    QVERIFY(!draft.canSearchBody());
    QVERIFY(!draft.canSetFlags());
    QVERIFY(!draft.canCreateFolder());
    QVERIFY(!draft.canKeepCopy());
    QVERIFY(!draft.canReply());

    // The default values must not need an extension either.
    draft.addCondition();
    for (int row = 0; row < draft.rowCount(); ++row) {
        draft.setData(draft.index(row), u"a"_s, SieveRuleDraft::ValueRole);
    }
    draft.setCopy(true);
    draft.setCopyTo(u"a@example.com"_s);
    QVERIFY(draft.valid());
    QCOMPARE(draft.rule().requiredExtensions(), QStringList());

    // Already used by the rule.
    draft.load(m_manager->scriptModel(), u"main"_s, 0);
    QVERIFY(draft.canReply());
    QVERIFY(!draft.canSetFlags());
}

void SieveManagerTest::ruleFromMessage()
{
    QCOMPARE(m_manager->scriptForNewRule(), QString());
    QVERIFY(!m_manager->canEditRules({}));
    connectManager();
    QCOMPARE(m_manager->scriptForNewRule(), QString());
    QVERIFY(m_manager->canEditRules({}));

    m_server->scripts = {{"broken", "if {\r\n"}, {"main", "keep;\r\n"}, {"other", "keep;\r\n"}};
    m_server->active = "other";
    connectManager();
    QCOMPARE(m_manager->scriptForNewRule(), u"other"_s);
    m_server->active = "broken";
    connectManager();
    QCOMPARE(m_manager->scriptForNewRule(), u"main"_s);

    SieveRuleDraft draft;
    draft.loadCondition(m_manager->scriptModel(), u"main"_s, SieveRuleDraft::From, u"alice@example.com"_s);
    QVERIFY(draft.move());
    QVERIFY(!draft.modified());
    // The folder is missing.
    QVERIFY(!draft.valid());
    draft.setFolder(u"Alice"_s);
    QVERIFY(draft.valid());
    m_manager->saveRule(&draft);
    QTRY_VERIFY(!m_manager->busy());
    const auto script = m_server->scripts.value("main");
    QVERIFY(script.contains("address :is \"from\" \"alice@example.com\""));
    QVERIFY(script.contains("fileinto \"Alice\";"));
    QCOMPARE(m_server->active, "broken");

    m_server->scripts = {{"broken", "if {\r\n"}};
    connectManager();
    QVERIFY(!m_manager->canEditRules(m_manager->scriptForNewRule()));
}

void SieveManagerTest::outOfOffice()
{
    const QByteArray rule = "if header :contains \"subject\" \"b\" { stop; }";
    m_server->scripts = {{"main", rule + "\r\n"}};
    m_server->active = "main";
    connectManager();
    const auto model = m_manager->scriptModel();
    QCOMPARE(model->outOfOfficeRow(u"main"_s), -1);

    SieveRuleDraft draft;
    draft.loadOutOfOffice(model, u"main"_s, -1);
    QCOMPARE(draft.rowCount(), 0);
    QVERIFY(!draft.ruleEnabled());
    QVERIFY(!draft.valid());
    QVERIFY(!draft.startDate().isValid());
    draft.setRuleEnabled(true);
    draft.setReplyMessage(u"Away"_s);
    QVERIFY(draft.valid());
    draft.setStartDate(QDate(2020, 1, 3).startOfDay());
    draft.setEndDate(QDate(2020, 1, 2).startOfDay());
    QVERIFY(!draft.validDates());
    QVERIFY(!draft.valid());
    draft.setEndDate(QDate(2020, 1, 4).startOfDay());
    QVERIFY(draft.valid());
    QVERIFY(draft.ended());
    m_manager->saveRule(&draft);
    QTRY_VERIFY(!m_manager->busy());

    // Must be before the rules stopping the script.
    QCOMPARE(model->outOfOfficeRow(u"main"_s), 0);
    const auto index = model->index(0, 0, model->scriptIndex(u"main"_s));
    QVERIFY(index.data(SieveScriptModel::OutOfOfficeRole).toBool());
    QVERIFY(index.data(SieveScriptModel::RuleEnabledRole).toBool());
    const auto script = m_server->scripts.value("main");
    QVERIFY(script.contains("\"2020-01-03\""));
    QVERIFY(script.contains("\"2020-01-04\""));
    QVERIFY(script.indexOf("vacation \"Away\"") < script.indexOf(rule));

    draft.loadOutOfOffice(model, u"main"_s, 0);
    QCOMPARE(draft.startDate().date(), QDate(2020, 1, 3));
    QVERIFY(!draft.modified());
    draft.setStartDate({});
    draft.setRuleEnabled(false);
    m_manager->saveRule(&draft);
    QTRY_VERIFY(!m_manager->busy());
    QCOMPARE(model->rowCount(model->scriptIndex(u"main"_s)), 2);
    QVERIFY(m_server->scripts.value("main").contains("if false # allof (currentdate :value \"le\""));
}

QTEST_MAIN(SieveManagerTest)

#include "sievemanagertest.moc"
