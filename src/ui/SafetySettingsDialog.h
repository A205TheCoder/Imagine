#pragma once

#include "core/Types.h"
#include "engine/ModelCatalog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QSpinBox>

namespace Imagine {

struct GenerationParams {
    QString modelRelativeId;
    QString negativePrompt;
    int steps = 20;
    double cfgScale = 7.0;
    QString sampler = QStringLiteral("euler_a");
    QString scheduler = QStringLiteral("karras");
    qint64 seed = -1;
    QString loraRelativeId;
    double loraWeight = 0.75;
    QString initImagePath;
    double initStrength = 0.65;
};

/**
 * Unified Settings dialog housing Generation Parameters (Model, Steps, CFG,
 * Sampler, Seed, LoRA, Img2Img) and RTX 3050 Hardware Safety Limits.
 */
class SafetySettingsDialog : public QDialog {
    Q_OBJECT
public:
    explicit SafetySettingsDialog(const SafetySettings& currentSafety,
                                  const GenerationParams& currentGen,
                                  const HardwareTelemetry& telemetry,
                                  ModelCatalog* catalog,
                                  QWidget* parent = nullptr);

    SafetySettings resultSettings() const;
    GenerationParams resultGenParams() const;

private slots:
    void onPresetChanged(int index);

private:
    void applyPresetToControls(const SafetySettings& s);

    SafetySettings m_initial;
    HardwareTelemetry m_telemetry;

    // Tab 1: Generation & Model
    QComboBox* m_modelCombo = nullptr;
    QPlainTextEdit* m_negPromptEdit = nullptr;
    QSpinBox* m_stepsSpin = nullptr;
    QDoubleSpinBox* m_cfgSpin = nullptr;
    QComboBox* m_samplerCombo = nullptr;
    QComboBox* m_schedulerCombo = nullptr;
    QSpinBox* m_seedSpin = nullptr;
    QComboBox* m_loraCombo = nullptr;
    QDoubleSpinBox* m_loraWeightSpin = nullptr;
    QLineEdit* m_initImgEdit = nullptr;
    QDoubleSpinBox* m_initStrengthSpin = nullptr;

    // Tab 2: RTX 3050 Safety
    QComboBox* m_presetCombo = nullptr;
    QComboBox* m_deviceCombo = nullptr;
    QDoubleSpinBox* m_maxVramSpin = nullptr;
    QDoubleSpinBox* m_maxRamSpin = nullptr;
    QCheckBox* m_offloadCheck = nullptr;
    QCheckBox* m_flashAttnCheck = nullptr;
    QCheckBox* m_vaeTilingCheck = nullptr;
    QSpinBox* m_tileSizeSpin = nullptr;
    QSpinBox* m_maxWidthSpin = nullptr;
    QSpinBox* m_maxHeightSpin = nullptr;
    QCheckBox* m_autoDownscaleCheck = nullptr;
    QSpinBox* m_thermalSpin = nullptr;
    QSpinBox* m_minFreeVramSpin = nullptr;
    QSpinBox* m_cooldownMsSpin = nullptr;
    QCheckBox* m_allowUnsafeCheck = nullptr;
};

} // namespace Imagine
