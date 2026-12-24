#include "Host/NSPresentation.h"

#include "BatchedElements.h"
#include "CanvasItem.h"
#include "CanvasTypes.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/EngineTypes.h"
#include "Engine/Font.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Fonts/SlateFontInfo.h"
#include "Framework/Application/SlateApplication.h"
#include "GlobalRenderResources.h"
#include "HAL/FileManager.h"
#include "HitProxies.h"
#include "Misc/Paths.h"
#include "Rendering/SlateRenderer.h"
#include "UObject/Package.h"

namespace night::host {

UFont* createFont(UObject* outer) {
    const FString path = FPaths::ProjectContentDir() / TEXT("SourceArt/Type/Nightspan.ttf");
    if (!IFileManager::Get().FileExists(*path)) return UEngine::GetMediumFont();

    UFont* font = NewObject<UFont>(outer ? outer : GetTransientPackage(), NAME_None, RF_Transient);
    font->FontCacheType = EFontCacheType::Runtime;
    font->RuntimeFontSource = ERuntimeFontSource::Asset;
    font->LegacyFontName = FName(TEXT("Regular"));
    font->GetMutableInternalCompositeFont() = FCompositeFont(
        font->LegacyFontName, path, EFontHinting::AutoLight, EFontLoadingPolicy::LazyLoad);
    return font;
}

namespace {
FLinearColor ink(const Draw& item) {
    const RGB rgb = item.color;
    FLinearColor color = FLinearColor::FromSRGBColor(FColor(uint8(rgb >> 16), uint8(rgb >> 8), uint8(rgb)));
    color.A = sat(item.alpha);
    return color;
}

FVector2D textOrigin(const Draw& item, float width) {
    float x = item.a.x;
    if (item.align == Align::Right) x -= width;
    if (item.align == Align::Center) x -= width * .5f;
    return FVector2D(std::round(x), std::round(item.a.y));
}

void drawText(FCanvas& screen, const Draw& item, UFont* font, const FSlateFontMeasure* measure,
              float pointsPerPixel) {
    const FUTF8ToTCHAR converted(item.text.c_str());
    const FStringView text(converted.Get(), converted.Length());
    if (measure) {
        // Request actual glyphs at the output resolution, including on high DPI displays.
        FSlateFontInfo info = font->GetLegacySlateFontInfo();
        info.Size = std::max(1.f, std::round(item.size) * pointsPerPixel);
        const float width = item.align == Align::Left ? 0.f : float(measure->Measure(text, info, 1.f).X);
        FCanvasTextStringViewItem label(textOrigin(item, width), text, info, ink(item));
        label.BlendMode = SE_BLEND_Translucent;
        screen.DrawItem(label);
    } else {
        // Engine fonts may use an offline atlas with a fixed character height.
        const float scale = item.size / std::max(1.f, font->GetMaxCharHeight());
        const float width = font->GetStringSize(converted.Get()) * scale;
        FCanvasTextStringViewItem label(textOrigin(item, width), text, font, ink(item));
        label.BlendMode = SE_BLEND_Translucent;
        label.Scale = FVector2D(scale, scale);
        screen.DrawItem(label);
    }
}

void drawShape(FBatchedElements& batch, FHitProxyId hit, const Draw& item) {
    const FLinearColor color = ink(item);
    auto vertex = [&](V2 p, float coverage = 1.f) {
        FLinearColor tint = color;
        tint.A *= coverage;
        return batch.AddVertexf(FVector4f(p.x, p.y, 0, 1), FVector2f::ZeroVector, tint, hit);
    };
    auto triangle = [&](int32 a, int32 b, int32 c) {
        batch.AddTriangle(a, b, c, GWhiteTexture, SE_BLEND_Translucent, FDepthFieldGlowInfo());
    };
    auto quad = [&](int32 a, int32 b, int32 c, int32 d) {
        triangle(a, b, c);
        triangle(a, c, d);
    };
    if (item.kind == Glyph::Triangle) {
        triangle(vertex(item.a), vertex(item.b), vertex(item.c));
    } else if (item.kind == Glyph::Rect) {
        // Snap shared edges together so adjacent water strips stay seamless.
        const V2 a{std::round(item.a.x), std::round(item.a.y)};
        const V2 end = item.a + item.b;
        const V2 b{std::max(a.x + 1, std::round(end.x)), std::max(a.y + 1, std::round(end.y))};
        quad(vertex(a), vertex({b.x, a.y}), vertex(b), vertex({a.x, b.y}));
    } else if (item.kind == Glyph::Line) {
        // Canvas line primitives ignore alpha. Feather a strip over one pixel on each side.
        const V2 axis = unit(item.b - item.a);
        const float radius = .5f * std::max(1.f, item.size);
        const V2 inner = right(axis) * (radius - .5f), outer = right(axis) * (radius + .5f);
        const V2 a = item.a - axis * radius, b = item.b + axis * radius;
        const int32 a0 = vertex(a - inner), b0 = vertex(b - inner);
        const int32 a1 = vertex(a + inner), b1 = vertex(b + inner);
        quad(vertex(a - outer, 0), vertex(b - outer, 0), b0, a0);
        if (radius > .5f) quad(a0, b0, b1, a1);
        quad(a1, b1, vertex(b + outer, 0), vertex(a + outer, 0));
    }
}
} // namespace

void drawCanvas(UCanvas* target, const Canvas& canvas, UFont* font) {
    if (!target || !target->Canvas || canvas.items.empty()) return;
    FCanvas& screen = *target->Canvas;
    if (!font) font = UEngine::GetMediumFont();
    TSharedPtr<FSlateFontMeasure> measure;
    float pointsPerPixel = 1.f;
    if (font && font->FontCacheType == EFontCacheType::Runtime) {
        if (FSlateApplication::IsInitialized() && FSlateApplication::Get().GetRenderer()) {
            measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
            FSlateFontInfo reference = font->GetLegacySlateFontInfo();
            reference.Size = 64.f;
            pointsPerPixel = reference.Size / std::max(1.f, float(measure->GetMaxCharacterHeight(reference, 1.f)));
        } else {
            font = nullptr;
        }
    }

    // NSHud already emits output pixels. Keep geometry in order across text draws.
    FBatchedElements* batch = nullptr;
    const FHitProxyId hit = screen.GetHitProxyId();
    for (const Draw& item : canvas.items) {
        if (item.kind == Glyph::Text) {
            if (font) drawText(screen, item, font, measure.Get(), pointsPerPixel);
            batch = nullptr;
            continue;
        }
        if (!batch) {
            batch = screen.GetBatchedElements(FCanvas::ET_Triangle, nullptr, GWhiteTexture,
                                              SE_BLEND_Translucent, FDepthFieldGlowInfo(), false);
        }
        drawShape(*batch, hit, item);
    }
}
} // namespace night::host
