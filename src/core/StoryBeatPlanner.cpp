#include "StoryBeatPlanner.h"

#include <QRegularExpression>

namespace Imagine {

QList<PlannedPanelBeat> StoryBeatPlanner::planPanels(const QString& storyPrompt,
                                                     const QString& extraStylePrompt,
                                                     int panelCount,
                                                     GenerationMode mode) {
    QList<PlannedPanelBeat> beats;
    if (panelCount <= 0) return beats;

    const QString cleanStory = storyPrompt.trimmed();
    const QString cleanExtra = extraStylePrompt.trimmed();

    // Check if the user provided explicit line-by-line or semicolon-separated panel beats
    const QStringList rawSegments = cleanStory.split(QRegularExpression(QStringLiteral("[\r\n;]+")),
                                                     Qt::SkipEmptyParts);
    QStringList userBeats;
    for (const QString& s : rawSegments) {
        const QString t = s.trimmed();
        if (!t.isEmpty()) userBeats.append(t);
    }

    struct BeatTemplate {
        const char* shot;
        const char* direction;
    };
    static const BeatTemplate kTemplates[] = {
        {"Wide Establishing Shot", "opening scene establishing the setting and atmosphere"},
        {"Medium Shot", "character action and reaction in motion"},
        {"Close-Up Portrait", "dramatic close-up focus on expression and tension"},
        {"Dynamic Dutch Angle Action", "climactic turning point with energetic composition"},
        {"Low-Angle Hero Shot", "dramatic reveal or aftermath"},
        {"Over-the-Shoulder Shot", "dialogue confrontation and perspective"}
    };

    for (int i = 0; i < panelCount; ++i) {
        PlannedPanelBeat beat;
        beat.panelIndex = i;
        const BeatTemplate& tmpl = kTemplates[i % 6];
        beat.cameraShot = QString::fromUtf8(tmpl.shot);

        QString core;
        if (userBeats.size() > 1) {
            core = userBeats[qMin(i, userBeats.size() - 1)];
        } else if (!cleanStory.isEmpty()) {
            core = QStringLiteral("%1, panel %2 of %3 (%4)")
                       .arg(cleanStory)
                       .arg(i + 1)
                       .arg(panelCount)
                       .arg(QString::fromUtf8(tmpl.direction));
        } else {
            core = QStringLiteral("%1 story panel %2")
                       .arg(modeDisplayName(mode))
                       .arg(i + 1);
        }

        if (!cleanExtra.isEmpty()) {
            core += QStringLiteral(", ") + cleanExtra;
        }
        beat.scenePrompt = core;
        beats.append(beat);
    }
    return beats;
}

} // namespace Imagine
