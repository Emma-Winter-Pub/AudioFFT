#include "WindowGalleryModel.h"
#include "WindowGalleryUtils.h"
#include "GalleryColumnManager.h"
#include "BPBS_Processor.h"
#include "AudioExtensionList.h"
#include "TextEncodingHelper.h"
#include <QDir>
#include <QFileInfo>
#include <QDateTime>
#include <QtConcurrent>
#include <QPointer>
#include <algorithm>
#include <cmath>
#include <QThreadPool>
extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/dict.h>
}
namespace {
    QString normalizePath(const QString& raw) {
        if (raw.isEmpty()) return QString();
        QString p = QDir::cleanPath(raw);
        p.replace('\\', '/');
        return p;
    }
    QString formatDurationStr(double total_seconds) {
        long long totalSec = static_cast<long long>(total_seconds);
        int hours = totalSec / 3600;
        int minutes = (totalSec % 3600) / 60;
        int seconds = totalSec % 60;
        if (hours > 0) {
            return QString("%1:%2:%3").arg(hours, 2, 10, QChar('0')).arg(minutes, 2, 10, QChar('0')).arg(seconds, 2, 10, QChar('0'));
        } else {
            return QString("%1:%2").arg(minutes, 2, 10, QChar('0')).arg(seconds, 2, 10, QChar('0'));
        }
    }
    struct AVFormatContextDeleter {
        void operator()(AVFormatContext* ctx) const { if (ctx) avformat_close_input(&ctx); }
    };
    using AVFormatContextPtr = std::unique_ptr<AVFormatContext, AVFormatContextDeleter>;
    GalleryItemData probeAudioFile(const QString& path) {
        GalleryItemData meta;
        meta.absolutePath = path;
        meta.isMetadataProbed = true;
        AVFormatContext* ctxRaw = nullptr;
        if (avformat_open_input(&ctxRaw, path.toUtf8().constData(), nullptr, nullptr) != 0) {
            return meta;
        }
        AVFormatContextPtr formatCtx(ctxRaw);
        if (avformat_find_stream_info(formatCtx.get(), nullptr) < 0) {
            return meta;
        }
        int audioStreamIdx = av_find_best_stream(formatCtx.get(), AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0);
        if (audioStreamIdx >= 0) {
            AVStream* stream = formatCtx->streams[audioStreamIdx];
            const AVCodec* codec = avcodec_find_decoder(stream->codecpar->codec_id);
            if (codec) {
                meta.codecName = QString(codec->name).toUpper();
            }
            meta.sampleRate = stream->codecpar->sample_rate;
            if (meta.sampleRate > 0) {
                meta.formattedSampleRate = QString("%1 kHz").arg(meta.sampleRate / 1000.0, 0, 'f', 1);
            }
            meta.channels = stream->codecpar->ch_layout.nb_channels;
            int bits = stream->codecpar->bits_per_raw_sample;
            if (bits <= 0) bits = av_get_bytes_per_sample(static_cast<AVSampleFormat>(stream->codecpar->format)) * 8;
            if (bits <= 0) bits = 16;
            meta.bitDepth = bits;
            double durationSec = 0.0;
            if (formatCtx->duration != AV_NOPTS_VALUE) {
                durationSec = static_cast<double>(formatCtx->duration) / AV_TIME_BASE;
            } else if (stream->duration != AV_NOPTS_VALUE) {
                durationSec = stream->duration * av_q2d(stream->time_base);
            }
            meta.durationSec = durationSec;
            if (durationSec > 0.0) {
                meta.formattedDuration = formatDurationStr(durationSec);
            }
            meta.bitrate = formatCtx->bit_rate;
            if (meta.bitrate > 0) {
                meta.formattedBitrate = QString("%1 kbps").arg(meta.bitrate / 1000);
            }
        }
        auto readTag = [&](const char* key, QString& outStr) {
            AVDictionaryEntry* tag = av_dict_get(formatCtx->metadata, key, nullptr, 0);
            if (tag && strlen(tag->value) > 0) {
                outStr = TextEncodingHelper::decode(QByteArray(tag->value));
            }
        };
        readTag("title", meta.title);
        readTag("artist", meta.artist);
        readTag("album", meta.album);
        AVDictionaryEntry* tagTrack = av_dict_get(formatCtx->metadata, "track", nullptr, 0);
        if (!tagTrack) tagTrack = av_dict_get(formatCtx->metadata, "tracknumber", nullptr, 0);
        if (tagTrack && strlen(tagTrack->value) > 0) {
            QString trk = TextEncodingHelper::decode(QByteArray(tagTrack->value));
            if (trk.contains('/')) {
                meta.track = trk.split('/').value(0).trimmed();
            } else {
                meta.track = trk;
            }
        }
        return meta;
    }
}
WindowGalleryModel::WindowGalleryModel(QObject *parent)
    : QAbstractTableModel(parent)
    , m_backend(WindowGalleryUtils::createBackend())
{
    m_collator.setNumericMode(true);
    m_collator.setCaseSensitivity(Qt::CaseInsensitive);
    m_sortChain.append({ static_cast<int>(GalleryColumnType::Name), Qt::AscendingOrder });
}
int WindowGalleryModel::rowCount(const QModelIndex &parent) const {
    if (parent.isValid()) return 0;
    return m_items.size();
}
int WindowGalleryModel::columnCount(const QModelIndex &parent) const {
    if (parent.isValid()) return 0;
    return static_cast<int>(GalleryColumnType::ColumnCount);
}
QVariant WindowGalleryModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_items.size()) {
        return QVariant();
    }
    const GalleryItemData& item = m_items.at(index.row());
    int col = index.column();
    GalleryColumnType colType = static_cast<GalleryColumnType>(col);
    switch (role) {
        case Qt::DisplayRole: {
            return GalleryColumnManager::instance().getDisplayText(colType, item);
        }
        case Qt::TextAlignmentRole: {
            return GalleryColumnManager::instance().getAlignment(colType);
        }
        case Qt::DecorationRole: {
            if (col == static_cast<int>(GalleryColumnType::Name)) {
                return item.icon;
            }
            break;
        }
        case Qt::ToolTipRole: {
            return item.absolutePath;
        }
        case Qt::UserRole: {
            return QVariant::fromValue(item);
        }
        case Qt::UserRole + 1: {
            return QVariant::fromValue(item.category);
        }
        case Qt::UserRole + 2: {
            return item.absolutePath;
        }
        default:
            break;
    }
    return QVariant();
}
QVariant WindowGalleryModel::headerData(int section, Qt::Orientation orientation, int role) const {
    if (orientation == Qt::Horizontal && role == Qt::DisplayRole) {
        return GalleryColumnManager::instance().getHeaderText(static_cast<GalleryColumnType>(section));
    }
    return QAbstractTableModel::headerData(section, orientation, role);
}
Qt::ItemFlags WindowGalleryModel::flags(const QModelIndex &index) const {
    if (!index.isValid()) return Qt::NoItemFlags;
    return Qt::ItemIsEnabled | Qt::ItemIsSelectable;
}
void WindowGalleryModel::loadDirectory(const QString& dirPath) {
    QString clean = normalizePath(dirPath);
    if (clean.isEmpty() || !QDir(clean).exists()) {
        beginResetModel();
        m_currentDir.clear();
        m_items.clear();
        endResetModel();
        emit directoryLoaded(m_currentDir, 0);
        return;
    }
    m_currentDir = clean;
    scanDirectoryInternal();
}
void WindowGalleryModel::refresh() {
    if (!m_currentDir.isEmpty()) {
        scanDirectoryInternal();
    }
}
void WindowGalleryModel::scanDirectoryInternal() {
    int currentGen = ++m_scanGeneration;
    beginResetModel();
    m_items.clear();
    QDir dir(m_currentDir);
    if (!dir.exists()) {
        endResetModel();
        emit directoryLoaded(m_currentDir, 0);
        return;
    }
    QStringList audioExts = AudioExtensionList::getDefaultExtensions();
    QFileInfoList entries = dir.entryInfoList(
        QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden,
        QDir::DirsFirst | QDir::Name | QDir::IgnoreCase
    );
    m_items.reserve(entries.size());
    for (const QFileInfo& fi : entries) {
        QString name = fi.fileName();
        if (name.startsWith('$') || name.compare("System Volume Information", Qt::CaseInsensitive) == 0) {
            continue;
        }
        bool isDir = fi.isDir();
        QString ext = fi.suffix().toLower();
        bool isAudio = (!isDir && audioExts.contains(ext, Qt::CaseInsensitive));
        GalleryItemData item;
        item.fileName = name;
        item.absolutePath = normalizePath(fi.absoluteFilePath());
        item.folderPath = normalizePath(fi.absolutePath());
        item.fileExtension = ext;
        item.isDirectory = isDir;
        item.isAudio = isAudio;
        item.isMetadataProbed = false;
        item.metadataPriority = static_cast<int>(MetadataPriority::Unprobed);
        if (isDir) {
            item.category = GalleryItemCategory::Folder;
            item.sizeBytes = 0;
            item.formattedSize = "";
        } else {
            item.sizeBytes = fi.size();
            item.formattedSize = "";
            if (isAudio) {
                item.category = GalleryItemCategory::AudioFile;
                if (m_processor) {
                    BPBS_AudioMetadata cachedMeta;
                    MetadataPriority priority = MetadataPriority::Unprobed;
                    if (m_processor->metaCache().query(item.absolutePath, item.sizeBytes, cachedMeta, priority)) {
                        if (priority == MetadataPriority::InvalidAudio) {
                            item.isAudio = false;
                            item.category = GalleryItemCategory::OtherFile;
                        } else {
                            item.isMetadataProbed = true;
                            item.metadataPriority = static_cast<int>(priority);
                            item.codecName = cachedMeta.codecName;
                            item.sampleRate = cachedMeta.sampleRateHz;
                            if (cachedMeta.sampleRateHz > 0) {
                                item.formattedSampleRate = QString("%1 kHz").arg(cachedMeta.sampleRateHz / 1000.0, 0, 'f', 1);
                            }
                            if (cachedMeta.defaultTrackIndex >= 0 && cachedMeta.defaultTrackIndex < cachedMeta.tracks.size()) {
                                item.channels = cachedMeta.tracks[cachedMeta.defaultTrackIndex].channels;
                            } else if (!cachedMeta.tracks.isEmpty()) {
                                item.channels = cachedMeta.tracks.first().channels;
                            }
                            item.bitDepth = cachedMeta.sourceBitDepth;
                            double exactDur = (cachedMeta.preciseDurationSeconds > 0.0) ? cachedMeta.preciseDurationSeconds : cachedMeta.durationSeconds;
                            item.durationSec = exactDur;
                            if (exactDur > 0.0) {
                                item.formattedDuration = formatDurationStr(exactDur);
                            }
                            double exactBr = (cachedMeta.preciseBitrateBps > 0.0) ? cachedMeta.preciseBitrateBps : static_cast<double>(cachedMeta.bitrateBps);
                            item.bitrate = exactBr;
                            if (exactBr > 0.0) {
                                item.formattedBitrate = QString("%1 kbps").arg(exactBr / 1000.0, 0, 'f', 1);
                            }
                            item.title = cachedMeta.title;
                            item.artist = cachedMeta.artist;
                            item.album = cachedMeta.album;
                            item.track = cachedMeta.track;
                        }
                    }
                }
            } else {
                item.category = GalleryItemCategory::OtherFile;
            }
        }
        QDateTime dtMod = fi.lastModified();
        if (dtMod.isValid() && !dtMod.isNull()) {
            qint64 msecs = dtMod.toMSecsSinceEpoch();
            if (msecs > 0) {
                item.lastModifiedMsecs = msecs;
                item.isDateValid = true;
                item.formattedDate = dtMod.toString("yyyy/MM/dd HH:mm");
            }
        }
        if (!item.isDateValid) item.formattedDate = "--";
        QDateTime dtCreate = fi.birthTime();
        if (dtCreate.isValid() && !dtCreate.isNull()) {
            qint64 msecs = dtCreate.toMSecsSinceEpoch();
            if (msecs > 0) {
                item.createdMsecs = msecs;
                item.isCreatedDateValid = true;
                item.formattedCreatedDate = dtCreate.toString("yyyy/MM/dd HH:mm");
            }
        }
        if (!item.isCreatedDateValid) item.formattedCreatedDate = "--";
        if (m_backend) {
            item.typeDescription = m_backend->queryFileTypeDescription(item.absolutePath, isDir);
            item.icon = m_backend->queryFileIcon(item.absolutePath, isDir);
        }
        if (isAudio) {
            BPBS_AssetPtr asset;
            if (m_p1Provider) {
                asset = m_p1Provider(item.absolutePath);
            }
            if ((!asset || asset->l1_icon.isNull()) && m_cache) {
                asset = m_cache->find(item.absolutePath);
            }
                if (asset && !asset->l1_icon.isNull()) {
                    QIcon multiResIcon;
                    if (!asset->l1_icon.isNull()) multiResIcon.addPixmap(QPixmap::fromImage(asset->l1_icon));
                    if (!asset->l2_icon.isNull()) multiResIcon.addPixmap(QPixmap::fromImage(asset->l2_icon));
                    if (!asset->l3_icon.isNull()) multiResIcon.addPixmap(QPixmap::fromImage(asset->l3_icon));
                    if (!asset->l4_icon.isNull()) multiResIcon.addPixmap(QPixmap::fromImage(asset->l4_icon));
                    if (!asset->l5_icon.isNull()) multiResIcon.addPixmap(QPixmap::fromImage(asset->l5_icon));
                    if (!multiResIcon.isNull()) {
                        item.icon = multiResIcon;
                    }
                    if (asset->metadata.preciseDurationSeconds > 0.0) {
                        item.durationSec = asset->metadata.preciseDurationSeconds;
                        item.formattedDuration = formatDurationStr(item.durationSec);
                    }
                    if (asset->metadata.preciseBitrateBps > 0.0) {
                        item.bitrate = asset->metadata.preciseBitrateBps;
                        item.formattedBitrate = QString("%1 kbps").arg(item.bitrate / 1000.0, 0, 'f', 1);
                    }
                }
        }
        m_items.append(item);
    }
    sortInternal();
    endResetModel();
    emit directoryLoaded(m_currentDir, m_items.size());
    if (m_processor) {
        QList<BPBS_DemandItem> allDemandItems;
        allDemandItems.reserve(m_items.size());
        for (const auto& itm : m_items) {
            BPBS_DemandItem d;
            d.filePath = itm.absolutePath;
            d.fileSize = itm.isAudio ? itm.sizeBytes : 0;
            d.durationMs = static_cast<qint64>(itm.durationSec * 1000.0);
            allDemandItems.append(d);
        }
        m_processor->setFolderFileList(m_currentDir, allDemandItems);
    }
}
void WindowGalleryModel::applyProbedMetadata(const QString& absolutePath, const BPBS_AudioMetadata& metaData) {
    int row = m_pathToRow.value(absolutePath, -1);
    if (row >= 0 && row < m_items.size()) {
        m_items[row].isMetadataProbed = true;
        m_items[row].codecName = metaData.codecName;
        m_items[row].sampleRate = metaData.sampleRateHz;
        if (metaData.sampleRateHz > 0) {
            m_items[row].formattedSampleRate = QString("%1 kHz").arg(metaData.sampleRateHz / 1000.0, 0, 'f', 1);
        } else {
            m_items[row].formattedSampleRate = QString();
        }
        if (metaData.defaultTrackIndex >= 0 && metaData.defaultTrackIndex < metaData.tracks.size()) {
            m_items[row].channels = metaData.tracks[metaData.defaultTrackIndex].channels;
        } else if (!metaData.tracks.isEmpty()) {
            m_items[row].channels = metaData.tracks.first().channels;
        }
        m_items[row].bitDepth = metaData.sourceBitDepth;
        double exactDur = (metaData.preciseDurationSeconds > 0.0) ? metaData.preciseDurationSeconds : metaData.durationSeconds;
        m_items[row].durationSec = exactDur;
        if (exactDur > 0.0) {
            m_items[row].formattedDuration = formatDurationStr(exactDur);
        } else {
            m_items[row].formattedDuration = QString();
        }
        double exactBr = (metaData.preciseBitrateBps > 0.0) ? metaData.preciseBitrateBps : static_cast<double>(metaData.bitrateBps);
        m_items[row].bitrate = exactBr;
        if (exactBr > 0.0) {
            m_items[row].formattedBitrate = QString("%1 kbps").arg(exactBr / 1000.0, 0, 'f', 1);
        } else {
            m_items[row].formattedBitrate = QString();
        }
        m_items[row].title = metaData.title;
        m_items[row].artist = metaData.artist;
        m_items[row].album = metaData.album;
        m_items[row].track = metaData.track;
        emit dataChanged(index(row, 0), index(row, columnCount() - 1));
    }
}
void WindowGalleryModel::sort(int column, Qt::SortOrder order) {
    if (m_items.isEmpty()) return;
    if (!m_multiSortEnabled) {
        m_sortChain.clear();
        m_sortChain.append({ column, order });
    } else {
        int existingIdx = -1;
        for (int i = 0; i < m_sortChain.size(); ++i) {
            if (m_sortChain[i].column == column) {
                existingIdx = i;
                break;
            }
        }
        if (existingIdx >= 0) {
            m_sortChain[existingIdx].order = order;
        } else {
            m_sortChain.append({ column, order });
        }
    }
    beginResetModel();
    sortInternal();
    endResetModel();
    if (m_processor) {
        QList<BPBS_DemandItem> allDemandItems;
        allDemandItems.reserve(m_items.size());
        for (const auto& itm : m_items) {
            BPBS_DemandItem d;
            d.filePath = itm.absolutePath;
            d.fileSize = itm.isAudio ? itm.sizeBytes : 0;
            d.durationMs = static_cast<qint64>(itm.durationSec * 1000.0);
            allDemandItems.append(d);
        }
        m_processor->setFolderFileList(m_currentDir, allDemandItems);
    }
}
void WindowGalleryModel::sortInternal() {
    if (m_items.size() <= 1) {
        m_pathToRow.clear();
        if (m_items.size() == 1) {
            m_pathToRow.insert(m_items[0].absolutePath, 0);
        }
        return;
    }
    auto comparator = [this](const GalleryItemData& a, const GalleryItemData& b) -> bool {
        if (a.isDirectory != b.isDirectory) {
            return a.isDirectory;
        }
        for (const SortRule& rule : m_sortChain) {
            int cmp = 0;
            switch (static_cast<GalleryColumnType>(rule.column)) {
                case GalleryColumnType::Name:         cmp = m_collator.compare(a.fileName, b.fileName); break;
                case GalleryColumnType::DateModified: cmp = (a.lastModifiedMsecs < b.lastModifiedMsecs) ? -1 : (a.lastModifiedMsecs > b.lastModifiedMsecs ? 1 : 0); break;
                case GalleryColumnType::DateCreated:  cmp = (a.createdMsecs < b.createdMsecs) ? -1 : (a.createdMsecs > b.createdMsecs ? 1 : 0); break;
                case GalleryColumnType::Type:         cmp = m_collator.compare(a.typeDescription, b.typeDescription); break;
                case GalleryColumnType::Size:         cmp = (a.sizeBytes < b.sizeBytes) ? -1 : (a.sizeBytes > b.sizeBytes ? 1 : 0); break;
                case GalleryColumnType::FolderPath:   cmp = m_collator.compare(a.folderPath, b.folderPath); break;
                case GalleryColumnType::Duration:     cmp = (a.durationSec < b.durationSec) ? -1 : (a.durationSec > b.durationSec ? 1 : 0); break;
                case GalleryColumnType::Bitrate:      cmp = (a.bitrate < b.bitrate) ? -1 : (a.bitrate > b.bitrate ? 1 : 0); break;
                case GalleryColumnType::SampleRate:   cmp = (a.sampleRate < b.sampleRate) ? -1 : (a.sampleRate > b.sampleRate ? 1 : 0); break;
                case GalleryColumnType::BitDepth:     cmp = (a.bitDepth < b.bitDepth) ? -1 : (a.bitDepth > b.bitDepth ? 1 : 0); break;
                case GalleryColumnType::Channels:     cmp = (a.channels < b.channels) ? -1 : (a.channels > b.channels ? 1 : 0); break;
                case GalleryColumnType::Codec:        cmp = m_collator.compare(a.codecName, b.codecName); break;
                case GalleryColumnType::Title:        cmp = m_collator.compare(a.title, b.title); break;
                case GalleryColumnType::Artist:       cmp = m_collator.compare(a.artist, b.artist); break;
                case GalleryColumnType::Album:        cmp = m_collator.compare(a.album, b.album); break;
                case GalleryColumnType::Track:        cmp = m_collator.compare(a.track, b.track); break;
                default: break;
            }
            if (cmp != 0) {
                return rule.order == Qt::AscendingOrder ? (cmp < 0) : (cmp > 0);
            }
        }
        return m_collator.compare(a.fileName, b.fileName) < 0;
    };
    std::stable_sort(m_items.begin(), m_items.end(), comparator);
    m_pathToRow.clear();
    m_pathToRow.reserve(m_items.size());
    for (int i = 0; i < m_items.size(); ++i) {
        m_pathToRow.insert(m_items[i].absolutePath, i);
    }
}
int WindowGalleryModel::getSortPriority(int column, Qt::SortOrder& outOrder) const {
    for (int i = 0; i < m_sortChain.size(); ++i) {
        if (m_sortChain[i].column == column) {
            outOrder = m_sortChain[i].order;
            return i + 1;
        }
    }
    return 0;
}
GalleryItemData WindowGalleryModel::galleryItem(int row) const {
    if (row >= 0 && row < m_items.size()) {
        return m_items.at(row);
    }
    return GalleryItemData();
}
GalleryItemData WindowGalleryModel::galleryItem(const QModelIndex& index) const {
    if (index.isValid()) {
        return galleryItem(index.row());
    }
    return GalleryItemData();
}
void WindowGalleryModel::markNotAudio(const QString& absolutePath) {
    int row = m_pathToRow.value(absolutePath, -1);
    if (row >= 0 && row < m_items.size()) {
        m_items[row].isAudio = false;
        m_items[row].category = GalleryItemCategory::OtherFile;
        emit dataChanged(index(row, 0), index(row, columnCount() - 1));
    }
}
void WindowGalleryModel::onThumbnailReady(const QString& absolutePath) {
    if (absolutePath.isEmpty()) return;
    int row = m_pathToRow.value(absolutePath, -1);
    if (row < 0 || row >= m_items.size()) return;
    BPBS_AssetPtr asset;
    if (m_p1Provider) {
        asset = m_p1Provider(absolutePath);
    }
    if ((!asset || asset->l1_icon.isNull()) && m_cache) {
        asset = m_cache->find(absolutePath);
    }
    if (!asset || asset->l1_icon.isNull()) return;
    QIcon multiResIcon;
    if (!asset->l1_icon.isNull()) multiResIcon.addPixmap(QPixmap::fromImage(asset->l1_icon));
    if (!asset->l2_icon.isNull()) multiResIcon.addPixmap(QPixmap::fromImage(asset->l2_icon));
    if (!asset->l3_icon.isNull()) multiResIcon.addPixmap(QPixmap::fromImage(asset->l3_icon));
    if (!asset->l4_icon.isNull()) multiResIcon.addPixmap(QPixmap::fromImage(asset->l4_icon));
    if (!asset->l5_icon.isNull()) multiResIcon.addPixmap(QPixmap::fromImage(asset->l5_icon));
    if (!multiResIcon.isNull()) {
        m_items[row].icon = multiResIcon;
    } else {
        if (m_backend) {
            m_items[row].icon = m_backend->queryFileIcon(absolutePath, m_items[row].isDirectory);
        } else {
            m_items[row].icon = QIcon();
        }
    }
    if (asset->metadata.preciseDurationSeconds > 0.0) {
        m_items[row].durationSec = asset->metadata.preciseDurationSeconds;
        m_items[row].formattedDuration = formatDurationStr(m_items[row].durationSec);
    }
    if (asset->metadata.preciseBitrateBps > 0.0) {
        m_items[row].bitrate = asset->metadata.preciseBitrateBps;
        m_items[row].formattedBitrate = QString("%1 kbps").arg(m_items[row].bitrate / 1000.0, 0, 'f', 1);
    }
    emit dataChanged(index(row, 0), index(row, columnCount() - 1));
}