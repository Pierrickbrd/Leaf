#pragma once

// What `Api.cpp` and `ApiImport.cpp` read an answer with, and the one place it is said.
//
// The two files were one of nearly two thousand lines, and the half that reads an import is
// the half that changes with it. Splitting them left the reader of a field in two places,
// which is why it lives here and is not copied: a second `Fields` is a second place to forget
// that a JSON `null` is an absent value.

#include "Api.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>

#include <functional>
#include <initializer_list>

namespace ApiRead {

/// Reads fields out of one object and remembers the first it could not read.
///
/// The first, not all of them: a broken answer is broken, and a list of six complaints about
/// the same missing object tells a person nothing the first one did not.
class Fields
{
public:
    explicit Fields(const QJsonObject &from) : m_from(from) {}

    bool broken() const { return !m_trouble.isEmpty(); }
    QString trouble() const { return m_trouble; }

    /// Present and not null. A JSON `null` is the contract's way of saying "not recorded",
    /// so it counts as absent everywhere here.
    bool has(QStringView name) const
    {
        const QJsonValue value = m_from.value(name);
        return !value.isUndefined() && !value.isNull();
    }

    QString text(QStringView name)
    {
        const QJsonValue value = m_from.value(name);
        if (!value.isString())
            return complain(name, QStringLiteral("text"));
        return value.toString();
    }

    int whole(QStringView name)
    {
        const QJsonValue value = m_from.value(name);
        if (!value.isDouble()) {
            complain(name, QStringLiteral("a number"));
            return 0;
        }
        return value.toInt();
    }

    /// A yes or no that has to be there. `maybeBool` would read a missing right as « no », which
    /// for a right is the safe answer and for a flag like `kept` is a different fact: the
    /// contract lists them required so that a server which forgot one is said to have.
    bool flag(QStringView name)
    {
        const QJsonValue value = m_from.value(name);
        if (!value.isBool()) {
            complain(name, QStringLiteral("a boolean"));
            return false;
        }
        return value.toBool();
    }

    /// A count of bytes that has to be there. Apart from `whole` because an `int` stops at
    /// two gigabytes and an edition passes that at forty volumes: `toInt` on a larger number
    /// answers 0, which would report a deletion that took nothing.
    qint64 big(QStringView name)
    {
        const QJsonValue value = m_from.value(name);
        if (!value.isDouble()) {
            complain(name, QStringLiteral("a number"));
            return 0;
        }
        return value.toInteger();
    }

    /// A number that has to be there, and may be a half: an arc bound is 68 or 68.5, and a
    /// volume number is a half as often as not.
    double real(QStringView name)
    {
        const QJsonValue value = m_from.value(name);
        if (!value.isDouble()) {
            complain(name, QStringLiteral("a number"));
            return 0;
        }
        return value.toDouble();
    }

    /// A list that has to be there. `words` takes an absent one for an empty one, which is
    /// right for genres and wrong for the steps of an order: an order with no steps is not a
    /// way through anything.
    QJsonArray array(QStringView name)
    {
        const QJsonValue value = m_from.value(name);
        if (!value.isArray()) {
            complain(name, QStringLiteral("a list"));
            return {};
        }
        return value.toArray();
    }

    QJsonObject object(QStringView name)
    {
        const QJsonValue value = m_from.value(name);
        if (!value.isObject()) {
            complain(name, QStringLiteral("an object"));
            return {};
        }
        return value.toObject();
    }

    std::optional<QString> maybeText(QStringView name) const
    {
        if (!has(name))
            return std::nullopt;
        const QJsonValue value = m_from.value(name);
        return value.isString() ? std::optional<QString>(value.toString()) : std::nullopt;
    }

    std::optional<int> maybeWhole(QStringView name) const
    {
        if (!has(name))
            return std::nullopt;
        const QJsonValue value = m_from.value(name);
        return value.isDouble() ? std::optional<int>(value.toInt()) : std::nullopt;
    }

    std::optional<qint64> maybeBig(QStringView name) const
    {
        if (!has(name))
            return std::nullopt;
        const QJsonValue value = m_from.value(name);
        return value.isDouble() ? std::optional<qint64>(value.toInteger()) : std::nullopt;
    }

    std::optional<double> maybeReal(QStringView name) const
    {
        if (!has(name))
            return std::nullopt;
        const QJsonValue value = m_from.value(name);
        return value.isDouble() ? std::optional<double>(value.toDouble()) : std::nullopt;
    }

    std::optional<bool> maybeBool(QStringView name) const
    {
        if (!has(name))
            return std::nullopt;
        const QJsonValue value = m_from.value(name);
        return value.isBool() ? std::optional<bool>(value.toBool()) : std::nullopt;
    }

    /// An absent list and an empty list are the same thing, so neither is worth a complaint.
    QList<QString> words(QStringView name) const
    {
        QList<QString> all;
        for (const QJsonValue &value : m_from.value(name).toArray())
            if (value.isString())
                all.append(value.toString());
        return all;
    }

    QList<double> reals(QStringView name) const
    {
        QList<double> all;
        for (const QJsonValue &value : m_from.value(name).toArray())
            if (value.isDouble())
                all.append(value.toDouble());
        return all;
    }

private:
    QString complain(QStringView name, const QString &wanted)
    {
        if (m_trouble.isEmpty()) {
            const QJsonValue value = m_from.value(name);
            QString state = QStringLiteral("is not %1").arg(wanted);
            if (value.isUndefined())
                state = QStringLiteral("is missing");
            else if (value.isNull())
                state = QStringLiteral("is null");
            m_trouble = QStringLiteral("%1 %2").arg(name.toString(), state);
        }
        return {};
    }

    /// Held by value, and that is not an oversight. A reference here dangles the moment
    /// somebody writes `Fields one(value.toObject())` — the temporary dies at the end of
    /// the declaration and the fields read as absent, which looks exactly like a server
    /// that left them out. `QJsonObject` is implicitly shared, so the copy is a pointer.
    const QJsonObject m_from;
    QString m_trouble;
};

template <typename T>
Api::Read<T> refused(const QString &what, const QString &trouble)
{
    return {std::nullopt, QStringLiteral("%1: %2").arg(what, trouble)};
}

} // namespace ApiRead
