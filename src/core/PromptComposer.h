#pragma once

#include "Types.h"
#include <QMap>

namespace Imagine {

struct StylePresetInfo {
    QString name;
    QString positiveSuffix;
    QString negativeSuffix;
    bool recommendsMangaBw = false;
};

struct ComposedPrompt {
    QString positivePrompt;
    QString negativePrompt;
    qint64 resolvedSeed = -1;
    QString ipAdapterImagePath;
    double ipAdapterStrength = 0.65;
    QString initImagePath;
    double initStrength = 0.65;
    QString loraName;
    double loraWeight = 0.75;
    QStringList activeCharacterNames;
};

/**
 * Composes mode-aware prompts and consistent character conditioning anchors
 * for Image, Comic, and Manga generation.
 */
class PromptComposer {
public:
    static QList<StylePresetInfo> presetsForMode(GenerationMode mode);
    static QStringList cameraShotPresets();

    static ComposedPrompt compose(const GenerationRequest& request,
                                  const QList<CharacterProfile>& activeCharacters,
                                  bool ipAdapterModelAvailable,
                                  int iterationOffset = 0);
};

} // namespace Imagine
