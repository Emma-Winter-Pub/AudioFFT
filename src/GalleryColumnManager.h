#pragma once
#include "XGalleryColumn.h"
#include <QObject>
#include <QHash>
#include <memory>
class GalleryColumnManager : public QObject {
    Q_OBJECT
public:
    static GalleryColumnManager& instance();
    void initialize();
    QString getDisplayText(GalleryColumnType colType, const GalleryItemData& item) const;
    QString getHeaderText(GalleryColumnType colType) const;
    int getAlignment(GalleryColumnType colType) const;
    bool hasConfigMenu(GalleryColumnType colType) const;
    QMenu* createConfigMenu(GalleryColumnType colType, QWidget* parent);
    void loadAllConfigs();
    void saveAllConfigs() const;
    void notifyFormatChanged(GalleryColumnType colType) {
        emit columnFormatChanged(colType);
    }
signals:
    void columnFormatChanged(GalleryColumnType colType);
private:
    GalleryColumnManager() = default;
    ~GalleryColumnManager() override = default;
    Q_DISABLE_COPY(GalleryColumnManager)
    void registerColumn(std::shared_ptr<XGalleryColumn> col);
    QHash<GalleryColumnType, std::shared_ptr<XGalleryColumn>> m_columns;
    bool m_initialized = false;
};