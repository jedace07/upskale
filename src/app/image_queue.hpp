#pragma once

#include <QAbstractListModel>
#include <QLatin1StringView>
#include <QString>
#include <QUrl>

#include <optional>
#include <vector>

namespace Upskale
{
// Registered by the UI as the image provider that decodes previewUrl() tokens
inline constexpr QLatin1StringView previewProvider{"preview"};

// Processing state of one image
enum class EntryState {
    Ready,
    Queued,
    Processing,
    Done,
    Failed,
    Cancelled,
    NotCompleted,
};

// The state's name, which QML compares and translates
[[nodiscard]] QString entryStateName(EntryState state);

// Source, output and processing state for one image
struct QueueEntry {
    QString path;
    EntryState state = EntryState::Ready;
    // Empty until the image is saved
    QString output;
    std::optional<double> outputScale;
    QString error;
};

// Encode a local path as an unambiguous image provider URL
[[nodiscard]] QUrl previewUrl(const QString &path);

// Decode a token produced by previewUrl()
[[nodiscard]] QString previewPath(QStringView token);

// The image queue, exposed to Qt Quick as a list model with stable, explicit roles
class ImageQueue : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY changed FINAL)

public:
    // QML reads each entry through these roles, which Qt models keep as plain ints
    // NOLINTNEXTLINE(cppcoreguidelines-use-enum-class)
    enum Role {
        FileNameRole = Qt::UserRole,
        SourceUrlRole,
        OutputUrlRole,
        StateRole,
        ErrorTextRole,
        PreviewUrlRole,
    };
    Q_ENUM(Role)

    using QAbstractListModel::QAbstractListModel;

    [[nodiscard]] int count() const;
    [[nodiscard]] const std::vector<QueueEntry> &entries() const;

    [[nodiscard]] int rowCount(const QModelIndex &parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

    // Add file paths that are not queued yet, keeping the existing order
    void append(const QStringList &paths);

    void remove(int row);
    void clear();

    // Publish a processing change for exactly one delegate
    void updateEntry(int row, EntryState state, const QString &output = {}, std::optional<double> outputScale = std::nullopt, const QString &error = {});

Q_SIGNALS:
    void changed();

private:
    std::vector<QueueEntry> m_entries;
};
}
