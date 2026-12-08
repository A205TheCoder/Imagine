#include "PromptComposer.h"

#include <QFileInfo>

namespace Imagine {

QList<StylePresetInfo> PromptComposer::presetsForMode(GenerationMode mode) {
    switch (mode) {
    case GenerationMode::Image:
        return {
            {QStringLiteral("Cinematic Concept Art"),
             QStringLiteral("masterpiece, highly detailed concept art, dramatic volumetric lighting, rich color grading, crisp focus"),
             QStringLiteral("blurry, lowres, deformed, bad anatomy, extra limbs, watermark, signature"),
             false},
            {QStringLiteral("Photorealistic Studio"),
             QStringLiteral("photorealistic, 85mm lens, studio rim lighting, sharp skin texture, natural depth of field, high detail"),
             QStringLiteral("cartoon, anime, painting, plastic skin, blurry, distorted, extra fingers, watermark"),
             false},
            {QStringLiteral("Anime Key Visual"),
             QStringLiteral("anime key visual illustration, clean cel shading, expressive eyes, vibrant atmospheric lighting, sharp lineart"),
             QStringLiteral("3d render, photorealistic, muddy colors, lowres, deformed, bad hands, watermark"),
             false},
            {QStringLiteral("Painterly Fantasy"),
             QStringLiteral("digital oil painting, epic fantasy illustration, painterly brushwork, rich textures, atmospheric perspective"),
             QStringLiteral("flat vector, lowres, amateur sketch, bad anatomy, text, watermark"),
             false},
            {QStringLiteral("Character Turnaround Sheet"),
             QStringLiteral("clean character design reference portrait, neutral background, clear facial features, full outfit details, studio lighting, consistent proportions"),
             QStringLiteral("busy background, cropped face, blurry, deformed, multiple people, text, watermark"),
             false}
        };
    case GenerationMode::Comic:
        return {
            {QStringLiteral("American (1950)"),
             QStringLiteral("vintage 1950s American comic book art, clean black ink outlines, halftone dot texture, expressive retro comic colors"),
             QStringLiteral("photorealistic, 3d render, blurry, speech bubble text, watermark, deformed"),
             false},
            {QStringLiteral("American (Modern)"),
             QStringLiteral("modern American comic book art, bold clean black ink outlines, dynamic cel shading, vibrant comic coloring, graphic novel panel"),
             QStringLiteral("photorealistic, 3d render, blurry, muddy colors, speech bubble text, watermark, deformed"),
             false},
            {QStringLiteral("Franco-Belgian Ligne Claire"),
             QStringLiteral("ligne claire European comic style, crisp uniform ink lines, flat clear colors, detailed architectural background, clean composition"),
             QStringLiteral("photorealistic, messy sketch, dark muddy shading, blurry, text bubbles, watermark"),
             false},
            {QStringLiteral("Noir Graphic Novel"),
             QStringLiteral("noir graphic novel illustration, high contrast chiaroscuro ink shadows, dramatic rain-slick lighting, muted palette with selective color accent"),
             QStringLiteral("bright pastel, cute chibi, blurry, speech bubble, watermark, lowres"),
             false},
            {QStringLiteral("Retro 90s Halftone Comic"),
             QStringLiteral("classic 1990s superhero comic art, crosshatching, halftone dot shading, energetic ink lines, bold primary colors"),
             QStringLiteral("photorealistic, 3d cgi, blurry, speech bubbles, text, watermark"),
             false},
            {QStringLiteral("Vibrant Indie Watercolor Comic"),
             QStringLiteral("indie graphic novel watercolor and ink illustration, expressive linework, soft translucent washes, warm storytelling lighting"),
             QStringLiteral("3d render, harsh neon, deformed anatomy, speech bubble, watermark"),
             false}
        };
    case GenerationMode::Manga:
        return {
            {QStringLiteral("Shonen Dynamic Ink (B&W)"),
             QStringLiteral("Japanese shonen manga illustration, monochrome black and white ink, crisp G-pen lineart, dynamic speed lines, screentone shading, dramatic contrast"),
             QStringLiteral("full color, photorealistic, 3d render, blurry, speech bubbles, English text, watermark, deformed"),
             true},
            {QStringLiteral("Seinen Detailed Hatching"),
             QStringLiteral("Japanese seinen manga art, intricate crosshatching, detailed ink shading, dramatic monochrome tones, cinematic framing"),
             QStringLiteral("full color, chibi, blurry, text, speech bubble, watermark, lowres"),
             true},
            {QStringLiteral("Shoujo Delicate Lineart"),
             QStringLiteral("Japanese shoujo manga illustration, delicate fine ink linework, expressive sparkling eyes, soft monochrome screentones, emotional atmosphere"),
             QStringLiteral("full color, bulky, photorealistic, 3d, blurry, speech bubble, watermark"),
             true},
            {QStringLiteral("4-Koma Chibi Gag"),
             QStringLiteral("Japanese 4-koma manga style, clean bold ink outlines, expressive anime characters, light monochrome screentone, simple background"),
             QStringLiteral("photorealistic, hyperdetailed dark horror, blurry, speech bubble, text, watermark"),
             true},
            {QStringLiteral("Full-Color Webtoon / LN Cover"),
             QStringLiteral("high quality Japanese light novel illustration, full color anime manga art, glossy cel shading, crisp lineart, vibrant atmospheric lighting"),
             QStringLiteral("monochrome, photorealistic, 3d cgi, blurry, speech bubble, text, watermark"),
             false}
        };
    }
    return {};
}

QStringList PromptComposer::cameraShotPresets() {
    return {
        QStringLiteral("Default Framing"),
        QStringLiteral("Wide Establishing Shot"),
        QStringLiteral("Medium Shot"),
        QStringLiteral("Close-Up Portrait"),
        QStringLiteral("Extreme Close-Up Eyes"),
        QStringLiteral("Over-the-Shoulder Shot"),
        QStringLiteral("Low-Angle Hero Shot"),
        QStringLiteral("High Bird's-Eye View"),
        QStringLiteral("Dynamic Dutch Angle Action")
    };
}

ComposedPrompt PromptComposer::compose(const GenerationRequest& request,
                                       const QList<CharacterProfile>& activeCharacters,
                                       bool ipAdapterModelAvailable,
                                       int iterationOffset) {
    ComposedPrompt out;
    out.ipAdapterStrength = request.ipAdapterStrength;
    out.initStrength = request.initStrength;
    out.loraName = request.loraName;
    out.loraWeight = request.loraWeight;

    QStringList positiveParts;
    QStringList negativeParts;

    // 1. Character DNA anchoring at the front of the prompt keeps identity traits prioritized.
    QStringList charAnchorTokens;
    const CharacterProfile* primaryCharacter = nullptr;

    for (const CharacterProfile& ch : activeCharacters) {
        if (!primaryCharacter) primaryCharacter = &ch;
        out.activeCharacterNames.append(ch.name);

        QStringList chunk;
        if (!ch.name.trimmed().isEmpty()) {
            chunk << QStringLiteral("(%1:1.15)").arg(ch.name.trimmed());
        }
        if (!ch.appearanceDna.trimmed().isEmpty()) {
            chunk << QStringLiteral("(%1:1.2)").arg(ch.appearanceDna.trimmed());
        }
        if (!ch.preferredStyleNotes.trimmed().isEmpty()) {
            chunk << ch.preferredStyleNotes.trimmed();
        }
        if (!chunk.isEmpty()) {
            charAnchorTokens << chunk.join(QStringLiteral(", "));
        }
        if (!ch.negativeDna.trimmed().isEmpty()) {
            negativeParts << ch.negativeDna.trimmed();
        }
    }
    if (!charAnchorTokens.isEmpty()) {
        if (activeCharacters.size() > 1) {
            positiveParts << QStringLiteral("%1 characters together").arg(activeCharacters.size());
        }
        positiveParts << charAnchorTokens.join(QStringLiteral(", "));
    }

    // 2. Camera framing cue for Comic/Manga panels or shots
    if (!request.cameraShot.trimmed().isEmpty()
        && request.cameraShot != QLatin1String("Default Framing")) {
        positiveParts << request.cameraShot.trimmed();
    }

    // 3. User scene/subject prompt
    if (!request.prompt.trimmed().isEmpty()) {
        positiveParts << request.prompt.trimmed();
    }

    // 4. Mode & style preset suffix
    const auto presets = presetsForMode(request.mode);
    for (const auto& preset : presets) {
        if (preset.name == request.stylePreset) {
            if (!preset.positiveSuffix.isEmpty()) positiveParts << preset.positiveSuffix;
            if (!preset.negativeSuffix.isEmpty()) negativeParts << preset.negativeSuffix;
            break;
        }
    }

    // 5. User negative prompt
    if (!request.negativePrompt.trimmed().isEmpty()) {
        negativeParts << request.negativePrompt.trimmed();
    } else if (negativeParts.isEmpty()) {
        negativeParts << QStringLiteral("lowres, blurry, bad anatomy, deformed, watermark, signature");
    }

    out.positivePrompt = positiveParts.join(QStringLiteral(", "));
    out.negativePrompt = negativeParts.join(QStringLiteral(", "));

    // 6. Seed & visual reference conditioning resolution
    if (request.seed >= 0) {
        out.resolvedSeed = request.seed + iterationOffset;
    } else if (primaryCharacter && primaryCharacter->lockSeed && primaryCharacter->lockedSeed >= 0) {
        // Keep base identity locked; optionally add small deterministic offset per panel so pose varies
        const qint64 stepDelta = primaryCharacter->derivePanelSeed
                                     ? static_cast<qint64>(request.panelIndex + iterationOffset)
                                     : 0;
        out.resolvedSeed = primaryCharacter->lockedSeed + stepDelta;
    } else {
        out.resolvedSeed = -1;
    }

    // Resolve explicit request image overrides first, then primary character reference
    out.ipAdapterImagePath = request.ipAdapterImagePath;
    out.initImagePath = request.initImagePath;

    if (primaryCharacter && !primaryCharacter->referenceImagePath.isEmpty()
        && QFileInfo::exists(primaryCharacter->referenceImagePath)) {
        const auto method = primaryCharacter->conditioning;
        const bool canUseIpAdapter =
            ipAdapterModelAvailable
            && (method == ConditioningMethod::Auto || method == ConditioningMethod::IpAdapter);
        const bool shouldUseImg2Img =
            (method == ConditioningMethod::Img2ImgReference)
            || (!ipAdapterModelAvailable && method == ConditioningMethod::Auto
                && request.mode != GenerationMode::Image && out.initImagePath.isEmpty());

        if (out.ipAdapterImagePath.isEmpty() && canUseIpAdapter) {
            out.ipAdapterImagePath = primaryCharacter->referenceImagePath;
            out.ipAdapterStrength = primaryCharacter->referenceStrength;
        } else if (out.initImagePath.isEmpty() && shouldUseImg2Img) {
            // Moderate denoising strength preserves character palette/silhouette while allowing new scene pose
            out.initImagePath = primaryCharacter->referenceImagePath;
            out.initStrength = qBound(0.55, 1.0 - primaryCharacter->referenceStrength * 0.35, 0.85);
        }
    }

    if (out.loraName.isEmpty() && primaryCharacter && !primaryCharacter->loraName.isEmpty()) {
        out.loraName = primaryCharacter->loraName;
        out.loraWeight = primaryCharacter->loraWeight;
    }

    return out;
}

} // namespace Imagine
