#include "settings.hpp"

#include <cmath>
#include <optional>

namespace Upskale
{
namespace
{
// Every backend can round-trip through text, so values are converted from that
std::optional<QString> storedText(const QSettings &store, QAnyStringView key)
{
    const QVariant value = store.value(key);
    if (!value.isValid()) {
        return std::nullopt;
    }
    return value.toString().trimmed();
}
}

int Settings::integer(QAnyStringView key, int fallback) const
{
    const auto stored = storedText(m_store, key);
    if (!stored) {
        return fallback;
    }
    bool ok = false;
    const int value = stored->toInt(&ok);
    return ok ? value : fallback;
}

double Settings::number(QAnyStringView key, double fallback) const
{
    const auto stored = storedText(m_store, key);
    if (!stored) {
        return fallback;
    }
    bool ok = false;
    const double value = stored->toDouble(&ok);
    return ok && std::isfinite(value) ? value : fallback;
}

QString Settings::text(QAnyStringView key, const QString &fallback) const
{
    return storedText(m_store, key).value_or(fallback);
}

void Settings::setValue(QAnyStringView key, const QVariant &value)
{
    m_store.setValue(key, value);
}
}
