/*
  SPDX-FileCopyrightText: 2015-2026 Laurent Montel <montel@kde.org>

  SPDX-License-Identifier: GPL-2.0-only
*/

#include "searchrulestringtest.h"
#include "../searchrule/searchrulestring.h"
#include <Akonadi/Item>
#include <KMime/Message>
#include <QTest>
Q_DECLARE_METATYPE(MailCommon::SearchRule::Function)

SearchRuleStringTest::SearchRuleStringTest(QObject *parent)
    : QObject(parent)
{
}

void SearchRuleStringTest::shouldHaveDefaultValue()
{
    MailCommon::SearchRuleString searchrule;
    QCOMPARE(searchrule.function(), MailCommon::SearchRule::FuncContains);
    QVERIFY(searchrule.isEmpty());
}

void SearchRuleStringTest::shouldHaveRequirePart()
{
    QFETCH(QByteArray, field);
    QFETCH(MailCommon::SearchRule::RequiredPart, requiredpart);
    MailCommon::SearchRuleString ruleStatus(field);
    QCOMPARE(ruleStatus.requiredPart(), requiredpart);
}

void SearchRuleStringTest::shouldHaveRequirePart_data()
{
    QTest::addColumn<QByteArray>("field");
    QTest::addColumn<MailCommon::SearchRule::RequiredPart>("requiredpart");

    QTest::newRow("recipient") << QByteArray("<recipients>") << MailCommon::SearchRule::Envelope;
    QTest::newRow("status") << QByteArray("<status>") << MailCommon::SearchRule::Envelope;
    QTest::newRow("tag") << QByteArray("<tag>") << MailCommon::SearchRule::Envelope;
    QTest::newRow("subject") << QByteArray("subject") << MailCommon::SearchRule::Envelope;
    QTest::newRow("from") << QByteArray("from") << MailCommon::SearchRule::Envelope;
    QTest::newRow("sender") << QByteArray("sender") << MailCommon::SearchRule::Envelope;
    QTest::newRow("reply-to") << QByteArray("reply-to") << MailCommon::SearchRule::Envelope;
    QTest::newRow("to") << QByteArray("to") << MailCommon::SearchRule::Envelope;
    QTest::newRow("cc") << QByteArray("cc") << MailCommon::SearchRule::Envelope;
    QTest::newRow("in-reply-to") << QByteArray("in-reply-to") << MailCommon::SearchRule::Envelope;
    QTest::newRow("message-id") << QByteArray("message-id") << MailCommon::SearchRule::Envelope;
    QTest::newRow("references") << QByteArray("references") << MailCommon::SearchRule::Envelope;

    QTest::newRow("messages") << QByteArray("<message>") << MailCommon::SearchRule::CompleteMessage;
    QTest::newRow("body") << QByteArray("<body>") << MailCommon::SearchRule::CompleteMessage;

    QTest::newRow("unknown") << QByteArray("unknown") << MailCommon::SearchRule::Header;
}

void SearchRuleStringTest::shouldMatchString()
{
    QFETCH(QByteArray, field);
    QFETCH(MailCommon::SearchRule::Function, function);
    QFETCH(QString, contents);
    QFETCH(QByteArray, message);
    QFETCH(bool, matches);

    // GIVEN
    auto msg = std::make_shared<KMime::Message>();
    msg->setContent(message);
    msg->parse();
    Akonadi::Item item;
    item.setMimeType(KMime::Message::mimeType());
    item.setPayload(msg);
    const MailCommon::SearchRuleString rule(field, function, contents);

    // WHEN
    const bool result = rule.matches(item);

    // THEN
    QCOMPARE(result, matches);
}

void SearchRuleStringTest::shouldMatchString_data()
{
    QTest::addColumn<QByteArray>("field");
    QTest::addColumn<MailCommon::SearchRule::Function>("function");
    QTest::addColumn<QString>("contents");
    QTest::addColumn<QByteArray>("message");
    QTest::addColumn<bool>("matches");

    const QByteArray withCc = QByteArrayLiteral("From: a@example.com\nTo: b@example.com\nCc: c@example.com\nSubject: test\n\nbody\n");
    const QByteArray withoutCc = QByteArrayLiteral("From: a@example.com\nTo: b@example.com\nSubject: test\n\nbody\n");
    const QByteArray withEmptyCc = QByteArrayLiteral("From: a@example.com\nTo: b@example.com\nCc: \nSubject: test\n\nbody\n");
    const QByteArray withEmptyBody = QByteArrayLiteral("From: a@example.com\nTo: b@example.com\nSubject: test\n\n");
    const QByteArray withoutRecipients = QByteArrayLiteral("From: a@example.com\nSubject: test\n\nbody\n");
    const QString address = QStringLiteral("me@example.com");
    using MailCommon::SearchRule;

    QTest::newRow("contains-cc-present") << QByteArray("cc") << SearchRule::FuncContains << QStringLiteral("c@example") << withCc << true;
    QTest::newRow("contains-cc-missing") << QByteArray("cc") << SearchRule::FuncContains << address << withoutCc << false;
    QTest::newRow("containsnot-cc-present") << QByteArray("cc") << SearchRule::FuncContainsNot << address << withCc << true;
    QTest::newRow("containsnot-cc-present-matching") << QByteArray("cc") << SearchRule::FuncContainsNot << QStringLiteral("c@example") << withCc << false;
    QTest::newRow("containsnot-cc-missing") << QByteArray("cc") << SearchRule::FuncContainsNot << address << withoutCc << true;
    QTest::newRow("notequal-cc-missing") << QByteArray("cc") << SearchRule::FuncNotEqual << address << withoutCc << true;
    QTest::newRow("equals-cc-missing") << QByteArray("cc") << SearchRule::FuncEquals << address << withoutCc << false;
    QTest::newRow("notregexp-cc-missing") << QByteArray("cc") << SearchRule::FuncNotRegExp << address << withoutCc << true;
    QTest::newRow("regexp-cc-missing") << QByteArray("cc") << SearchRule::FuncRegExp << address << withoutCc << false;
    QTest::newRow("notstartwith-cc-missing") << QByteArray("cc") << SearchRule::FuncNotStartWith << address << withoutCc << true;
    QTest::newRow("notendwith-cc-missing") << QByteArray("cc") << SearchRule::FuncNotEndWith << address << withoutCc << true;
    QTest::newRow("containsnot-cc-empty") << QByteArray("cc") << SearchRule::FuncContainsNot << address << withEmptyCc << true;
    QTest::newRow("contains-cc-empty") << QByteArray("cc") << SearchRule::FuncContains << address << withEmptyCc << false;
    QTest::newRow("containsnot-body-empty") << QByteArray("<body>") << SearchRule::FuncContainsNot << QStringLiteral("foo") << withEmptyBody << true;
    QTest::newRow("contains-body-empty") << QByteArray("<body>") << SearchRule::FuncContains << QStringLiteral("foo") << withEmptyBody << false;
    QTest::newRow("isnotincategory-cc-missing") << QByteArray("cc") << SearchRule::FuncIsNotInCategory << QStringLiteral("work") << withoutCc << true;
    QTest::newRow("containsnot-recipients-missing") << QByteArray("<recipients>") << SearchRule::FuncContainsNot << address << withoutRecipients << true;
    QTest::newRow("notequal-recipients-missing") << QByteArray("<recipients>") << SearchRule::FuncNotEqual << address << withoutRecipients << true;
    QTest::newRow("equals-recipients-missing") << QByteArray("<recipients>") << SearchRule::FuncEquals << address << withoutRecipients << false;
    QTest::newRow("contains-tag") << QByteArray("<tag>") << SearchRule::FuncContains << QStringLiteral("important") << withCc << false;
    QTest::newRow("containsnot-tag") << QByteArray("<tag>") << SearchRule::FuncContainsNot << QStringLiteral("important") << withCc << false;
}

void SearchRuleStringTest::shouldBeEmpty()
{
    MailCommon::SearchRuleString searchrule;
    QVERIFY(searchrule.isEmpty());
    searchrule = MailCommon::SearchRuleString(QByteArray(), MailCommon::SearchRule::FuncContains, QStringLiteral("foo"));
    QVERIFY(searchrule.isEmpty());
    searchrule = MailCommon::SearchRuleString(QByteArray("<tag>"), MailCommon::SearchRule::FuncContains, QString());
    QVERIFY(searchrule.isEmpty());

    searchrule = MailCommon::SearchRuleString(QByteArray("<tag>"), MailCommon::SearchRule::FuncContains, QStringLiteral("foo"));
    QVERIFY(!searchrule.isEmpty());
}

QTEST_MAIN(SearchRuleStringTest)

#include "moc_searchrulestringtest.cpp"
