#pragma once
#include "XGalleryColumn.h"
#include <functional>
class GalleryColumnDefault : public XGalleryColumn {
public:
    using DisplayExtractor = std::function<QString(const GalleryItemData&)>;
    GalleryColumnDefault(GalleryColumnType type, const QString& headerText, int alignment, DisplayExtractor extractor);
    ~GalleryColumnDefault() override = default;
    GalleryColumnType type() const override;
    QString headerText() const override;
    int defaultAlignment() const override;
    bool hasConfigMenu() const override;
    QMenu* createConfigMenu(QWidget* parent) override;
    QString formatDisplay(const GalleryItemData& item) const override;
    void loadConfig(QSettings& settings) override;
    void saveConfig(QSettings& settings) const override;
private:
    GalleryColumnType m_type;
    QString m_headerText;
    int m_alignment;
    DisplayExtractor m_extractor;
};