#pragma once

#include <QColor>
#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QPointF>
#include <QRectF>
#include <QString>
#include <QStringList>
#include <QUuid>

namespace Imagine {

/**
 * Primary creative generation modes supported by Imagine Studio.
 */
enum class GenerationMode {
    Image,
    Comic,
    Manga
};

/**
 * Hardware memory & thermal protection presets for RTX 3050 (4 GB VRAM).
 */
enum class SafetyPreset {
    Rtx3050Strict,
    Rtx3050Balanced,
    Custom
};

/**
 * Strategy used to preserve visual identity across generations.
 */
enum class ConditioningMethod {
    Auto,
    IpAdapter,
    Img2ImgReference,
    SeedAndPromptOnly
};

/**
 * Supported multi-panel page layouts for Comic and Manga modes.
 */
enum class PageLayoutType {
    ComicGrid1,
    Grid2x2,
    Dynamic3Panel,
    Strip2x1,
    SingleSplash,
    Classic2x3,
    Grid3x3,
    Manga4Koma,
    MangaShonenSpread,
    WebtoonVertical
};

/**
 * Visual style for panel dialogue bubbles and SFX overlays.
 */
enum class BubbleStyle {
    SpeechOval,
    ShoutBurst,
    ThoughtCloud,
    NarratorBox,
    MangaSfx
};

inline QString modeToString(GenerationMode mode) {
    switch (mode) {
    case GenerationMode::Image: return QStringLiteral("image");
    case GenerationMode::Comic: return QStringLiteral("comic");
    case GenerationMode::Manga: return QStringLiteral("manga");
    }
    return QStringLiteral("image");
}

inline GenerationMode modeFromString(const QString& value) {
    const QString lower = value.trimmed().toLower();
    if (lower == QLatin1String("comic")) return GenerationMode::Comic;
    if (lower == QLatin1String("manga")) return GenerationMode::Manga;
    return GenerationMode::Image;
}

inline QString modeDisplayName(GenerationMode mode) {
    switch (mode) {
    case GenerationMode::Image: return QStringLiteral("Image");
    case GenerationMode::Comic: return QStringLiteral("Comic");
    case GenerationMode::Manga: return QStringLiteral("Manga");
    }
    return QStringLiteral("Image");
}

inline QString conditioningToString(ConditioningMethod method) {
    switch (method) {
    case ConditioningMethod::Auto: return QStringLiteral("auto");
    case ConditioningMethod::IpAdapter: return QStringLiteral("ip_adapter");
    case ConditioningMethod::Img2ImgReference: return QStringLiteral("img2img");
    case ConditioningMethod::SeedAndPromptOnly: return QStringLiteral("seed_prompt");
    }
    return QStringLiteral("auto");
}

inline ConditioningMethod conditioningFromString(const QString& value) {
    const QString lower = value.trimmed().toLower();
    if (lower == QLatin1String("ip_adapter")) return ConditioningMethod::IpAdapter;
    if (lower == QLatin1String("img2img")) return ConditioningMethod::Img2ImgReference;
    if (lower == QLatin1String("seed_prompt")) return ConditioningMethod::SeedAndPromptOnly;
    return ConditioningMethod::Auto;
}

inline QString layoutToString(PageLayoutType layout) {
    switch (layout) {
    case PageLayoutType::ComicGrid1: return QStringLiteral("grid_1");
    case PageLayoutType::SingleSplash: return QStringLiteral("single_splash");
    case PageLayoutType::Strip2x1: return QStringLiteral("strip_2x1");
    case PageLayoutType::Grid2x2: return QStringLiteral("grid_2x2");
    case PageLayoutType::Dynamic3Panel: return QStringLiteral("dynamic_3");
    case PageLayoutType::Classic2x3: return QStringLiteral("classic_2x3");
    case PageLayoutType::Grid3x3: return QStringLiteral("grid_3x3");
    case PageLayoutType::Manga4Koma: return QStringLiteral("manga_4koma");
    case PageLayoutType::MangaShonenSpread: return QStringLiteral("manga_shonen");
    case PageLayoutType::WebtoonVertical: return QStringLiteral("webtoon_vertical");
    }
    return QStringLiteral("grid_1");
}

inline PageLayoutType layoutFromString(const QString& value) {
    const QString lower = value.trimmed().toLower();
    if (lower == QLatin1String("grid_1")) return PageLayoutType::ComicGrid1;
    if (lower == QLatin1String("single_splash")) return PageLayoutType::SingleSplash;
    if (lower == QLatin1String("strip_2x1")) return PageLayoutType::Strip2x1;
    if (lower == QLatin1String("dynamic_3")) return PageLayoutType::Dynamic3Panel;
    if (lower == QLatin1String("classic_2x3")) return PageLayoutType::Classic2x3;
    if (lower == QLatin1String("grid_3x3")) return PageLayoutType::Grid3x3;
    if (lower == QLatin1String("manga_4koma")) return PageLayoutType::Manga4Koma;
    if (lower == QLatin1String("manga_shonen")) return PageLayoutType::MangaShonenSpread;
    if (lower == QLatin1String("webtoon_vertical")) return PageLayoutType::WebtoonVertical;
    if (lower == QLatin1String("grid_2x2")) return PageLayoutType::Grid2x2;
    return PageLayoutType::ComicGrid1;
}

inline QString bubbleStyleToString(BubbleStyle style) {
    switch (style) {
    case BubbleStyle::SpeechOval: return QStringLiteral("speech");
    case BubbleStyle::ShoutBurst: return QStringLiteral("shout");
    case BubbleStyle::ThoughtCloud: return QStringLiteral("thought");
    case BubbleStyle::NarratorBox: return QStringLiteral("narrator");
    case BubbleStyle::MangaSfx: return QStringLiteral("sfx");
    }
    return QStringLiteral("speech");
}

inline BubbleStyle bubbleStyleFromString(const QString& value) {
    const QString lower = value.trimmed().toLower();
    if (lower == QLatin1String("shout")) return BubbleStyle::ShoutBurst;
    if (lower == QLatin1String("thought")) return BubbleStyle::ThoughtCloud;
    if (lower == QLatin1String("narrator")) return BubbleStyle::NarratorBox;
    if (lower == QLatin1String("sfx")) return BubbleStyle::MangaSfx;
    return BubbleStyle::SpeechOval;
}

/**
 * Hardware safety configuration protecting 4 GB VRAM GPUs such as RTX 3050 Laptop.
 */
struct SafetySettings {
    SafetyPreset preset = SafetyPreset::Rtx3050Strict;
    QString backendDevice; // Auto-populated e.g. "Vulkan1"
    double maxVramGiB = 2.70;
    double maxRamGiB = 9.0;
    bool offloadToCpu = true;
    bool flashAttention = true;
    bool forceVaeTiling = true;
    int vaeTileSize = 256;
    int maxSafeWidth = 768;
    int maxSafeHeight = 768;
    bool autoSafeDownscale = true;
    int thermalPauseTempC = 83;
    int minFreeVramMiB = 400;
    int batchCooldownMs = 350;
    bool allowUnsafeOverrides = false;

    static SafetySettings rtx3050StrictDefaults() {
        return SafetySettings{};
    }

    static SafetySettings rtx3050BalancedDefaults() {
        SafetySettings s;
        s.preset = SafetyPreset::Rtx3050Balanced;
        s.maxVramGiB = 3.10;
        s.maxRamGiB = 11.0;
        s.maxSafeWidth = 896;
        s.maxSafeHeight = 896;
        s.minFreeVramMiB = 300;
        s.batchCooldownMs = 150;
        return s;
    }
};

/**
 * Live GPU & system RAM telemetry snapshot.
 */
struct HardwareTelemetry {
    bool nvidiaAvailable = false;
    QString gpuName = QStringLiteral("Detecting GPU...");
    int vramUsedMiB = 0;
    int vramTotalMiB = 0;
    int gpuTempC = 0;
    int gpuUtilPercent = 0;
    double ramUsedGiB = 0.0;
    double ramTotalGiB = 0.0;
    QString detectedVulkanDevice;
    QStringList detectedDevices;
    QString warningText;

    int vramFreeMiB() const {
        return qMax(0, vramTotalMiB - vramUsedMiB);
    }
};

/**
 * Persistent character card for maintaining consistent identity across Image, Comic, and Manga.
 */
struct CharacterProfile {
    QString id;
    QString name;
    QString role;
    QString appearanceDna;
    QString negativeDna;
    qint64 lockedSeed = 104729;
    bool lockSeed = true;
    bool derivePanelSeed = true;
    ConditioningMethod conditioning = ConditioningMethod::Auto;
    double referenceStrength = 0.65;
    QString referenceImagePath;
    QString loraName;
    double loraWeight = 0.75;
    QString preferredStyleNotes;

    static CharacterProfile createNew(const QString& name = QStringLiteral("New Character")) {
        CharacterProfile c;
        c.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        c.name = name;
        return c;
    }

    QJsonObject toJson() const {
        return QJsonObject{
            {QStringLiteral("id"), id},
            {QStringLiteral("name"), name},
            {QStringLiteral("role"), role},
            {QStringLiteral("appearanceDna"), appearanceDna},
            {QStringLiteral("negativeDna"), negativeDna},
            {QStringLiteral("lockedSeed"), static_cast<qint64>(lockedSeed)},
            {QStringLiteral("lockSeed"), lockSeed},
            {QStringLiteral("derivePanelSeed"), derivePanelSeed},
            {QStringLiteral("conditioning"), conditioningToString(conditioning)},
            {QStringLiteral("referenceStrength"), referenceStrength},
            {QStringLiteral("referenceImagePath"), referenceImagePath},
            {QStringLiteral("loraName"), loraName},
            {QStringLiteral("loraWeight"), loraWeight},
            {QStringLiteral("preferredStyleNotes"), preferredStyleNotes}
        };
    }

    static CharacterProfile fromJson(const QJsonObject& obj) {
        CharacterProfile c;
        c.id = obj.value(QStringLiteral("id")).toString();
        if (c.id.isEmpty()) c.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        c.name = obj.value(QStringLiteral("name")).toString(QStringLiteral("Unnamed"));
        c.role = obj.value(QStringLiteral("role")).toString();
        c.appearanceDna = obj.value(QStringLiteral("appearanceDna")).toString();
        c.negativeDna = obj.value(QStringLiteral("negativeDna")).toString();
        c.lockedSeed = static_cast<qint64>(obj.value(QStringLiteral("lockedSeed")).toDouble(104729));
        c.lockSeed = obj.value(QStringLiteral("lockSeed")).toBool(true);
        c.derivePanelSeed = obj.value(QStringLiteral("derivePanelSeed")).toBool(true);
        c.conditioning = conditioningFromString(obj.value(QStringLiteral("conditioning")).toString());
        c.referenceStrength = obj.value(QStringLiteral("referenceStrength")).toDouble(0.65);
        c.referenceImagePath = obj.value(QStringLiteral("referenceImagePath")).toString();
        c.loraName = obj.value(QStringLiteral("loraName")).toString();
        c.loraWeight = obj.value(QStringLiteral("loraWeight")).toDouble(0.75);
        c.preferredStyleNotes = obj.value(QStringLiteral("preferredStyleNotes")).toString();
        return c;
    }
};

/**
 * Editable speech bubble or SFX overlay placed on a Comic/Manga panel.
 */
struct SpeechBubble {
    QString id;
    QString text;
    BubbleStyle style = BubbleStyle::SpeechOval;
    QRectF normalizedRect = QRectF(0.08, 0.06, 0.56, 0.24);
    QPointF tailTarget = QPointF(0.42, 0.42);
    bool hasTail = true;
    int fontSizePt = 13;
    QColor fillColor = Qt::white;
    QColor textColor = Qt::black;

    static SpeechBubble createNew(const QString& text = QStringLiteral("Dialogue..."),
                                  BubbleStyle style = BubbleStyle::SpeechOval) {
        SpeechBubble b;
        b.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        b.text = text;
        b.style = style;
        if (style == BubbleStyle::NarratorBox) {
            b.fillColor = QColor(255, 244, 196);
            b.hasTail = false;
            b.normalizedRect = QRectF(0.05, 0.05, 0.72, 0.18);
        } else if (style == BubbleStyle::MangaSfx) {
            b.fillColor = Qt::transparent;
            b.textColor = QColor(20, 20, 20);
            b.hasTail = false;
            b.fontSizePt = 22;
            b.normalizedRect = QRectF(0.15, 0.15, 0.55, 0.24);
        }
        return b;
    }

    QJsonObject toJson() const {
        return QJsonObject{
            {QStringLiteral("id"), id},
            {QStringLiteral("text"), text},
            {QStringLiteral("style"), bubbleStyleToString(style)},
            {QStringLiteral("x"), normalizedRect.x()},
            {QStringLiteral("y"), normalizedRect.y()},
            {QStringLiteral("w"), normalizedRect.width()},
            {QStringLiteral("h"), normalizedRect.height()},
            {QStringLiteral("tailX"), tailTarget.x()},
            {QStringLiteral("tailY"), tailTarget.y()},
            {QStringLiteral("hasTail"), hasTail},
            {QStringLiteral("fontSizePt"), fontSizePt},
            {QStringLiteral("fillColor"), fillColor.name(QColor::HexArgb)},
            {QStringLiteral("textColor"), textColor.name(QColor::HexArgb)}
        };
    }

    static SpeechBubble fromJson(const QJsonObject& obj) {
        SpeechBubble b;
        b.id = obj.value(QStringLiteral("id")).toString();
        if (b.id.isEmpty()) b.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        b.text = obj.value(QStringLiteral("text")).toString();
        b.style = bubbleStyleFromString(obj.value(QStringLiteral("style")).toString());
        b.normalizedRect = QRectF(
            obj.value(QStringLiteral("x")).toDouble(0.08),
            obj.value(QStringLiteral("y")).toDouble(0.06),
            obj.value(QStringLiteral("w")).toDouble(0.56),
            obj.value(QStringLiteral("h")).toDouble(0.24));
        b.tailTarget = QPointF(
            obj.value(QStringLiteral("tailX")).toDouble(0.42),
            obj.value(QStringLiteral("tailY")).toDouble(0.42));
        b.hasTail = obj.value(QStringLiteral("hasTail")).toBool(true);
        b.fontSizePt = obj.value(QStringLiteral("fontSizePt")).toInt(13);
        b.fillColor = QColor(obj.value(QStringLiteral("fillColor")).toString(QStringLiteral("#ffffffff")));
        b.textColor = QColor(obj.value(QStringLiteral("textColor")).toString(QStringLiteral("#ff000000")));
        return b;
    }
};

/**
 * Single panel inside a Comic or Manga page.
 */
struct PanelItem {
    QString id;
    int index = 0;
    QString scenePrompt;
    QString cameraShot = QStringLiteral("Medium Shot");
    QStringList characterIds;
    QString imagePath;
    qint64 usedSeed = -1;
    QList<SpeechBubble> bubbles;

    static PanelItem createNew(int idx) {
        PanelItem p;
        p.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        p.index = idx;
        return p;
    }

    QJsonObject toJson() const {
        QJsonArray charsArr;
        for (const QString& cid : characterIds) charsArr.append(cid);
        QJsonArray bubbleArr;
        for (const SpeechBubble& b : bubbles) bubbleArr.append(b.toJson());
        return QJsonObject{
            {QStringLiteral("id"), id},
            {QStringLiteral("index"), index},
            {QStringLiteral("scenePrompt"), scenePrompt},
            {QStringLiteral("cameraShot"), cameraShot},
            {QStringLiteral("characterIds"), charsArr},
            {QStringLiteral("imagePath"), imagePath},
            {QStringLiteral("usedSeed"), static_cast<qint64>(usedSeed)},
            {QStringLiteral("bubbles"), bubbleArr}
        };
    }

    static PanelItem fromJson(const QJsonObject& obj) {
        PanelItem p;
        p.id = obj.value(QStringLiteral("id")).toString();
        if (p.id.isEmpty()) p.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        p.index = obj.value(QStringLiteral("index")).toInt(0);
        p.scenePrompt = obj.value(QStringLiteral("scenePrompt")).toString();
        p.cameraShot = obj.value(QStringLiteral("cameraShot")).toString(QStringLiteral("Medium Shot"));
        for (const QJsonValue& v : obj.value(QStringLiteral("characterIds")).toArray()) {
            p.characterIds.append(v.toString());
        }
        p.imagePath = obj.value(QStringLiteral("imagePath")).toString();
        p.usedSeed = static_cast<qint64>(obj.value(QStringLiteral("usedSeed")).toDouble(-1));
        for (const QJsonValue& v : obj.value(QStringLiteral("bubbles")).toArray()) {
            p.bubbles.append(SpeechBubble::fromJson(v.toObject()));
        }
        return p;
    }
};

/**
 * Full Comic or Manga page document composed of panels and dialogue bubbles.
 */
struct PageDocument {
    QString id;
    QString title = QStringLiteral("Page 1");
    GenerationMode mode = GenerationMode::Comic;
    PageLayoutType layout = PageLayoutType::ComicGrid1;
    bool rightToLeft = false;
    int pageWidthPx = 1400;
    int pageHeightPx = 1980;
    int gutterPx = 24;
    int borderPx = 4;
    QColor pageBackground = Qt::white;
    QList<PanelItem> panels;

    static PageDocument createNew(GenerationMode mode, int pageNumber = 1) {
        PageDocument page;
        page.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        page.mode = mode;
        page.title = QStringLiteral("Page %1").arg(pageNumber);
        page.rightToLeft = (mode == GenerationMode::Manga);
        page.layout = PageLayoutType::ComicGrid1;
        const int count = 4;
        for (int i = 0; i < count; ++i) {
            page.panels.append(PanelItem::createNew(i));
        }
        return page;
    }

    QJsonObject toJson() const {
        QJsonArray panelArr;
        for (const PanelItem& p : panels) panelArr.append(p.toJson());
        return QJsonObject{
            {QStringLiteral("id"), id},
            {QStringLiteral("title"), title},
            {QStringLiteral("mode"), modeToString(mode)},
            {QStringLiteral("layout"), layoutToString(layout)},
            {QStringLiteral("rightToLeft"), rightToLeft},
            {QStringLiteral("pageWidthPx"), pageWidthPx},
            {QStringLiteral("pageHeightPx"), pageHeightPx},
            {QStringLiteral("gutterPx"), gutterPx},
            {QStringLiteral("borderPx"), borderPx},
            {QStringLiteral("pageBackground"), pageBackground.name(QColor::HexArgb)},
            {QStringLiteral("panels"), panelArr}
        };
    }

    static PageDocument fromJson(const QJsonObject& obj) {
        PageDocument page;
        page.id = obj.value(QStringLiteral("id")).toString();
        if (page.id.isEmpty()) page.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        page.title = obj.value(QStringLiteral("title")).toString(QStringLiteral("Page 1"));
        page.mode = modeFromString(obj.value(QStringLiteral("mode")).toString());
        page.layout = layoutFromString(obj.value(QStringLiteral("layout")).toString());
        page.rightToLeft = obj.value(QStringLiteral("rightToLeft")).toBool(page.mode == GenerationMode::Manga);
        page.pageWidthPx = obj.value(QStringLiteral("pageWidthPx")).toInt(1400);
        page.pageHeightPx = obj.value(QStringLiteral("pageHeightPx")).toInt(1980);
        page.gutterPx = obj.value(QStringLiteral("gutterPx")).toInt(24);
        page.borderPx = obj.value(QStringLiteral("borderPx")).toInt(4);
        page.pageBackground = QColor(obj.value(QStringLiteral("pageBackground")).toString(QStringLiteral("#ffffffff")));
        for (const QJsonValue& v : obj.value(QStringLiteral("panels")).toArray()) {
            page.panels.append(PanelItem::fromJson(v.toObject()));
        }
        return page;
    }
};

/**
 * Full specification for one queued AI generation job.
 */
struct GenerationRequest {
    QString jobId;
    QString label;
    GenerationMode mode = GenerationMode::Image;
    QString prompt;
    QString negativePrompt;
    QString stylePreset;
    QString cameraShot;
    QStringList characterIds;

    int width = 512;
    int height = 512;
    int steps = 20;
    double cfgScale = 7.0;
    qint64 seed = -1;
    QString sampler = QStringLiteral("euler_a");
    QString scheduler = QStringLiteral("karras");
    int batchCount = 1;
    bool endlessLoop = false;

    bool enableMangaBwFilter = false;
    double mangaScreentoneStrength = 0.55;
    bool enableComicInkFilter = false;

    QString initImagePath;
    double initStrength = 0.65;
    QString ipAdapterImagePath;
    double ipAdapterStrength = 0.65;

    QString loraName;
    double loraWeight = 0.75;
    QString modelId;
    QString recipeId;

    QString targetPageId;
    QString targetPanelId;
    int panelIndex = 0;

    bool saveAsCharacterRef = false;
    QString targetCharacterId;
};

/**
 * Metadata for a completed output saved to disk.
 */
struct GeneratedArtifact {
    QString id;
    QString filePath;
    GenerationMode mode = GenerationMode::Image;
    QString prompt;
    QStringList characterIds;
    qint64 seed = -1;
    int width = 512;
    int height = 512;
    QString createdAtIso;

    QJsonObject toJson() const {
        QJsonArray chars;
        for (const QString& c : characterIds) chars.append(c);
        return QJsonObject{
            {QStringLiteral("id"), id},
            {QStringLiteral("filePath"), filePath},
            {QStringLiteral("mode"), modeToString(mode)},
            {QStringLiteral("prompt"), prompt},
            {QStringLiteral("characterIds"), chars},
            {QStringLiteral("seed"), static_cast<qint64>(seed)},
            {QStringLiteral("width"), width},
            {QStringLiteral("height"), height},
            {QStringLiteral("createdAtIso"), createdAtIso}
        };
    }

    static GeneratedArtifact fromJson(const QJsonObject& obj) {
        GeneratedArtifact a;
        a.id = obj.value(QStringLiteral("id")).toString();
        a.filePath = obj.value(QStringLiteral("filePath")).toString();
        a.mode = modeFromString(obj.value(QStringLiteral("mode")).toString());
        a.prompt = obj.value(QStringLiteral("prompt")).toString();
        for (const QJsonValue& v : obj.value(QStringLiteral("characterIds")).toArray()) {
            a.characterIds.append(v.toString());
        }
        a.seed = static_cast<qint64>(obj.value(QStringLiteral("seed")).toDouble(-1));
        a.width = obj.value(QStringLiteral("width")).toInt(512);
        a.height = obj.value(QStringLiteral("height")).toInt(512);
        a.createdAtIso = obj.value(QStringLiteral("createdAtIso")).toString();
        return a;
    }
};

} // namespace Imagine
