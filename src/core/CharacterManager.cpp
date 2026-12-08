#include "CharacterManager.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>

namespace Imagine {

CharacterManager::CharacterManager(const QString& storageDir, QObject* parent)
    : QObject(parent), m_storageDir(storageDir) {
    QDir().mkpath(m_storageDir);
}

QString CharacterManager::jsonFilePath() const {
    return QDir(m_storageDir).filePath(QStringLiteral("characters.json"));
}

bool CharacterManager::load() {
    QFile f(jsonFilePath());
    if (!f.exists()) {
        m_characters.clear();
        emit charactersChanged();
        return true;
    }
    if (!f.open(QIODevice::ReadOnly)) {
        return false;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) return false;

    m_characters.clear();
    const QJsonArray arr = doc.object().value(QStringLiteral("characters")).toArray();
    for (const QJsonValue& val : arr) {
        if (val.isObject()) {
            m_characters.append(CharacterProfile::fromJson(val.toObject()));
        }
    }
    emit charactersChanged();
    return true;
}

bool CharacterManager::save() const {
    QDir().mkpath(m_storageDir);
    QJsonArray arr;
    for (const CharacterProfile& ch : m_characters) {
        arr.append(ch.toJson());
    }
    QJsonObject root;
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("characters"), arr);

    QFile f(jsonFilePath());
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return true;
}

CharacterProfile CharacterManager::findById(const QString& id) const {
    for (const CharacterProfile& ch : m_characters) {
        if (ch.id == id) return ch;
    }
    return CharacterProfile{};
}

QList<CharacterProfile> CharacterManager::findByIds(const QStringList& ids) const {
    QList<CharacterProfile> result;
    for (const QString& id : ids) {
        for (const CharacterProfile& ch : m_characters) {
            if (ch.id == id) {
                result.append(ch);
                break;
            }
        }
    }
    return result;
}

QString CharacterManager::upsertCharacter(const CharacterProfile& profile) {
    CharacterProfile copy = profile;
    if (copy.id.isEmpty()) {
        copy.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    }
    bool updated = false;
    for (int i = 0; i < m_characters.size(); ++i) {
        if (m_characters[i].id == copy.id) {
            m_characters[i] = copy;
            updated = true;
            break;
        }
    }
    if (!updated) {
        m_characters.append(copy);
    }
    save();
    emit charactersChanged();
    return copy.id;
}

bool CharacterManager::removeCharacter(const QString& id) {
    for (int i = 0; i < m_characters.size(); ++i) {
        if (m_characters[i].id == id) {
            m_characters.removeAt(i);
            save();
            emit charactersChanged();
            return true;
        }
    }
    return false;
}

bool CharacterManager::attachReferenceImage(const QString& characterId, const QString& imagePath, qint64 seedUsed) {
    for (int i = 0; i < m_characters.size(); ++i) {
        if (m_characters[i].id == characterId) {
            // Copy reference into characters/refs/ so it remains safe even if outputs are moved
            const QString refsDir = QDir(m_storageDir).filePath(QStringLiteral("refs"));
            QDir().mkpath(refsDir);
            const QFileInfo fi(imagePath);
            const QString ext = fi.suffix().isEmpty() ? QStringLiteral("png") : fi.suffix();
            const QString destPath = QDir(refsDir).filePath(QStringLiteral("%1.%2").arg(characterId, ext));
            if (QFileInfo::exists(imagePath)) {
                if (QFileInfo(imagePath).canonicalFilePath() != QFileInfo(destPath).canonicalFilePath()) {
                    QFile::remove(destPath);
                    QFile::copy(imagePath, destPath);
                }
                m_characters[i].referenceImagePath = destPath;
            } else {
                m_characters[i].referenceImagePath = imagePath;
            }
            if (seedUsed >= 0) {
                m_characters[i].lockedSeed = seedUsed;
                m_characters[i].lockSeed = true;
            }
            save();
            emit charactersChanged();
            return true;
        }
    }
    return false;
}

void CharacterManager::seedDefaultTemplatesIfEmpty() {
    // Intentionally left empty: users start with a blank Character Vault
    // and add only their own custom characters.
}

} // namespace Imagine
