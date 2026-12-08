#include "ProjectSerializer.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace Imagine {

bool ProjectSerializer::saveProject(const QString& filePath,
                                    const QString& projectName,
                                    const QList<PageDocument>& pages) {
    QDir().mkpath(QFileInfo(filePath).absolutePath());
    QJsonArray pagesArr;
    for (const PageDocument& page : pages) {
        pagesArr.append(page.toJson());
    }
    QJsonObject root;
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("projectName"), projectName);
    root.insert(QStringLiteral("pages"), pagesArr);

    QFile f(filePath);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return true;
}

bool ProjectSerializer::loadProject(const QString& filePath,
                                    QString& outProjectName,
                                    QList<PageDocument>& outPages) {
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly)) return false;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) return false;

    const QJsonObject root = doc.object();
    outProjectName = root.value(QStringLiteral("projectName")).toString(QStringLiteral("Untitled Story"));
    outPages.clear();
    for (const QJsonValue& val : root.value(QStringLiteral("pages")).toArray()) {
        if (val.isObject()) {
            outPages.append(PageDocument::fromJson(val.toObject()));
        }
    }
    return !outPages.isEmpty();
}

bool ProjectSerializer::saveGalleryIndex(const QString& indexFilePath,
                                         const QList<GeneratedArtifact>& artifacts) {
    QDir().mkpath(QFileInfo(indexFilePath).absolutePath());
    QJsonArray arr;
    for (const GeneratedArtifact& a : artifacts) {
        arr.append(a.toJson());
    }
    QJsonObject root;
    root.insert(QStringLiteral("version"), 1);
    root.insert(QStringLiteral("artifacts"), arr);

    QFile f(indexFilePath);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return true;
}

QList<GeneratedArtifact> ProjectSerializer::loadGalleryIndex(const QString& indexFilePath) {
    QList<GeneratedArtifact> items;
    QFile f(indexFilePath);
    if (!f.open(QIODevice::ReadOnly)) return items;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) return items;

    for (const QJsonValue& v : doc.object().value(QStringLiteral("artifacts")).toArray()) {
        if (v.isObject()) {
            items.append(GeneratedArtifact::fromJson(v.toObject()));
        }
    }
    return items;
}

} // namespace Imagine
