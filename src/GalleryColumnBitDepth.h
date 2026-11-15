#pragma once
#include "XGalleryColumn.h"
class GalleryColumnBitDepth : public XGalleryColumn {
public:
    GalleryColumnBitDepth();
    ~GalleryColumnBitDepth() override = default;
    GalleryColumnType type() const override;
    QString headerText() const override;
    int defaultAlignment() const override;
    bool hasConfigMenu() const override;
    QMenu* createConfigMenu(QWidget* parent) override;
    QString formatDisplay(const GalleryItemData& item) const override;
    void loadConfig(QSettings& settings) override;
    void saveConfig(QSettings& settings) const override;
private:
    enum class BaseMode { Base2, None };
    enum class Unit { Bit, None };
    enum class Grouping { None, Three, Four };
    enum class GroupSeparator { Space = 1, Comma = 2, Dot = 3, Apostrophe = 4 };
    BaseMode m_base = BaseMode::Base2;
    Unit m_unit = Unit::Bit;
    Grouping m_grouping = Grouping::Three;
    GroupSeparator m_groupSeparator = GroupSeparator::Comma;
    QString formatBitDepthNumber(int bitDepth) const;
};