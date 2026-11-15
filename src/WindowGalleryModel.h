#pragma once
#include "WindowGalleryTypes.h"
#include "XGalleryPlatformBackend.h"
#include "BPBS_Cache.h"
#include "BPBS_Asset.h"
#include <QAbstractTableModel>
#include <QList>
#include <QCollator>
#include <QHash>
#include <memory>
#include <atomic>
#include <functional>
class BPBS_Processor;
struct SortRule {
    int column;
    Qt::SortOrder order;
    bool operator==(const SortRule& other) const {
        return column == other.column && order == other.order;
    }
};
class WindowGalleryModel : public QAbstractTableModel {
    Q_OBJECT
public:
    explicit WindowGalleryModel(QObject *parent = nullptr);
    ~WindowGalleryModel() override = default;
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;
    void sort(int column, Qt::SortOrder order = Qt::AscendingOrder) override;
    void loadDirectory(const QString& dirPath);
    void refresh();
    QString currentDirectory() const { return m_currentDir; }
    int itemCount() const { return m_items.size(); }
    GalleryItemData galleryItem(int row) const;
    GalleryItemData galleryItem(const QModelIndex& index) const;
    void setCache(BPBS_Cache* cache) { m_cache = cache; }
    void setProcessor(BPBS_Processor* processor) { m_processor = processor; }
    void setP1AssetProvider(std::function<BPBS_AssetPtr(const QString&)> provider) { m_p1Provider = std::move(provider); }
    void setMultiSortEnabled(bool enabled) { m_multiSortEnabled = enabled; }
    bool isMultiSortEnabled() const { return m_multiSortEnabled; }
    int getSortPriority(int column, Qt::SortOrder& outOrder) const;
signals:
    void directoryLoaded(const QString& dirPath, int itemCount);
public slots:
    void applyProbedMetadata(const QString& absolutePath, const BPBS_AudioMetadata& metaData);
    void markNotAudio(const QString& absolutePath);
    void onThumbnailReady(const QString& absolutePath);
private:
    void scanDirectoryInternal();
    void sortInternal();
    QString                             m_currentDir;
    QList<GalleryItemData>              m_items;
    QList<SortRule>                     m_sortChain;
    bool                                m_multiSortEnabled = false;
    QCollator                           m_collator;
    std::unique_ptr<XGalleryPlatformBackend> m_backend;
    std::atomic<int>                    m_scanGeneration{0};
    BPBS_Cache* m_cache = nullptr;
    BPBS_Processor* m_processor = nullptr;
    QHash<QString, int> m_pathToRow;
    std::function<BPBS_AssetPtr(const QString&)> m_p1Provider;
};