#pragma once

#include "Types.h"
#include <QObject>

namespace Imagine {

/**
 * Manages persistent CharacterProfiles stored on disk in JSON for consistent
 * multi-panel character identity across Image, Comic, and Manga sessions.
 */
class CharacterManager : public QObject {
    Q_OBJECT
public:
    explicit CharacterManager(const QString& storageDir, QObject* parent = nullptr);

    bool load();
    bool save() const;

    const QList<CharacterProfile>& characters() const { return m_characters; }
    CharacterProfile findById(const QString& id) const;
    QList<CharacterProfile> findByIds(const QStringList& ids) const;

    QString upsertCharacter(const CharacterProfile& profile);
    bool removeCharacter(const QString& id);
    bool attachReferenceImage(const QString& characterId, const QString& imagePath, qint64 seedUsed);

    QString storageDirectory() const { return m_storageDir; }

signals:
    void charactersChanged();

private:
    QString jsonFilePath() const;
    void seedDefaultTemplatesIfEmpty();

    QString m_storageDir;
    QList<CharacterProfile> m_characters;
};

} // namespace Imagine
