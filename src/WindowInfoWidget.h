#pragma once
#include "WindowInfoMonitor.h"
#include <QWidget>
class QLabel;
class WindowInfoWidget : public QWidget {
    Q_OBJECT
public:
    explicit WindowInfoWidget(QWidget *parent = nullptr);
    ~WindowInfoWidget() override = default;
    void setFileInfo(const QString& info);
    void setCpuInfo(const QString& cpu);
    void setMemInfo(const QString& mem);
private slots:
    void onMetricsUpdated(const ProcessHardwareMetrics& metrics);
private:
    void setupUi();
    QLabel* m_lblFileInfo = nullptr;
    QLabel* m_lblCpuInfo  = nullptr;
    QLabel* m_lblMemInfo  = nullptr;
    WindowInfoMonitor m_monitor;
};