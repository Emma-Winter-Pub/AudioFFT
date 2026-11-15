#include "WindowGalleryDelegate.h"
#include <QPainter>
#include <QFontMetrics>
#include <QApplication>
#include <QDir>
WindowGalleryDelegate::WindowGalleryDelegate(QObject *parent)
    : QStyledItemDelegate(parent)
{
}
void WindowGalleryDelegate::setViewMode(PreviewViewMode mode) {
    m_viewMode = mode;
}
QSize WindowGalleryDelegate::sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const {
    Q_UNUSED(option);
    Q_UNUSED(index);
    switch (m_viewMode) {
        case PreviewViewMode::ExtraLargeIcons: return QSize(270, 290);
        case PreviewViewMode::LargeIcons:      return QSize(130, 135);
        case PreviewViewMode::MediumIcons:     return QSize(95, 95);
        case PreviewViewMode::SmallIcons:      return QSize(180, 22);
        case PreviewViewMode::List:            return QSize(200, 22);
        case PreviewViewMode::Tiles:           return QSize(240, 48);
        case PreviewViewMode::Content:         return QSize(350, 52);
        case PreviewViewMode::Details:         return QSize(100, 22);
    }
    return QSize(130, 135);
}
void WindowGalleryDelegate::drawItemSelection(QPainter *painter, const QStyleOptionViewItem &opt, const QModelIndex &index) const {
    bool isSelected = opt.state & QStyle::State_Selected;
    bool isHovered = false;
    if (m_viewMode == PreviewViewMode::Details && opt.widget) {
        int hoveredRow = opt.widget->property("hoveredRow").toInt();
        isHovered = (index.row() == hoveredRow);
    } else {
        isHovered = opt.state & QStyle::State_MouseOver;
    }
    if (isSelected) {
        painter->fillRect(opt.rect, QColor("#4A90E2"));
    } else if (isHovered) {
        painter->fillRect(opt.rect, QColor(55, 65, 81));
    }
}
void WindowGalleryDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option, const QModelIndex &index) const {
    if (!index.isValid()) return;
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    GalleryItemData item;
    QVariant userVar = index.data(Qt::UserRole);
    if (userVar.canConvert<GalleryItemData>()) {
        item = userVar.value<GalleryItemData>();
    } else {
        item.fileName = index.data(Qt::DisplayRole).toString();
        item.icon = index.data(Qt::DecorationRole).value<QIcon>();
    }
    switch (m_viewMode) {
        case PreviewViewMode::ExtraLargeIcons: paintExtraLargeIcons(painter, option, index, item); break;
        case PreviewViewMode::LargeIcons:      paintLargeIcons(painter, option, index, item); break;
        case PreviewViewMode::MediumIcons:     paintMediumIcons(painter, option, index, item); break;
        case PreviewViewMode::SmallIcons:
        case PreviewViewMode::List:            paintSmallIconsOrList(painter, option, index, item); break;
        case PreviewViewMode::Tiles:           paintTiles(painter, option, index, item); break;
        case PreviewViewMode::Content:         paintContent(painter, option, index, item); break;
        case PreviewViewMode::Details:         paintDetails(painter, option, index, item); break;
    }
    painter->restore();
}
void WindowGalleryDelegate::paintExtraLargeIcons(QPainter *painter, const QStyleOptionViewItem &opt, const QModelIndex &index, const GalleryItemData &item) const {
    drawItemSelection(painter, opt, index);
    constexpr int iconSize = 256;
    QRect iconRect((opt.rect.width() - iconSize) / 2 + opt.rect.left(), opt.rect.top() + 4, iconSize, iconSize);
    QPixmap pm = item.icon.pixmap(iconSize, iconSize);
    if (!pm.isNull()) painter->drawPixmap(iconRect.topLeft(), pm);
    QRect textRect(opt.rect.left() + 4, iconRect.bottom() + 4, opt.rect.width() - 8, opt.rect.bottom() - iconRect.bottom() - 4);
    painter->setPen((opt.state & QStyle::State_Selected) ? Qt::white : QColor(217, 217, 217));
    painter->setFont(opt.font);
    painter->drawText(textRect, Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, item.fileName);
}
void WindowGalleryDelegate::paintLargeIcons(QPainter *painter, const QStyleOptionViewItem &opt, const QModelIndex &index, const GalleryItemData &item) const {
    drawItemSelection(painter, opt, index);
    constexpr int iconSize = 96;
    QRect iconRect((opt.rect.width() - iconSize) / 2 + opt.rect.left(), opt.rect.top() + 4, iconSize, iconSize);
    QPixmap pm = item.icon.pixmap(iconSize, iconSize);
    if (!pm.isNull()) painter->drawPixmap(iconRect.topLeft(), pm);
    QRect textRect(opt.rect.left() + 4, iconRect.bottom() + 2, opt.rect.width() - 8, opt.rect.bottom() - iconRect.bottom() - 2);
    painter->setPen((opt.state & QStyle::State_Selected) ? Qt::white : QColor(217, 217, 217));
    painter->setFont(opt.font);
    painter->drawText(textRect, Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, item.fileName);
}
void WindowGalleryDelegate::paintMediumIcons(QPainter *painter, const QStyleOptionViewItem &opt, const QModelIndex &index, const GalleryItemData &item) const {
    drawItemSelection(painter, opt, index);
    constexpr int iconSize = 48;
    QRect iconRect((opt.rect.width() - iconSize) / 2 + opt.rect.left(), opt.rect.top() + 4, iconSize, iconSize);
    QPixmap pm = item.icon.pixmap(iconSize, iconSize);
    if (!pm.isNull()) painter->drawPixmap(iconRect.topLeft(), pm);
    QRect textRect(opt.rect.left() + 2, iconRect.bottom() + 2, opt.rect.width() - 4, opt.rect.bottom() - iconRect.bottom() - 2);
    painter->setPen((opt.state & QStyle::State_Selected) ? Qt::white : QColor(217, 217, 217));
    painter->setFont(opt.font);
    painter->drawText(textRect, Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, item.fileName);
}
void WindowGalleryDelegate::paintSmallIconsOrList(QPainter *painter, const QStyleOptionViewItem &opt, const QModelIndex &index, const GalleryItemData &item) const {
    drawItemSelection(painter, opt, index);
    constexpr int iconSize = 16;
    QRect iconRect(opt.rect.left() + 4, opt.rect.top() + (opt.rect.height() - iconSize) / 2, iconSize, iconSize);
    QPixmap pm = item.icon.pixmap(iconSize, iconSize);
    if (!pm.isNull()) painter->drawPixmap(iconRect.topLeft(), pm);
    QRect textRect(iconRect.right() + 6, opt.rect.top(), opt.rect.right() - iconRect.right() - 8, opt.rect.height());
    painter->setPen((opt.state & QStyle::State_Selected) ? Qt::white : QColor(217, 217, 217));
    painter->setFont(opt.font);
    QFontMetrics fm(opt.font);
    painter->drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, fm.elidedText(item.fileName, Qt::ElideRight, textRect.width()));
}
void WindowGalleryDelegate::paintTiles(QPainter *painter, const QStyleOptionViewItem &opt, const QModelIndex &index, const GalleryItemData &item) const {
    drawItemSelection(painter, opt, index);
    constexpr int iconSize = 32;
    QRect iconRect(opt.rect.left() + 6, opt.rect.top() + (opt.rect.height() - iconSize) / 2, iconSize, iconSize);
    QPixmap pm = item.icon.pixmap(iconSize, iconSize);
    if (!pm.isNull()) painter->drawPixmap(iconRect.topLeft(), pm);
    int textX = iconRect.right() + 8;
    int textW = opt.rect.right() - textX - 4;
    QRect line1Rect(textX, opt.rect.top() + 6, textW, 18);
    painter->setPen((opt.state & QStyle::State_Selected) ? Qt::white : QColor(217, 217, 217));
    painter->setFont(opt.font);
    QFontMetrics fm(opt.font);
    painter->drawText(line1Rect, Qt::AlignLeft | Qt::AlignVCenter, fm.elidedText(item.fileName, Qt::ElideRight, textW));
    QString subtext = item.typeDescription;
    if (!item.formattedSize.isEmpty()) subtext += "  " + item.formattedSize;
    QRect line2Rect(textX, opt.rect.top() + 25, textW, 16);
    painter->setPen((opt.state & QStyle::State_Selected) ? QColor(235, 235, 235) : QColor("#8899A6"));
    QFont subFont = opt.font;
    subFont.setPointSize(std::max(7, subFont.pointSize() - 1));
    painter->setFont(subFont);
    QFontMetrics fmSub(subFont);
    painter->drawText(line2Rect, Qt::AlignLeft | Qt::AlignVCenter, fmSub.elidedText(subtext, Qt::ElideRight, textW));
}
void WindowGalleryDelegate::paintContent(QPainter *painter, const QStyleOptionViewItem &opt, const QModelIndex &index, const GalleryItemData &item) const {
    drawItemSelection(painter, opt, index);
    constexpr int iconSize = 32;
    QRect iconRect(opt.rect.left() + 8, opt.rect.top() + (opt.rect.height() - iconSize) / 2, iconSize, iconSize);
    QPixmap pm = item.icon.pixmap(iconSize, iconSize);
    if (!pm.isNull()) painter->drawPixmap(iconRect.topLeft(), pm);
    int textX = iconRect.right() + 8;
    int textW = opt.rect.right() - textX - 6;
    QRect line1Rect(textX, opt.rect.top() + 3, textW, 16);
    painter->setPen((opt.state & QStyle::State_Selected) ? Qt::white : QColor(217, 217, 217));
    painter->setFont(opt.font);
    QFontMetrics fm(opt.font);
    painter->drawText(line1Rect, Qt::AlignLeft | Qt::AlignVCenter, fm.elidedText(item.fileName, Qt::ElideRight, textW));
    QString line2Text = item.typeDescription;
    if (!item.formattedSize.isEmpty()) line2Text += "   " + item.formattedSize;
    QRect line2Rect(textX, opt.rect.top() + 19, textW, 15);
    QFont subFont = opt.font;
    subFont.setPointSize(std::max(7, subFont.pointSize() - 1));
    painter->setFont(subFont);
    painter->setPen((opt.state & QStyle::State_Selected) ? QColor(235, 235, 235) : QColor("#8899A6"));
    QFontMetrics fmSub(subFont);
    painter->drawText(line2Rect, Qt::AlignLeft | Qt::AlignVCenter, fmSub.elidedText(line2Text, Qt::ElideRight, textW));
    QRect line3Rect(textX, opt.rect.top() + 34, textW, 15);
    QString dateText = item.formattedDate.isEmpty() ? "--" : item.formattedDate;
    painter->drawText(line3Rect, Qt::AlignLeft | Qt::AlignVCenter, fmSub.elidedText(dateText, Qt::ElideRight, textW));
}
void WindowGalleryDelegate::paintDetails(QPainter *painter, const QStyleOptionViewItem &opt, const QModelIndex &index, const GalleryItemData &item) const {
    drawItemSelection(painter, opt, index);
    int col = index.column();
    int align = index.data(Qt::TextAlignmentRole).toInt();
    painter->setFont(opt.font);
    painter->setPen((opt.state & QStyle::State_Selected) ? Qt::white : QColor(217, 217, 217));
    if (col == static_cast<int>(GalleryColumnType::Name)) {
        constexpr int iconSize = 16;
        QRect iconRect(opt.rect.left() + 4, opt.rect.top() + (opt.rect.height() - iconSize) / 2, iconSize, iconSize);
        QPixmap pm = item.icon.pixmap(iconSize, iconSize);
        if (!pm.isNull()) {
            painter->drawPixmap(iconRect.topLeft(), pm);
        }
        QRect textRect(iconRect.right() + 6, opt.rect.top(), opt.rect.right() - iconRect.right() - 6, opt.rect.height());
        QFontMetrics fm(opt.font);
        painter->drawText(textRect, align, fm.elidedText(item.fileName, Qt::ElideRight, textRect.width()));
    }
    else {
        QRect textRect = opt.rect.adjusted(6, 0, -6, 0);
        QString text = index.data(Qt::DisplayRole).toString();
        QFontMetrics fm(opt.font);
        painter->drawText(textRect, align, fm.elidedText(text, Qt::ElideRight, textRect.width()));
    }
}