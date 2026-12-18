#include "image_queue.hpp"

#include "preview.hpp"

#include <QFileInfo>
#include <QSet>
#include <QUrl>

using namespace Qt::StringLiterals;

namespace Upskale
{
QString entryStateName(EntryState state)
{
    switch (state) {
    case EntryState::Ready:
        return u"Ready"_s;
    case EntryState::Queued:
        return u"Queued"_s;
    case EntryState::Processing:
        return u"Processing"_s;
    case EntryState::Done:
        return u"Done"_s;
    case EntryState::Failed:
        return u"Failed"_s;
    case EntryState::Cancelled:
        return u"Cancelled"_s;
    case EntryState::NotCompleted:
        return u"Not completed"_s;
    }
    Q_UNREACHABLE_RETURN(QString());
}

int ImageQueue::count() const
{
    return static_cast<int>(m_entries.size());
}

const std::vector<QueueEntry> &ImageQueue::entries() const
{
    return m_entries;
}

int ImageQueue::rowCount(const QModelIndex &parent) const
{
    // A flat list, so only the invisible root has rows
    return parent.isValid() ? 0 : count();
}

QVariant ImageQueue::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid)) {
        return {};
    }

    const QueueEntry &entry = m_entries.at(static_cast<std::size_t>(index.row()));
    switch (role) {
    case FileNameRole:
        return QFileInfo(entry.path).fileName();
    case SourceUrlRole:
        return QUrl::fromLocalFile(entry.path);
    case OutputUrlRole:
        return entry.result ? QUrl::fromLocalFile(entry.result->path) : QUrl();
    case StateRole:
        return entryStateName(entry.state);
    case ErrorTextRole:
        return entry.error;
    case PreviewUrlRole:
        return previewUrl(entry.path);
    default:
        return {};
    }
}

QHash<int, QByteArray> ImageQueue::roleNames() const
{
    return {
        {FileNameRole, "fileName"_ba},
        {SourceUrlRole, "sourceUrl"_ba},
        {OutputUrlRole, "outputUrl"_ba},
        {StateRole, "state"_ba},
        {ErrorTextRole, "errorText"_ba},
        {PreviewUrlRole, "previewUrl"_ba},
    };
}

void ImageQueue::append(const QStringList &paths)
{
    QSet<QString> queued;
    for (const QueueEntry &entry : m_entries) {
        queued.insert(entry.path);
    }

    QStringList additions;
    for (const QString &path : paths) {
        if (!queued.contains(path)) {
            additions.append(path);
            queued.insert(path);
        }
    }
    if (additions.isEmpty()) {
        return;
    }

    const int first = count();
    beginInsertRows({}, first, first + static_cast<int>(additions.size()) - 1);
    for (const QString &path : std::as_const(additions)) {
        m_entries.push_back(QueueEntry{.path = path, .state = EntryState::Ready, .result = std::nullopt, .error = {}});
    }
    endInsertRows();
    Q_EMIT changed();
}

void ImageQueue::remove(int row)
{
    beginRemoveRows({}, row, row);
    m_entries.erase(m_entries.begin() + row);
    endRemoveRows();
    Q_EMIT changed();
}

void ImageQueue::clear()
{
    beginResetModel();
    m_entries.clear();
    endResetModel();
    Q_EMIT changed();
}

void ImageQueue::setQueued(int row)
{
    update(row, EntryState::Queued, std::nullopt, {});
}

void ImageQueue::setProcessing(int row)
{
    update(row, EntryState::Processing, std::nullopt, {});
}

void ImageQueue::setDone(int row, const QueueEntry::Result &result)
{
    update(row, EntryState::Done, result, {});
}

void ImageQueue::setFailed(int row, const QString &error)
{
    update(row, EntryState::Failed, std::nullopt, error);
}

void ImageQueue::setStopped(int row, bool cancelled)
{
    update(row, cancelled ? EntryState::Cancelled : EntryState::NotCompleted, std::nullopt, {});
}

void ImageQueue::update(int row, EntryState state, std::optional<QueueEntry::Result> result, const QString &error)
{
    QueueEntry &entry = m_entries.at(static_cast<std::size_t>(row));
    entry.state = state;
    entry.result = std::move(result);
    entry.error = error;

    const QModelIndex changedIndex = index(row);
    Q_EMIT dataChanged(changedIndex, changedIndex);
}
}
