// SPDX-FileCopyrightText: 2023 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-3.0-or-later

#include "mailapplication.h"
#include <KAuthorized>
#include <KLocalizedString>
#include <QIcon>

using namespace Qt::StringLiterals;

MailApplication::MailApplication(QObject *parent)
    : AbstractMerkuroApplication(parent)
{
    setupActions();
}

MailApplication::~MailApplication() = default;

void MailApplication::setupActions()
{
    AbstractMerkuroApplication::setupActions();

    auto actionName = QLatin1StringView("create_mail");
    if (KAuthorized::authorizeAction(actionName)) {
        auto action = mainCollection()->addAction(actionName, this, &MailApplication::createNewMail);
        action->setText(i18n("New Mail…"));
        action->setIcon(QIcon::fromTheme(u"mail-message-new"_s));
        mainCollection()->setDefaultShortcut(action, QKeySequence(Qt::CTRL | Qt::Key_N));
    }

    const auto checkMailActionName = QLatin1StringView("check_mail");
    if (KAuthorized::authorizeAction(checkMailActionName)) {
        const auto action = mainCollection()->addAction(checkMailActionName, this, &MailApplication::checkMail);
        action->setText(i18n("Check Mail"));
        action->setIcon(QIcon::fromTheme(u"mail-receive"_s));
        mainCollection()->setDefaultShortcut(action, QKeySequence(Qt::CTRL | Qt::Key_L));
    }

    auto action = new QAction(this);
    action->setIcon(QIcon::fromTheme(u"mail-mark-read-symbolic"_s));
    action->setText(i18nc("@action", "Mark as Read"));
    mainCollection()->addAction(u"mark_read"_s, action);
    mainCollection()->setDefaultShortcut(action, QKeySequence(Qt::CTRL | Qt::Key_R));

    action = new QAction(this);
    action->setIcon(QIcon::fromTheme(u"mail-mark-unread-symbolic"_s));
    action->setText(i18nc("@action", "Mark as Unread"));
    mainCollection()->addAction("mark_unread"_L1, action);
    mainCollection()->setDefaultShortcut(action, QKeySequence(Qt::CTRL | Qt::Key_U));

    action = new QAction(this);
    action->setCheckable(true);
    action->setIcon(QIcon::fromTheme(u"mail-mark-important-symbolic"_s));
    action->setText(i18nc("@action", "Mark as Important"));
    mainCollection()->addAction("mark_important"_L1, action);

    action = new QAction(QIcon::fromTheme(u"user-trash-symbolic"_s), i18nc("@action", "Move to Trash"), this);
    mainCollection()->addAction("mail_trash"_L1, action);
    mainCollection()->setDefaultShortcut(action, QKeySequence(u"Del"_s));

    action = new QAction(QIcon::fromTheme(u"user-trash-symbolic"_s), i18nc("@action", "Delete permanently"), this);
    mainCollection()->addAction("mail_delete"_L1, action);
    mainCollection()->setDefaultShortcut(action, QKeySequence(u"Shift+Del"_s));

    action = new QAction(QIcon::fromTheme(u"document-save-as-symbolic"_s), i18nc("@action", "Save as…"), this);
    mainCollection()->addAction("mail_save_as"_L1, action);

    action = new QAction(QIcon::fromTheme(u"edit-move-symbolic"_s), i18nc("@action", "Move to…"), this);
    mainCollection()->addAction("mail_move_to"_L1, action);
    mainCollection()->setDefaultShortcut(action, QKeySequence(Qt::Key_M));

    action = new QAction(QIcon::fromTheme(u"edit-copy-symbolic"_s), i18nc("@action", "Copy to…"), this);
    mainCollection()->addAction("mail_copy_to"_L1, action);
    mainCollection()->setDefaultShortcut(action, QKeySequence(Qt::Key_C));

    action = new QAction(QIcon::fromTheme(u"mail-reply-sender-symbolic"_s), i18nc("@action", "Reply"), this);
    mainCollection()->addAction("mail_reply"_L1, action);
    mainCollection()->setDefaultShortcut(action, QKeySequence(u"R"_s));

    action = new QAction(QIcon::fromTheme(u"mail-reply-all-symbolic"_s), i18nc("@action", "Reply to All"), this);
    mainCollection()->addAction("mail_reply_all"_L1, action);
    mainCollection()->setDefaultShortcut(action, QKeySequence(u"A"_s));

    action = new QAction(QIcon::fromTheme(u"mail-forward-symbolic"_s), i18nc("@action", "Forward"), this);
    mainCollection()->addAction("mail_forward"_L1, action);
    mainCollection()->setDefaultShortcut(action, QKeySequence(u"F"_s));

    action = new QAction(QIcon::fromTheme(u"mail-send"_s), i18nc("@action", "Send now"), this);
    mainCollection()->addAction("send_now"_L1, action);

    action = new QAction(QIcon::fromTheme(u"mail-queue"_s), i18nc("@action", "Reschedule"), this);
    mainCollection()->addAction("mail_reschedule"_L1, action);

    action = mainCollection()->addAction("go_next_message"_L1, this, &MailApplication::goToNextMessage);
    action->setText(i18nc("@action", "Next Message"));
    mainCollection()->setDefaultShortcuts(action, {QKeySequence(Qt::Key_N), QKeySequence(Qt::Key_Right)});

    action = mainCollection()->addAction("go_prev_message"_L1, this, &MailApplication::goToPreviousMessage);
    action->setText(i18nc("@action", "Previous Message"));
    mainCollection()->setDefaultShortcuts(action, {QKeySequence(Qt::Key_P), QKeySequence(Qt::Key_Left)});

    action = mainCollection()->addAction("go_next_unread_message"_L1, this, &MailApplication::goToNextUnreadMessage);
    action->setText(i18nc("@action", "Next Unread Message"));
    action->setIcon(QIcon::fromTheme(u"go-next-symbolic"_s));
    mainCollection()->setDefaultShortcuts(action, {QKeySequence(Qt::Key_Plus), QKeySequence(Qt::Key_Plus | Qt::KeypadModifier)});

    action = mainCollection()->addAction("go_prev_unread_message"_L1, this, &MailApplication::goToPreviousUnreadMessage);
    action->setText(i18nc("@action", "Previous Unread Message"));
    action->setIcon(QIcon::fromTheme(u"go-previous-symbolic"_s));
    mainCollection()->setDefaultShortcuts(action, {QKeySequence(Qt::Key_Minus), QKeySequence(Qt::Key_Minus | Qt::KeypadModifier)});

    readSettings();
}

#include "moc_mailapplication.cpp"
