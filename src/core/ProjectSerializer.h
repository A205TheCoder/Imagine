#pragma once

#include "Types.h"
#include <QList>

namespace Imagine {

/**
 * Serializes multi-page Comic/Manga projects and the unlimited local gallery index.
 */
class ProjectSerializer {
public:
    static bool saveProject(const QString& filePath,
                            const QString& projectName,
                            const QList<PageDocument>& pages);

    static bool loadProject(const QString& filePath,
                            QString& outProjectName,
                            QList<PageDocument>& outPages);

    static bool saveGalleryIndex(const QString& indexFilePath,
                                 const QList<GeneratedArtifact>& artifacts);

    static QList<GeneratedArtifact> loadGalleryIndex(const QString& indexFilePath);
};

} // namespace Imagine
