// SPDX-FileCopyrightText: 2023 Carl Schwan <carl@carlschwan.eu>
// SPDX-License-Identifier: LGPL-2.1-or-later

#pragma once

#include <abstractmerkuroapplication.h>

class MailApplication : public AbstractMerkuroApplication
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    explicit MailApplication(QObject *parent = nullptr);
    ~MailApplication() override;

Q_SIGNALS:
    void createNewMail();
    void checkMail();
    void goToNextMessage();
    void goToPreviousMessage();
    void goToNextUnreadMessage();
    void goToPreviousUnreadMessage();

    void errorOccurred(const QString &error);

private:
    void setupActions() override;
};
