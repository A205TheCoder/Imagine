#pragma once

#include "core/Types.h"

#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QWidget>

namespace Imagine {

/**
 * Clean Start Screen letting the user begin a New Image, Comic, or Manga project
 * or open an existing saved project from C:\Imagine\projects.
 */
class StartPageWidget : public QWidget {
    Q_OBJECT
public:
    explicit StartPageWidget(const QString& projectsDir, QWidget* parent = nullptr);

    void refreshRecentProjects();
    void updateStatusSummary(const QString& modelSummary, const QString& gpuSummary, bool hasModel);

signals:
    void newProjectRequested(Imagine::GenerationMode mode);
    void openProjectFileRequested(const QString& filePath);
    void openProjectDialogRequested();
    void openModelsRequested();
    void openSettingsRequested();

private:
    QPushButton* createProjectCard(const QString& title,
                                   const QString& subtitle,
                                   const QString& badge,
                                   const QString& accentHex,
                                   GenerationMode mode);

    QString m_projectsDir;
    QLabel* m_modelBadge = nullptr;
    QLabel* m_gpuBadge = nullptr;
    QListWidget* m_recentList = nullptr;
};

} // namespace Imagine
