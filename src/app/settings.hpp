#pragma once

#include <QSettings>
#include <QString>

namespace Upskale
{
// Typed access to persisted preferences that never trusts stored values. INI-backed
// stores hand back strings, so a missing or malformed value falls back to the default
class Settings
{
public:
    // The store the organization and application names point at, which the Python
    // app used too
    Settings() = default;

    [[nodiscard]] int integer(QAnyStringView key, int fallback) const;
    [[nodiscard]] double number(QAnyStringView key, double fallback) const;
    [[nodiscard]] QString text(QAnyStringView key, const QString &fallback) const;

    void setValue(QAnyStringView key, const QVariant &value);

private:
    QSettings m_store;
};
}
