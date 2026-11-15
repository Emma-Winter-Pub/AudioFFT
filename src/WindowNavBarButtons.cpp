#include "WindowNavBarButtons.h"
#include <QHBoxLayout>
#include <QToolButton>
#include <QPainter>
#include <QPainterPath>
namespace {
    enum class ArrowDirection {
        Left,
        Right,
        Up,
        Down
    };
    class NavArrowButton : public QToolButton {
    public:
        explicit NavArrowButton(ArrowDirection direction, QWidget *parent = nullptr)
            : QToolButton(parent), m_direction(direction)
        {
            setFixedSize(22, 22);
            setFocusPolicy(Qt::NoFocus);
            setCursor(Qt::PointingHandCursor);
        }
    protected:
        void paintEvent(QPaintEvent *event) override {
            Q_UNUSED(event);
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing, true);
            if (!isEnabled()) {
                p.fillRect(rect(), QColor(50, 58, 70));
            } else if (isDown()) {
                p.fillRect(rect(), QColor(30, 36, 45));
            } else if (underMouse()) {
                p.fillRect(rect(), QColor(55, 65, 81));
            } else {
                p.fillRect(rect(), QColor(78, 90, 110));
            }
            p.setPen(QColor("#1C222B"));
            p.setBrush(Qt::NoBrush);
            p.drawRect(rect().adjusted(0, 0, -1, -1));
            QColor arrowColor;
            if (!isEnabled()) {
                arrowColor = QColor(136, 136, 136);
            } else if (isDown() || underMouse()) {
                arrowColor = QColor(255, 255, 255);
            } else {
                arrowColor = QColor(217, 217, 217);
            }
            QRectF r = QRectF(rect()).adjusted(5.0, 5.0, -5.0, -5.0);
            QPainterPath path;
            switch (m_direction) {
                case ArrowDirection::Left:
                    path.moveTo(r.right() - 1.0f, r.top());
                    path.lineTo(r.left(),         r.center().y());
                    path.lineTo(r.right() - 1.0f, r.bottom());
                    break;
                case ArrowDirection::Right:
                    path.moveTo(r.left() + 1.0f,  r.top());
                    path.lineTo(r.right(),        r.center().y());
                    path.lineTo(r.left() + 1.0f,  r.bottom());
                    break;
                case ArrowDirection::Up:
                    path.moveTo(r.left(),         r.bottom() - 1.0f);
                    path.lineTo(r.center().x(),   r.top());
                    path.lineTo(r.right(),        r.bottom() - 1.0f);
                    break;
                case ArrowDirection::Down:
                    path.moveTo(r.left(),         r.top() + 1.0f);
                    path.lineTo(r.center().x(),   r.bottom());
                    path.lineTo(r.right(),        r.top() + 1.0f);
                    break;
            }
            path.closeSubpath();
            p.fillPath(path, arrowColor);
        }
    private:
        ArrowDirection m_direction;
    };
}
WindowNavBarButtons::WindowNavBarButtons(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_StyledBackground, true);
    setupUi();
    retranslateUi();
    setCanGoBack(false);
    setCanGoForward(false);
    setCanGoUp(false);
    setCanGoDown(false);
}
void WindowNavBarButtons::setupUi() {
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(2);
    m_btnBack    = new NavArrowButton(ArrowDirection::Left, this);
    m_btnForward = new NavArrowButton(ArrowDirection::Right, this);
    m_btnUp      = new NavArrowButton(ArrowDirection::Up, this);
    m_btnDown    = new NavArrowButton(ArrowDirection::Down, this);
    layout->addWidget(m_btnBack);
    layout->addWidget(m_btnForward);
    layout->addWidget(m_btnUp);
    layout->addWidget(m_btnDown);
    connect(m_btnBack,    &QToolButton::clicked, this, &WindowNavBarButtons::backRequested);
    connect(m_btnForward, &QToolButton::clicked, this, &WindowNavBarButtons::forwardRequested);
    connect(m_btnUp,      &QToolButton::clicked, this, &WindowNavBarButtons::upRequested);
    connect(m_btnDown,    &QToolButton::clicked, this, &WindowNavBarButtons::downRequested);
}
void WindowNavBarButtons::retranslateUi() {
    m_btnBack->setToolTip(tr("后退 (Alt+左方向键)"));
    m_btnForward->setToolTip(tr("前进 (Alt+右方向键)"));
    m_btnUp->setToolTip(tr("上一层 (Alt+上方向键)"));
    m_btnDown->setToolTip(tr("下一层 (进入第1个子文件夹)"));
}
void WindowNavBarButtons::changeEvent(QEvent *event) {
    if (event->type() == QEvent::LanguageChange) {
        retranslateUi();
    }
    QWidget::changeEvent(event);
}
void WindowNavBarButtons::setCanGoBack(bool enable) {
    m_btnBack->setEnabled(enable);
    m_btnBack->update();
}
void WindowNavBarButtons::setCanGoForward(bool enable) {
    m_btnForward->setEnabled(enable);
    m_btnForward->update();
}
void WindowNavBarButtons::setCanGoUp(bool enable) {
    m_btnUp->setEnabled(enable);
    m_btnUp->update();
}
void WindowNavBarButtons::setCanGoDown(bool enable) {
    m_btnDown->setEnabled(enable);
    m_btnDown->update();
}