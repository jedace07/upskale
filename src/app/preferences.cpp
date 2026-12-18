#include "preferences.hpp"

#include "common/macos_sandbox.hpp"
#include "common/protocol.hpp"

#include <QDir>
#include <QStandardPaths>

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>

using namespace Qt::StringLiterals;

namespace Upskale
{
namespace
{
constexpr auto outputKey = "output"_L1;
constexpr auto outputScaleKey = "outputScale"_L1;
constexpr auto tileSizeKey = "tileSize"_L1;
constexpr auto paddingKey = "padding"_L1;

// The tile sizes the interface offers
constexpr std::array tileSizes{32, 64, 128, 256, 512};

// Defaults for a first launch or for a stored value that is out of range
constexpr int defaultTileSize = 128;
constexpr int defaultPadding = 16;

bool validScale(double scale)
{
    return std::isfinite(scale) && minOutputScale <= scale && scale <= maxOutputScale;
}

bool validTileSize(int size)
{
    return std::ranges::contains(tileSizes, size);
}

bool validPadding(int padding)
{
    return 0 <= padding && padding <= maxPadding;
}

// INI-backed stores hand back strings, and every backend can round-trip through text,
// so stored values are converted from that
std::optional<QString> storedText(const QSettings &store, QAnyStringView key)
{
    const QVariant value = store.value(key);
    if (!value.isValid()) {
        return std::nullopt;
    }
    return value.toString().trimmed();
}

int storedInteger(const QSettings &store, QAnyStringView key, int fallback, bool (*valid)(int))
{
    bool ok = false;
    const int value = storedText(store, key).value_or(QString()).toInt(&ok);
    return ok && valid(value) ? value : fallback;
}

double storedNumber(const QSettings &store, QAnyStringView key, double fallback, bool (*valid)(double))
{
    bool ok = false;
    const double value = storedText(store, key).value_or(QString()).toDouble(&ok);
    return ok && valid(value) ? value : fallback;
}

QString loadOutputDirectory(const QSettings &store)
{
    if (usesMacosSandbox()) {
        return QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)).filePath(u"Upscaled"_s);
    }
    const QString pictures = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    return storedText(store, outputKey).value_or(QDir(pictures.isEmpty() ? QDir::homePath() : pictures).filePath(u"Upscaled"_s));
}
}

Preferences::Preferences()
    : m_outputDirectory(loadOutputDirectory(m_store))
    , m_outputScale(storedNumber(m_store, outputScaleKey, maxOutputScale, validScale))
    , m_tileSize(storedInteger(m_store, tileSizeKey, defaultTileSize, validTileSize))
    , m_padding(storedInteger(m_store, paddingKey, defaultPadding, validPadding))
{
}

QString Preferences::outputDirectory() const
{
    return m_outputDirectory;
}

bool Preferences::setOutputDirectory(const QString &directory)
{
    if (directory == m_outputDirectory) {
        return false;
    }
    m_outputDirectory = directory;
    return true;
}

double Preferences::outputScale() const
{
    return m_outputScale;
}

bool Preferences::setOutputScale(double scale)
{
    if (!validScale(scale) || scale == m_outputScale) {
        return false;
    }
    m_outputScale = scale;
    return true;
}

int Preferences::tileSize() const
{
    return m_tileSize;
}

bool Preferences::setTileSize(int size)
{
    if (!validTileSize(size) || size == m_tileSize) {
        return false;
    }
    m_tileSize = size;
    return true;
}

int Preferences::padding() const
{
    return m_padding;
}

bool Preferences::setPadding(int padding)
{
    if (!validPadding(padding) || padding == m_padding) {
        return false;
    }
    m_padding = padding;
    return true;
}

void Preferences::save()
{
    if (!usesMacosSandbox()) {
        m_store.setValue(outputKey, m_outputDirectory);
    }
    m_store.setValue(tileSizeKey, m_tileSize);
    m_store.setValue(paddingKey, m_padding);
    m_store.setValue(outputScaleKey, m_outputScale);
}
}
