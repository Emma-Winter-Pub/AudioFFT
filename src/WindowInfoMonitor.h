#pragma once
#include <QObject>
#include <QString>
#include <QTimer>
#include <cstdint>
#include <chrono>
struct ProcessHardwareMetrics {
    double cpuPercent = 0.0;
    uint64_t memoryBytes = 0;
    QString formattedCpu;
    QString formattedMemory;
};
class WindowInfoMonitor : public QObject {
    Q_OBJECT
public:
    explicit WindowInfoMonitor(QObject *parent = nullptr);
    ~WindowInfoMonitor() override = default;
    void start(int intervalMs = 1000);
    void stop();
    static QString formatMemorySize(uint64_t bytes);
    ProcessHardwareMetrics sampleProcessMetrics();
signals:
    void metricsUpdated(const ProcessHardwareMetrics& metrics);
private slots:
    void onSampleTimeout();
private:
    QTimer m_timer;
    int m_numCores = 1;
#if defined(Q_OS_WIN)
    bool m_cpuSampleInitialized = false;
    uint64_t m_lastProcessCpuTime = 0;
    std::chrono::steady_clock::time_point m_lastCpuSampleTime;
    uint32_t m_numLogicalProcessors = 1;
#elif defined(Q_OS_LINUX)
    bool m_linuxInitialized = false;
    uint64_t m_lastProcessTicks = 0;
    uint64_t m_lastSystemTicks = 0;
    long m_pageSize = 4096;
#elif defined(Q_OS_MAC)
    bool m_macInitialized = false;
    uint64_t m_lastProcessTimeNs = 0;
    uint64_t m_lastSystemTicks = 0;
    long m_clkTck = 100;
    uint64_t m_timebaseNumer = 1;
    uint64_t m_timebaseDenom = 1;
#endif
};