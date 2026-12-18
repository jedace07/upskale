#include "image_queue.hpp"

#include <QByteArray>
#include <QFileInfo>
#include <QSet>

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

QUrl previewUrl(const QString &path)
{
    if (path.isEmpty()) {
        return {};
    }

    // Base64 keeps slashes, spaces and non-ASCII names intact inside the URL
    const QByteArray token = path.toUtf8().toBase64(QByteArray::Base64UrlEncoding);
    return QUrl(u"image://"_s + previewProvider + u'/' + QString::fromLatin1(token));
}

QString previewPath(QStringView token)
{
    return QString::fromUtf8(QByteArray::fromBase64(token.toLatin1(), QByteArray::Base64UrlEncoding));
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
        return entry.output.isEmpty() ? QUrl() : QUrl::fromLocalFile(entry.output);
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
        m_entries.push_back(QueueEntry{.path = path, .state = EntryState::Ready, .output = {}, .outputScale = std::nullopt, .error = {}});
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

void ImageQueue::updateEntry(int row, EntryState state, const QString &output, std::optional<double> outputScale, const QString &error)
{
    QueueEntry &entry = m_entries.at(static_cast<std::size_t>(row));
    entry.state = state;
    entry.output = output;
    entry.outputScale = outputScale;
    entry.error = error;

    const QModelIndex changedIndex = index(row);
    Q_EMIT dataChanged(changedIndex, changedIndex);
}
}
