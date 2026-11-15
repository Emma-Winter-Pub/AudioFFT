#pragma once
#include "WindowGalleryTypes.h"
#include <QStyledItemDelegate>
class WindowGalleryDelegate : public QStyledItemDelegate {
    Q_OBJECT
public:
    explicit WindowGalleryDelegate(QObject *parent = nullptr);
    ~WindowGalleryDelegate() override = default;
    void setViewMode(PreviewViewMode mode);
    PreviewViewMode viewMode() const { return m_viewMode; }
    void paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override;
private:
    void paintExtraLargeIcons(QPainter *painter, const QStyleOptionViewItem &opt, const QModelIndex &index, const GalleryItemData &item) const;
    void paintLargeIcons(QPainter *painter, const QStyleOptionViewItem &opt, const QModelIndex &index, const GalleryItemData &item) const;
    void paintMediumIcons(QPainter *painter, const QStyleOptionViewItem &opt, const QModelIndex &index, const GalleryItemData &item) const;
    void paintSmallIconsOrList(QPainter *painter, const QStyleOptionViewItem &opt, const QModelIndex &index, const GalleryItemData &item) const;
    void paintTiles(QPainter *painter, const QStyleOptionViewItem &opt, const QModelIndex &index, const GalleryItemData &item) const;
    void paintContent(QPainter *painter, const QStyleOptionViewItem &opt, const QModelIndex &index, const GalleryItemData &item) const;
    void paintDetails(QPainter *painter, const QStyleOptionViewItem &opt, const QModelIndex &index, const GalleryItemData &item) const;
    void drawItemSelection(QPainter *painter, const QStyleOptionViewItem &opt, const QModelIndex &index) const;
    PreviewViewMode m_viewMode = PreviewViewMode::LargeIcons;
};