#include "WindowInfoWidget.h"
#include <QHBoxLayout>
#include <QLabel>
#include <QFrame>
WindowInfoWidget::WindowInfoWidget(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_StyledBackground, true);
    setupUi();
    connect(&m_monitor, &WindowInfoMonitor::metricsUpdated,
            this, &WindowInfoWidget::onMetricsUpdated);
    m_monitor.start(1000);
}
void WindowInfoWidget::onMetricsUpdated(const ProcessHardwareMetrics& metrics) {
    setCpuInfo(metrics.formattedCpu);
    setMemInfo(metrics.formattedMemory);
}
void WindowInfoWidget::setupUi() {
    setFixedHeight(24);
    setStyleSheet(R"(
        WindowInfoWidget {
            background-color: #3B4453;
            border-top: none;
        }
        QLabel {
            color: rgb(217, 217, 217);
            font-size: 9pt;
        }
        QLabel#fileInfo {
            color: #D9D9D9;
        }
    )");
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(8, 0, 8, 0);
    layout->setSpacing(8);
    m_lblFileInfo = new QLabel(tr("就绪"), this);
    m_lblFileInfo->setObjectName("fileInfo");
    m_lblFileInfo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    layout->addWidget(m_lblFileInfo, 1);
    QFrame* vLine1 = new QFrame(this);
    vLine1->setFrameShape(QFrame::VLine);
    vLine1->setStyleSheet("color: #2B333E; background-color: #2B333E;");
    vLine1->setFixedWidth(1);
    layout->addWidget(vLine1);
    m_lblCpuInfo = new QLabel(tr("处理器：--%"), this);
    m_lblCpuInfo->setAlignment(Qt::AlignCenter);
    layout->addWidget(m_lblCpuInfo);
    QFrame* vLine2 = new QFrame(this);
    vLine2->setFrameShape(QFrame::VLine);
    vLine2->setStyleSheet("color: #2B333E; background-color: #2B333E;");
    vLine2->setFixedWidth(1);
    layout->addWidget(vLine2);
    m_lblMemInfo = new QLabel(tr("内存：--MB"), this);
    m_lblMemInfo->setAlignment(Qt::AlignCenter);
    layout->addWidget(m_lblMemInfo);
}
void WindowInfoWidget::setFileInfo(const QString& info) {
    if (m_lblFileInfo) m_lblFileInfo->setText(info);
}
void WindowInfoWidget::setCpuInfo(const QString& cpu) {
    if (m_lblCpuInfo) m_lblCpuInfo->setText(QString("处理器：%1").arg(cpu));
}
void WindowInfoWidget::setMemInfo(const QString& mem) {
    if (m_lblMemInfo) m_lblMemInfo->setText(QString("内存：%1").arg(mem));
}