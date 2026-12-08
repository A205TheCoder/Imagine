#pragma once

#include "core/Types.h"

#include <QComboBox>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QWidget>

namespace Imagine {

/**
 * Unlimited disk-backed local output gallery with mode filtering, preview,
 * seed reuse, Comic/Manga panel assignment, and Character Reference binding.
 */
class GalleryWidget : public QWidget {
    Q_OBJECT
public:
    explicit GalleryWidget(const QString& outputsDir, QWidget* parent = nullptr);

    void setArtifacts(const QList<GeneratedArtifact>& artifacts);
    void appendArtifact(const GeneratedArtifact& artifact);
    const QList<GeneratedArtifact>& artifacts() const { return m_artifacts; }

signals:
    void sendToSelectedPanelRequested(const QString& imagePath, qint64 seed);
    void setAsCharacterReferenceRequested(const QString& imagePath, qint64 seed);
    void reuseSeedRequested(qint64 seed);

private slots:
    void rebuildView();
    void onItemSelected();

private:
    QString m_outputsDir;
    QList<GeneratedArtifact> m_artifacts;

    QComboBox* m_filterCombo = nullptr;
    QLabel* m_countLabel = nullptr;
    QListWidget* m_list = nullptr;
    QLabel* m_previewLabel = nullptr;
    QLabel* m_metaLabel = nullptr;
    QPushButton* m_sendPanelBtn = nullptr;
    QPushButton* m_setCharRefBtn = nullptr;
    QPushButton* m_reuseSeedBtn = nullptr;
};

} // namespace Imagine
