#include <QtTest/QtTest>

#include "core/CharacterManager.h"
#include "core/GpuSafetyMonitor.h"
#include "core/MangaPostProcessor.h"
#include "core/PageCompositor.h"
#include "core/ProjectSerializer.h"
#include "core/PromptComposer.h"
#include "core/StoryBeatPlanner.h"

#include <QTemporaryDir>

using namespace Imagine;

class ImagineTests : public QObject {
    Q_OBJECT

private slots:
    void testNvidiaSmiParsing() {
        HardwareTelemetry t;
        const bool ok = GpuSafetyMonitor::parseNvidiaSmiCsv(
            QStringLiteral("NVIDIA GeForce RTX 3050 Laptop GPU, 1450, 4096, 61, 42"),
            t);
        QVERIFY(ok);
        QVERIFY(t.nvidiaAvailable);
        QCOMPARE(t.vramUsedMiB, 1450);
        QCOMPARE(t.vramTotalMiB, 4096);
        QCOMPARE(t.vramFreeMiB(), 2646);
        QCOMPARE(t.gpuTempC, 61);
        QCOMPARE(t.gpuUtilPercent, 42);
    }

    void testPreferNvidiaOverIntelVulkan() {
        const QString devOut = QStringLiteral(
            "Vulkan0\tIntel(R) UHD Graphics\n"
            "Vulkan1\tNVIDIA GeForce RTX 3050 Laptop GPU\n"
            "CPU\t11th Gen Intel(R) Core(TM) i7-11800H\n");
        QStringList all;
        const QString id = GpuSafetyMonitor::detectPreferredNvidiaVulkanId(devOut, &all);
        QCOMPARE(id, QStringLiteral("vulkan1"));
        QCOMPARE(all.size(), 3);
    }

    void testRtx3050SafeDimensionGuard() {
        const SafetySettings strict = SafetySettings::rtx3050StrictDefaults();
        const SafeDimensionPlan plan = GpuSafetyMonitor::planSafeDimensions(1536, 1024, strict);
        QVERIFY(plan.width <= strict.maxSafeWidth);
        QVERIFY(plan.height <= strict.maxSafeHeight);
        QVERIFY(plan.useVaeTiling);
        QVERIFY(plan.enableHiresPass);
        QVERIFY(plan.hiresScale <= 1.5);
        QVERIFY(!plan.notice.isEmpty());
    }

    void testConsistentCharacterPromptComposition() {
        CharacterProfile hero = CharacterProfile::createNew(QStringLiteral("Kael"));
        hero.appearanceDna = QStringLiteral("navy hair, amber eyes, crimson scarf");
        hero.negativeDna = QStringLiteral("blonde hair");
        hero.lockedSeed = 428190;
        hero.lockSeed = true;
        hero.derivePanelSeed = true;

        GenerationRequest req;
        req.mode = GenerationMode::Manga;
        req.prompt = QStringLiteral("standing on rainy rooftop");
        req.stylePreset = QStringLiteral("Shonen Dynamic Ink (B&W)");
        req.cameraShot = QStringLiteral("Low-Angle Hero Shot");
        req.panelIndex = 3;

        const ComposedPrompt cp = PromptComposer::compose(req, {hero}, false, 0);
        QVERIFY(cp.positivePrompt.contains(QStringLiteral("navy hair, amber eyes, crimson scarf")));
        QVERIFY(cp.positivePrompt.contains(QStringLiteral("Low-Angle Hero Shot")));
        QVERIFY(cp.positivePrompt.contains(QStringLiteral("Japanese shonen manga")));
        QVERIFY(cp.negativePrompt.contains(QStringLiteral("blonde hair")));
        QCOMPARE(cp.resolvedSeed, static_cast<qint64>(428193));
    }

    void testMangaRtlAndComicLtrPanelOrder() {
        PageDocument comic = PageDocument::createNew(GenerationMode::Comic, 1);
        comic.layout = PageLayoutType::Grid2x2;
        comic.rightToLeft = false;
        const QList<QRectF> ltr = PageCompositor::computePanelRects(comic);
        QCOMPARE(ltr.size(), 4);
        QVERIFY(ltr[0].left() < ltr[1].left());

        PageDocument manga = comic;
        manga.mode = GenerationMode::Manga;
        manga.rightToLeft = true;
        const QList<QRectF> rtl = PageCompositor::computePanelRects(manga);
        QCOMPARE(rtl.size(), 4);
        QVERIFY(rtl[0].left() > rtl[1].left()); // Panel 1 top-right in RTL Manga
    }

    void testMangaScreentoneAndExport() {
        QImage src(128, 128, QImage::Format_RGB32);
        src.fill(QColor(135, 110, 95));
        const QImage manga = MangaPostProcessor::toMangaScreentone(src, {});
        QCOMPARE(manga.size(), QSize(128, 128));
        // Verify monochrome pixels (R == G == B)
        const QRgb px = manga.pixel(40, 40);
        QCOMPARE(qRed(px), qGreen(px));
        QCOMPARE(qGreen(px), qBlue(px));

        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        PageDocument page = PageDocument::createNew(GenerationMode::Manga, 1);
        const QString pngPath = tmp.filePath(QStringLiteral("manga_page.png"));
        const QString pdfPath = tmp.filePath(QStringLiteral("manga_issue.pdf"));
        QVERIFY(PageCompositor::exportPageToImage(page, pngPath));
        QVERIFY(PageCompositor::exportPagesToPdf({page}, pdfPath));
        QVERIFY(QFileInfo::exists(pngPath));
        QVERIFY(QFileInfo::exists(pdfPath));
    }

    void testCharacterVaultPersistence() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        CharacterManager mgr(tmp.path());
        QVERIFY(mgr.load());
        // Must start completely empty with zero pre-seeded sample characters
        QVERIFY(mgr.characters().isEmpty());

        CharacterProfile added = CharacterProfile::createNew(QStringLiteral("Akira"));
        added.appearanceDna = QStringLiteral("white hoodie, visor");
        const QString id = mgr.upsertCharacter(added);

        CharacterManager reloaded(tmp.path());
        QVERIFY(reloaded.load());
        const CharacterProfile found = reloaded.findById(id);
        QCOMPARE(found.name, QStringLiteral("Akira"));
        QCOMPARE(found.appearanceDna, QStringLiteral("white hoodie, visor"));
    }

    void testStoryBeatPlannerAndGrid1() {
        const auto beats = StoryBeatPlanner::planPanels(
            QStringLiteral("detective dog chases cyborg"),
            QStringLiteral("rain, shiba"),
            4,
            GenerationMode::Comic);
        QCOMPARE(beats.size(), 4);
        QVERIFY(beats[0].scenePrompt.contains(QStringLiteral("detective dog")));
        QVERIFY(beats[0].scenePrompt.contains(QStringLiteral("rain, shiba")));
        QVERIFY(beats[0].scenePrompt != beats[1].scenePrompt);

        PageDocument p = PageDocument::createNew(GenerationMode::Comic, 1);
        QCOMPARE(p.layout, PageLayoutType::ComicGrid1);
        const auto rects = PageCompositor::computePanelRects(p);
        QCOMPARE(rects.size(), 4);
        QVERIFY(rects[0].height() < rects[2].height());
        QVERIFY(rects[1].height() > rects[3].height());
    }
};

QTEST_MAIN(ImagineTests)
#include "ImagineTests.moc"
