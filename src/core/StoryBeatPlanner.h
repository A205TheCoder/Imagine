#pragma once

#include "Types.h"
#include <QStringList>

namespace Imagine {

struct PlannedPanelBeat {
    int panelIndex = 0;
    QString scenePrompt;
    QString cameraShot;
};

/**
 * Expands a single normal story description (or multi-beat prompt separated
 * by newlines / semicolons) into cohesive per-panel prompts for Comic and Manga pages.
 */
class StoryBeatPlanner {
public:
    static QList<PlannedPanelBeat> planPanels(const QString& storyPrompt,
                                              const QString& extraStylePrompt,
                                              int panelCount,
                                              GenerationMode mode);
};

} // namespace Imagine
