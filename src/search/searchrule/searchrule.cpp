/*
  SPDX-FileCopyrightText: 2015-2026 Laurent Montel <montel@kde.org>

  SPDX-License-Identifier: GPL-2.0-or-later
*/
#include "searchrule.h"

#include "filter/filterlog.h"
#include "mailcommon_debug.h"
#include "searchrule/searchruleattachment.h"
#include "searchrule/searchruledate.h"
#include "searchrule/searchruleencryption.h"
#include "searchrule/searchruleinvitation.h"
#include "searchrule/searchrulenumerical.h"
#include "searchrule/searchrulestatus.h"
#include "searchrule/searchrulestring.h"
using MailCommon::FilterLog;

#include <KConfigGroup>
#include <KLocalizedString>

#include <QDataStream>

using namespace MailCommon;

static const char *const funcConfigNames[] = {"contains",
                                              "contains-not",
                                              "equals",
                                              "not-equal",
                                              "regexp",
                                              "not-regexp",
                                              "greater",
                                              "less-or-equal",
                                              "less",
                                              "greater-or-equal",
                                              "is-in-addressbook",
                                              "is-not-in-addressbook",
                                              "is-in-category",
                                              "is-not-in-category",
                                              "has-attachment",
                                              "has-no-attachment",
                                              "start-with",
                                              "not-start-with",
                                              "end-with",
                                              "not-end-with",
                                              "has-invitation",
                                              "has-no-invitation"};

static const int numFuncConfigNames = sizeof funcConfigNames / sizeof *funcConfigNames;

//==================================================
//
// class SearchRule (was: KMFilterRule)
//
//==================================================

using namespace Qt::Literals::StringLiterals;

namespace
{
[[nodiscard]] SearchRule::Function configValueToFunc(const char *str)
{
    if (!str) {
        return SearchRule::FuncNone;
    }

    for (int i = 0; i < numFuncConfigNames; ++i) {
        if (qstricmp(funcConfigNames[i], str) == 0) {
            return static_cast<SearchRule::Function>(i);
        }
    }

    return SearchRule::FuncNone;
}

[[nodiscard]] QString functionToString(SearchRule::Function function)
{
    if (function != SearchRule::FuncNone) {
        return funcConfigNames[int(function)];
    } else {
        return QStringLiteral("invalid");
    }
}

[[nodiscard]] QString conditionToString(SearchRule::Function function)
{
    QString str;
    switch (function) {
    case SearchRule::FuncEquals:
        str = i18n("equal");
        break;
    case SearchRule::FuncNotEqual:
        str = i18n("not equal");
        break;
    case SearchRule::FuncIsGreater:
        str = i18n("is greater");
        break;
    case SearchRule::FuncIsLessOrEqual:
        str = i18n("is less or equal");
        break;
    case SearchRule::FuncIsLess:
        str = i18n("is less");
        break;
    case SearchRule::FuncIsGreaterOrEqual:
        str = i18n("is greater or equal");
        break;
    case SearchRule::FuncIsInAddressbook:
        str = i18n("is in addressbook");
        break;
    case SearchRule::FuncIsNotInAddressbook:
        str = i18n("is not in addressbook");
        break;
    case SearchRule::FuncIsInCategory:
        str = i18n("is in category");
        break;
    case SearchRule::FuncIsNotInCategory:
        str = i18n("is in category");
        break;
    case SearchRule::FuncHasAttachment:
        str = i18n("has an attachment");
        break;
    case SearchRule::FuncHasNoAttachment:
        str = i18n("has not an attachment");
        break;
    case SearchRule::FuncHasInvitation:
        str = i18n("has an invitation");
        break;
    case SearchRule::FuncHasNoInvitation:
        str = i18n("has not an invitation");
        break;
    case SearchRule::FuncStartWith:
        str = i18n("start with");
        break;
    case SearchRule::FuncNotStartWith:
        str = i18n("not start with");
        break;
    case SearchRule::FuncEndWith:
        str = i18n("end with");
        break;
    case SearchRule::FuncNotEndWith:
        str = i18n("not end with");
        break;
    case SearchRule::FuncNone:
        str = i18n("none");
        break;
    case SearchRule::FuncContains:
        str = i18n("contains");
        break;
    case SearchRule::FuncContainsNot:
        str = i18n("not contains");
        break;
    case SearchRule::FuncRegExp:
        str = i18n("has regexp");
        break;
    case SearchRule::FuncNotRegExp:
        str = i18n("not regexp");
        break;
    }
    return str;
}
}
SearchRule::SearchRule(const QByteArray &field, Function func, const QString &contents)
    : mField(field)
    , mFunction(func)
    , mContents(contents)
{
}

SearchRule::SearchRule(const SearchRule &other) = default;

const SearchRule &SearchRule::operator=(const SearchRule &other)
{
    if (this == &other) {
        return *this;
    }

    mField = other.mField;
    mFunction = other.mFunction;
    mContents = other.mContents;

    return *this;
}

SearchRule::Ptr SearchRule::createInstance(const QByteArray &field, Function func, const QString &contents)
{
    SearchRule::Ptr ret;
    if (field == "<status>") {
        ret = SearchRule::Ptr(new SearchRuleStatus(field, func, contents));
    } else if (field == "<age in days>" || field == "<size>") {
        ret = SearchRule::Ptr(new SearchRuleNumerical(field, func, contents));
    } else if (field == "<date>") {
        ret = SearchRule::Ptr(new SearchRuleDate(field, func, contents));
    } else if (field == "<encryption>") {
        ret = SearchRule::Ptr(new SearchRuleEncryption(field, func, contents));
    } else if (field == "<attachment>") {
        ret = SearchRule::Ptr(new SearchRuleAttachment(field, func, contents));
    } else if (field == "<invitation>") {
        ret = SearchRule::Ptr(new SearchRuleInvitation(field, func, contents));
    } else {
        ret = SearchRule::Ptr(new SearchRuleString(field, func, contents));
    }

    return ret;
}

SearchRule::Ptr SearchRule::createInstance(const QByteArray &field, const char *func, const QString &contents)
{
    return createInstance(field, configValueToFunc(func), contents);
}

SearchRule::Ptr SearchRule::createInstance(const SearchRule &other)
{
    return createInstance(other.field(), other.function(), other.contents());
}

SearchRule::Ptr SearchRule::createInstanceFromConfig(const KConfigGroup &config, int aIdx)
{
    const char cIdx = char(int('A') + aIdx);

    static const QString field = QStringLiteral("field");
    static const QString func = QStringLiteral("func");
    static const QString contents = QStringLiteral("contents");

    const QByteArray &field2 = config.readEntry(field + cIdx, QString()).toLatin1();
    Function func2 = configValueToFunc(config.readEntry(func + cIdx, QString()).toLatin1().constData());
    const QString &contents2 = config.readEntry(contents + cIdx, QString());

    if (field2 == "<To or Cc>") { // backwards compat
        return SearchRule::createInstance("<recipients>", func2, contents2);
    } else {
        return SearchRule::createInstance(field2, func2, contents2);
    }
}

SearchRule::Ptr SearchRule::createInstance(QDataStream &s)
{
    QByteArray field;
    s >> field;
    QString function;
    s >> function;
    Function func = configValueToFunc(function.toUtf8().constData());
    QString contents;
    s >> contents;
    return createInstance(field, func, contents);
}

SearchRule::~SearchRule() = default;

void SearchRule::writeConfig(KConfigGroup &config, int aIdx) const
{
    const char cIdx = char('A' + aIdx);
    static const QString field = QStringLiteral("field");
    static const QString func = QStringLiteral("func");
    static const QString contents = QStringLiteral("contents");

    config.writeEntry(field + cIdx, /*QString*/ (mField));
    config.writeEntry(func + cIdx, functionToString(mFunction));
    config.writeEntry(contents + cIdx, mContents);
}

void SearchRule::generateSieveScript(QStringList &requireModules, QString &code)
{
    QString contentStr = mContents;
    if (mField == "<size>") {
        QString comparison;
        int offset = 0;
        switch (mFunction) {
        case FuncEquals:
            comparison = u'"' + i18n("size equals not supported") + u'"';
            break;
        case FuncNotEqual:
            comparison = u'"' + i18n("size not equals not supported") + u'"';
            break;
        case FuncIsGreater:
            comparison = QStringLiteral(":over");
            break;
        case FuncIsLessOrEqual:
            comparison = QStringLiteral(":under");
            offset = 1;
            break;
        case FuncIsLess:
            comparison = QStringLiteral(":under");
            break;
        case FuncIsGreaterOrEqual:
            comparison = QStringLiteral(":over");
            offset = -1;
            break;
        case FuncIsInAddressbook:
        case FuncIsNotInAddressbook:
        case FuncIsInCategory:
        case FuncIsNotInCategory:
        case FuncHasAttachment:
        case FuncHasNoAttachment:
        case FuncHasInvitation:
        case FuncHasNoInvitation:
        case FuncStartWith:
        case FuncNotStartWith:
        case FuncEndWith:
        case FuncNotEndWith:
        case FuncNone:
        case FuncContains:
        case FuncContainsNot:
        case FuncRegExp:
        case FuncNotRegExp:
            code += u'"' + i18n("\"%1\" is not supported with condition \"%2\"", QLatin1StringView(mField), conditionToString(mFunction)) + u'"';
            return;
        }
        code += QStringLiteral("size %1 %2K").arg(comparison, QString::number(mContents.toInt() + offset));
    } else if (mField == "<status>") {
        // TODO ?
        code += u'"' + i18n("<status> not implemented/supported") + u'"';
    } else if (mField == "<any header>") {
        // TODO ?
        code += u'"' + i18n("<any header> not implemented/supported") + u'"';
    } else if (mField == "contents") {
        // TODO ?
        code += u'"' + i18n("<contents> not implemented/supported") + u'"';
    } else if (mField == "<age in days>") {
        // TODO ?
        code += u'"' + i18n("<age in days> not implemented/supported") + u'"';
    } else if (mField == "<date>") {
        // TODO ?
        code += u'"' + i18n("<date> not implemented/supported") + u'"';
    } else if (mField == "<recipients>") {
        // TODO ?
        code += u'"' + i18n("<recipients> not implemented/supported") + u'"';
    } else if (mField == "<tag>") {
        code += u'"' + i18n("<Tag> is not supported") + u'"';
    } else if (mField == "<message>") {
        // TODO ?
        code += i18n("<message> not implemented/supported");
    } else if (mField == "<body>") {
        if (!requireModules.contains(QLatin1StringView("body"))) {
            requireModules << QStringLiteral("body");
        }
        QString comparison;
        bool negative = false;
        switch (mFunction) {
        case FuncNone:
            break;
        case FuncContains:
            comparison = QStringLiteral(":contains");
            break;
        case FuncContainsNot:
            negative = true;
            comparison = QStringLiteral(":contains");
            break;
        case FuncEquals:
            comparison = QStringLiteral(":is");
            break;
        case FuncNotEqual:
            comparison = QStringLiteral(":is");
            negative = true;
            break;
        case FuncRegExp:
            comparison = QStringLiteral(":regex");
            if (!requireModules.contains(QLatin1StringView("regex"))) {
                requireModules << QStringLiteral("regex");
            }
            break;
        case FuncNotRegExp:
            if (!requireModules.contains(QLatin1StringView("regex"))) {
                requireModules << QStringLiteral("regex");
            }
            comparison = QStringLiteral(":regex");
            negative = true;
            break;
        case FuncStartWith:
            comparison = QStringLiteral(":regex");
            if (!requireModules.contains(QLatin1StringView("regex"))) {
                requireModules << QStringLiteral("regex");
            }
            contentStr = u'^' + contentStr;
            break;
        case FuncNotStartWith:
            comparison = QStringLiteral(":regex");
            if (!requireModules.contains(QLatin1StringView("regex"))) {
                requireModules << QStringLiteral("regex");
            }
            comparison = QStringLiteral(":regex");
            contentStr = u'^' + contentStr;
            negative = true;
            break;
        case FuncEndWith:
            comparison = QStringLiteral(":regex");
            if (!requireModules.contains(QLatin1StringView("regex"))) {
                requireModules << QStringLiteral("regex");
            }
            comparison = QStringLiteral(":regex");
            contentStr = contentStr + u'$';
            break;
        case FuncNotEndWith:
            comparison = QStringLiteral(":regex");
            if (!requireModules.contains(QLatin1StringView("regex"))) {
                requireModules << QStringLiteral("regex");
            }
            comparison = QStringLiteral(":regex");
            contentStr = contentStr + u'$';
            negative = true;
            break;
        case FuncIsGreater:
        case FuncIsLessOrEqual:
        case FuncIsLess:
        case FuncIsGreaterOrEqual:
        case FuncIsInAddressbook:
        case FuncIsNotInAddressbook:
        case FuncIsInCategory:
        case FuncIsNotInCategory:
        case FuncHasAttachment:
        case FuncHasNoAttachment:
        case FuncHasInvitation:
        case FuncHasNoInvitation:
            code += u'"' + i18n("\"%1\" is not supported with condition \"%2\"", QLatin1StringView(mField), conditionToString(mFunction)) + u'"';
            return;
        }
        code += (negative ? QStringLiteral("not ") : QString()) + QStringLiteral("body :text %1 \"%2\"").arg(comparison, contentStr);
    } else {
        QString comparison;
        bool negative = false;
        switch (mFunction) {
        case FuncNone:
            break;
        case FuncContains:
            comparison = QStringLiteral(":contains");
            break;
        case FuncContainsNot:
            negative = true;
            comparison = QStringLiteral(":contains");
            break;
        case FuncEquals:
            comparison = QStringLiteral(":is");
            break;
        case FuncNotEqual:
            comparison = QStringLiteral(":is");
            negative = true;
            break;
        case FuncRegExp:
            comparison = QStringLiteral(":regex");
            if (!requireModules.contains(QLatin1StringView("regex"))) {
                requireModules << QStringLiteral("regex");
            }
            break;
        case FuncNotRegExp:
            if (!requireModules.contains(QLatin1StringView("regex"))) {
                requireModules << QStringLiteral("regex");
            }
            comparison = QStringLiteral(":regex");
            negative = true;
            break;
        case FuncStartWith:
            comparison = QStringLiteral(":regex");
            if (!requireModules.contains(QLatin1StringView("regex"))) {
                requireModules << QStringLiteral("regex");
            }
            contentStr = u'^' + contentStr;
            break;
        case FuncNotStartWith:
            comparison = QStringLiteral(":regex");
            if (!requireModules.contains(QLatin1StringView("regex"))) {
                requireModules << QStringLiteral("regex");
            }
            comparison = QStringLiteral(":regex");
            contentStr = u'^' + contentStr;
            negative = true;
            break;
        case FuncEndWith:
            comparison = QStringLiteral(":regex");
            if (!requireModules.contains(QLatin1StringView("regex"))) {
                requireModules << QStringLiteral("regex");
            }
            comparison = QStringLiteral(":regex");
            contentStr = contentStr + u'$';
            break;
        case FuncNotEndWith:
            comparison = QStringLiteral(":regex");
            if (!requireModules.contains(QLatin1StringView("regex"))) {
                requireModules << QStringLiteral("regex");
            }
            comparison = QStringLiteral(":regex");
            contentStr = contentStr + u'$';
            negative = true;
            break;

        case FuncIsGreater:
        case FuncIsLessOrEqual:
        case FuncIsLess:
        case FuncIsGreaterOrEqual:
        case FuncIsInAddressbook:
        case FuncIsNotInAddressbook:
        case FuncIsInCategory:
        case FuncIsNotInCategory:
        case FuncHasInvitation:
        case FuncHasNoInvitation:
        case FuncHasAttachment:
        case FuncHasNoAttachment:
            code += u'"' + i18n("\"%1\" is not supported with condition \"%2\"", QLatin1StringView(mField), conditionToString(mFunction)) + u'"';
            return;
        }
        code += (negative ? QStringLiteral("not ") : QString())
            + QStringLiteral("header %1 \"%2\" \"%3\"").arg(comparison).arg(QLatin1StringView(mField)).arg(contentStr);
    }
}

void SearchRule::setFunction(Function function)
{
    mFunction = function;
}

SearchRule::Function SearchRule::function() const
{
    return mFunction;
}

void SearchRule::setField(const QByteArray &field)
{
    mField = field;
}

QByteArray SearchRule::field() const
{
    return mField;
}

void SearchRule::setContents(const QString &contents)
{
    mContents = contents;
}

QString SearchRule::contents() const
{
    return mContents;
}

const QString SearchRule::asString() const
{
    QString result = QLatin1StringView("\"") + QString::fromLatin1(mField) + QLatin1StringView("\" <");
    result += functionToString(mFunction);
    result += QLatin1StringView("> \"") + mContents + QLatin1StringView("\"");

    return result;
}

Akonadi::SearchTerm::Condition SearchRule::akonadiComparator() const
{
    switch (function()) {
    case SearchRule::FuncContains:
    case SearchRule::FuncContainsNot:
        return Akonadi::SearchTerm::CondContains;

    case SearchRule::FuncEquals:
    case SearchRule::FuncNotEqual:
        return Akonadi::SearchTerm::CondEqual;

    case SearchRule::FuncIsGreater:
        return Akonadi::SearchTerm::CondGreaterThan;

    case SearchRule::FuncIsGreaterOrEqual:
        return Akonadi::SearchTerm::CondGreaterOrEqual;

    case SearchRule::FuncIsLess:
        return Akonadi::SearchTerm::CondLessThan;

    case SearchRule::FuncIsLessOrEqual:
        return Akonadi::SearchTerm::CondLessOrEqual;

    case SearchRule::FuncRegExp:
    case SearchRule::FuncNotRegExp:
        // TODO is this sufficient?
        return Akonadi::SearchTerm::CondContains;

    case SearchRule::FuncStartWith:
    case SearchRule::FuncNotStartWith:
    case SearchRule::FuncEndWith:
    case SearchRule::FuncNotEndWith:
        // TODO is this sufficient?
        return Akonadi::SearchTerm::CondContains;
    default:
        qCDebug(MAILCOMMON_LOG) << "Unhandled function type: " << function();
    }

    return Akonadi::SearchTerm::CondEqual;
}

bool SearchRule::isNegated() const
{
    bool negate = false;
    switch (function()) {
    case SearchRule::FuncContainsNot:
    case SearchRule::FuncNotEqual:
    case SearchRule::FuncNotRegExp:
    case SearchRule::FuncHasNoAttachment:
    case SearchRule::FuncHasNoInvitation:
    case SearchRule::FuncIsNotInCategory:
    case SearchRule::FuncIsNotInAddressbook:
    case SearchRule::FuncNotStartWith:
    case SearchRule::FuncNotEndWith:
        negate = true;
    default:
        break;
    }
    return negate;
}

void SearchRule::maybeLogMatchResult(bool result) const
{
    if (FilterLog::instance()->isLogging()) {
        // TODO change with locale?
        QString msg = QStringLiteral("<font color=#%1 = </font>%2 ( <i>%3</i> )")
                          .arg((result ? QStringLiteral("00FF00>1") : QStringLiteral("FF0000>0")), FilterLog::recode(asString()), contents());
        FilterLog::instance()->add(msg, FilterLog::RuleResult);
    }
}

QDataStream &SearchRule::operator>>(QDataStream &s) const
{
    s << mField << functionToString(mFunction) << mContents;
    return s;
}
