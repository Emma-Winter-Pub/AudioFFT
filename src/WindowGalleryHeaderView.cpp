#include "WindowGalleryHeaderView.h"
#include "GalleryColumnManager.h"
#include "WindowGalleryModel.h"
#include <QPainter>
#include <QMouseEvent>
#include <QApplication>
WindowGalleryHeaderView::WindowGalleryHeaderView(Qt::Orientation orientation, QWidget *parent)
    : QHeaderView(orientation, parent)
{
    setMouseTracking(true);
    setSectionsClickable(true);
    setHighlightSections(false);
}
bool WindowGalleryHeaderView::isOverDropdownArea(const QPoint& pos, int* outSection) const {
    int section = logicalIndexAt(pos);
    if (section < 0) return false;
    GalleryColumnType colType = static_cast<GalleryColumnType>(section);
    if (!GalleryColumnManager::instance().hasConfigMenu(colType)) return false;
    int sectionX = sectionViewportPosition(section);
    int sectionW = sectionSize(section);
    int localX = pos.x() - sectionX;
    if (localX >= sectionW - ARROW_AREA_WIDTH && localX < sectionW) {
        if (outSection) *outSection = section;
        return true;
    }
    return false;
}
void WindowGalleryHeaderView::mouseMoveEvent(QMouseEvent *event) {
    QHeaderView::mouseMoveEvent(event);
    int section = logicalIndexAt(event->pos());
    bool arrowHovered = isOverDropdownArea(event->pos());
    if (section != m_hoveredSection || arrowHovered != m_arrowHovered) {
        m_hoveredSection = section;
        m_arrowHovered = arrowHovered;
        viewport()->update();
    }
    if (event->buttons() == Qt::NoButton && arrowHovered) {
        unsetCursor();
    }
}
void WindowGalleryHeaderView::leaveEvent(QEvent *event) {
    QHeaderView::leaveEvent(event);
    if (m_hoveredSection != -1 || m_arrowHovered) {
        m_hoveredSection = -1;
        m_arrowHovered = false;
        viewport()->update();
    }
}
void WindowGalleryHeaderView::mousePressEvent(QMouseEvent *event) {
    int section = -1;
    if (event->button() == Qt::LeftButton && isOverDropdownArea(event->pos(), &section)) {
        emit configMenuRequested(section, event->globalPosition().toPoint());
        return;
    }
    QHeaderView::mousePressEvent(event);
}
void WindowGalleryHeaderView::paintSection(QPainter *painter, const QRect &rect, int logicalIndex) const {
    painter->save();
    QStyleOptionHeader opt;
    initStyleOption(&opt);
    opt.rect = rect;
    opt.section = logicalIndex;
    if (logicalIndex == m_hoveredSection) {
        opt.state |= QStyle::State_MouseOver;
    }
    style()->drawControl(QStyle::CE_HeaderSection, &opt, painter, this);
    GalleryColumnType colType = static_cast<GalleryColumnType>(logicalIndex);
    QString text = GalleryColumnManager::instance().getHeaderText(colType);
    int rightPadding = 6;
    if (GalleryColumnManager::instance().hasConfigMenu(colType)) {
        rightPadding += ARROW_AREA_WIDTH;
    }
    if (isSortIndicatorShown() && sortIndicatorSection() == logicalIndex) {
        rightPadding += 12;
    }
    QRect textRect = rect.adjusted(6, 0, -rightPadding, 0);
    painter->setPen(QColor(217, 217, 217));
    painter->drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, text);
    auto* model = qobject_cast<WindowGalleryModel*>(this->model());
    if (model) {
        Qt::SortOrder order;
        int priority = model->getSortPriority(logicalIndex, order);
        if (priority > 0) {
            QFontMetrics fm(painter->font());
            int textW = fm.horizontalAdvance(text);
            int iconX = textRect.left() + textW + 4;
            if (iconX > rect.right() - rightPadding) {
                iconX = rect.right() - rightPadding;
            }
            QRect sortRect(iconX, rect.top() + (rect.height() - 10) / 2, 10, 10);
            painter->setPen(QColor(180, 180, 180));
            if (order == Qt::AscendingOrder) {
                painter->drawText(sortRect, Qt::AlignCenter, "▲");
            } else {
                painter->drawText(sortRect, Qt::AlignCenter, "▼");
            }
            if (model->isMultiSortEnabled()) {
                QFont smallFont = painter->font();
                smallFont.setPointSize(std::max(6, smallFont.pointSize() - 2));
                painter->setFont(smallFont);
                painter->setPen(QColor(100, 150, 255));
                QRect numRect(sortRect.right() + 1, sortRect.top() - 4, 8, 8);
                painter->drawText(numRect, Qt::AlignLeft | Qt::AlignBottom, QString::number(priority));
            }
        }
    }
    if (logicalIndex == m_hoveredSection && GalleryColumnManager::instance().hasConfigMenu(colType)) {
        QRect arrowRect(rect.left() + rect.width() - ARROW_AREA_WIDTH, rect.top(), ARROW_AREA_WIDTH, rect.height());
        QPoint localPos = mapFromGlobal(QCursor::pos());
        if (arrowRect.contains(localPos)) {
            painter->fillRect(arrowRect, QColor(255, 255, 255, 30));
        }
        painter->setPen(QColor(200, 200, 200));
        QFont iconFont = painter->font();
        iconFont.setPointSize(8);
        painter->setFont(iconFont);
        painter->drawText(arrowRect, Qt::AlignCenter, "∨");
    }
    painter->restore();
}