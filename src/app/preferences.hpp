#pragma once

#include <QSettings>
#include <QString>

namespace Upskale
{
// The persisted preferences, which never trust stored values: a missing, malformed or
// out-of-range value falls back to its default. Setters ignore invalid values and
// return whether the preference changed
class Preferences
{
public:
    // Load from the store the organization and application names point at
    Preferences();

    // The output folder as typed, or the fixed folder inside the macOS App Sandbox
    [[nodiscard]] QString outputDirectory() const;
    bool setOutputDirectory(const QString &directory);

    [[nodiscard]] double outputScale() const;
    bool setOutputScale(double scale);

    [[nodiscard]] int tileSize() const;
    bool setTileSize(int size);

    [[nodiscard]] int padding() const;
    bool setPadding(int padding);

    // Write every preference back, except a sandboxed output folder, which is fixed
    void save();

private:
    QSettings m_store;
    QString m_outputDirectory;
    double m_outputScale;
    int m_tileSize;
    int m_padding;
};
}
