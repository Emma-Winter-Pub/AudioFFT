#pragma once
#include <QHeaderView>
#include <QPoint>
class WindowGalleryHeaderView : public QHeaderView {
    Q_OBJECT
public:
    explicit WindowGalleryHeaderView(Qt::Orientation orientation, QWidget *parent = nullptr);
    ~WindowGalleryHeaderView() override = default;
signals:
    void configMenuRequested(int logicalIndex, const QPoint& globalPos);
protected:
    void mouseMoveEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void paintSection(QPainter *painter, const QRect &rect, int logicalIndex) const override;
private:
    bool isOverDropdownArea(const QPoint& pos, int* outSection = nullptr) const;
    int m_hoveredSection = -1;
    bool m_arrowHovered = false;
    const int ARROW_AREA_WIDTH = 18;
};