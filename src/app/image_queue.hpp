#pragma once

#include <QAbstractListModel>
#include <QString>

#include <optional>
#include <vector>

namespace Upskale
{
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
    // Where a finished image was saved, and the scale it was saved at
    struct Result {
        QString path;
        double scale = 0.0;
    };

    QString path;
    EntryState state = EntryState::Ready;
    // Set only once the image is saved
    std::optional<Result> result;
    // Set only when the image failed
    QString error;
};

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

    // Processing changes, each published for exactly one delegate; every state but
    // Done drops an earlier result, and every state but Failed an earlier error
    void setQueued(int row);
    void setProcessing(int row);
    void setDone(int row, const QueueEntry::Result &result);
    void setFailed(int row, const QString &error);

    // Mark an image a batch stopped before finishing, because it was cancelled or not
    void setStopped(int row, bool cancelled);

Q_SIGNALS:
    void changed();

private:
    void update(int row, EntryState state, std::optional<QueueEntry::Result> result, const QString &error);

    std::vector<QueueEntry> m_entries;
};
}
