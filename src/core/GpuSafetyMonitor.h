#pragma once

#include "Types.h"
#include <QObject>
#include <QProcess>
#include <QTimer>

namespace Imagine {

struct SafeDimensionPlan {
    int width = 512;
    int height = 512;
    bool useVaeTiling = true;
    int vaeTileSize = 256;
    bool enableHiresPass = false;
    double hiresScale = 1.0;
    QString notice;
};

/**
 * Monitors NVIDIA GPU VRAM, temperature, utilization, and system RAM,
 * detects the exact Vulkan device ID for RTX 3050, and enforces 4 GB VRAM safety guards.
 */
class GpuSafetyMonitor : public QObject {
    Q_OBJECT
public:
    explicit GpuSafetyMonitor(QObject* parent = nullptr);
    ~GpuSafetyMonitor() override;

    void startMonitoring(int intervalMs = 2000);
    void stopMonitoring();
    void detectComputeDevices(const QString& sdCliPath);

    HardwareTelemetry currentTelemetry() const { return m_telemetry; }
    bool isSafeToGenerate(const SafetySettings& settings, QString* pauseReason = nullptr) const;

    // Pure helpers (unit-tested directly)
    static bool parseNvidiaSmiCsv(const QString& line, HardwareTelemetry& telemetry);
    static QString detectPreferredNvidiaVulkanId(const QString& listDevicesOutput,
                                                 QStringList* allLines = nullptr);
    static SafeDimensionPlan planSafeDimensions(int requestedW,
                                                int requestedH,
                                                const SafetySettings& settings);

public slots:
    void pollNow();

signals:
    void telemetryUpdated(const Imagine::HardwareTelemetry& telemetry);
    void devicesDetected(const QString& preferredVulkanId, const QStringList& devices);

private:
    void updateSystemRam(HardwareTelemetry& t) const;

    QTimer m_timer;
    QProcess* m_smiProcess = nullptr;
    QProcess* m_devProcess = nullptr;
    HardwareTelemetry m_telemetry;
};

} // namespace Imagine
