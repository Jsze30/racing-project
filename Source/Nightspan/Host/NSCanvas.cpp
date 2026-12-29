#include "Host/NSPresentation.h"

#include "BatchedElements.h"
#include "CanvasItem.h"
#include "CanvasTypes.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/EngineTypes.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Fonts/SlateFontInfo.h"
#include "Framework/Application/SlateApplication.h"
#include "GlobalRenderResources.h"
#include "HAL/FileManager.h"
#include "HitProxies.h"
#include "Misc/Paths.h"
#include "Rendering/SlateRenderer.h"
#include "TextureResource.h"
#include "UObject/Package.h"

namespace night::host {

namespace {
const FName& faceName(Typeface face) {
    static const FName names[]{TEXT("Label"),TEXT("Emphasis"),TEXT("Display")};
    return names[int(face)];
}
}

UFont* createFont(UObject* outer) {
    const FString directory = FPaths::ProjectContentDir() / TEXT("SourceArt/Type");
    const TCHAR* files[]{TEXT("Manrope-Medium.ttf"),TEXT("Manrope-Bold.ttf"),TEXT("SpaceGrotesk-Bold.ttf")};
    for (const auto* file:files)
        if (!IFileManager::Get().FileExists(*(directory/file))) return UEngine::GetMediumFont();

    UFont* font = NewObject<UFont>(outer ? outer : GetTransientPackage(), NAME_None, RF_Transient);
    font->FontCacheType = EFontCacheType::Runtime;
    font->RuntimeFontSource = ERuntimeFontSource::Asset;
    font->LegacyFontName = faceName(Typeface::Label);
    auto& family=font->GetMutableInternalCompositeFont().DefaultTypeface;
    for (auto face:{Typeface::Label,Typeface::Emphasis,Typeface::Display})
        family.AppendFont(faceName(face),directory/files[int(face)],EFontHinting::AutoLight,EFontLoadingPolicy::LazyLoad);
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
              const float* pointsPerPixel) {
    const FUTF8ToTCHAR converted(item.text.c_str());
    const FStringView text(converted.Get(), converted.Length());
    if (measure) {
        // Request actual glyphs at the output resolution, including on high DPI displays.
        FSlateFontInfo info = font->GetLegacySlateFontInfo();
        info.TypefaceFontName=faceName(item.face);
        info.Size=std::max(1.f,std::round(item.size)*pointsPerPixel[int(item.face)]);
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

bool picture(Glyph kind) {
    return kind == Glyph::Cover || kind == Glyph::AppIcon;
}

void drawShape(FBatchedElements& batch, FHitProxyId hit, const Draw& item, const FTexture* texture) {
    const bool textured = picture(item.kind);
    const FLinearColor color = textured ? FLinearColor(1,1,1,sat(item.alpha)) : ink(item);
    auto tintedVertex = [&](V2 p, const FLinearColor& tint) {
        const FVector2f at = textured ? FVector2f((p.x-item.a.x)/item.b.x, (p.y-item.a.y)/item.b.y) : FVector2f::ZeroVector;
        return batch.AddVertexf(FVector4f(p.x, p.y, 0, 1), at, tint, hit);
    };
    auto vertex = [&](V2 p, float coverage = 1.f) {
        FLinearColor tint = color;
        tint.A *= coverage;
        return tintedVertex(p, tint);
    };
    auto triangle = [&](int32 a, int32 b, int32 c) {
        batch.AddTriangle(a, b, c, texture, SE_BLEND_Translucent, FDepthFieldGlowInfo());
    };
    auto quad = [&](int32 a, int32 b, int32 c, int32 d) {
        triangle(a, b, c);
        triangle(a, c, d);
    };
    if (item.kind == Glyph::Triangle) {
        triangle(vertex(item.a), vertex(item.b), vertex(item.c));
    } else if (item.kind == Glyph::Rect || item.kind == Glyph::Glass || textured) {
        const bool glass = item.kind == Glyph::Glass;
        if ((!glass && item.size <= 0) || item.b.x <= 1 || item.b.y <= 1) {
            // Snap shared edges together so adjacent water strips stay seamless.
            const V2 a{std::round(item.a.x), std::round(item.a.y)};
            const V2 end = item.a + item.b;
            const V2 b{std::max(a.x + 1, std::round(end.x)), std::max(a.y + 1, std::round(end.y))};
            quad(vertex(a), vertex({b.x, a.y}), vertex(b), vertex({a.x, b.y}));
            return;
        }

        const V2 half = item.b * .5f, center = item.a + half;
        const float radius = clamp(item.size, .5f, std::min(half.x, half.y));
        const V2 offset = half - V2{radius, radius};
        const V2 corners[] = {{offset.x, -offset.y}, offset, {-offset.x, offset.y}, -offset};
        constexpr V2 axes[] = {{0,-1}, {1,0}, {0,1}, {-1,0}, {0,-1}};
        // Keep the chord error below 0.15 output pixels even on high DPI displays.
        const int steps = int(std::ceil(1.5f * std::sqrt(radius + .5f)));
        const int32 hub = vertex(center);
        FLinearColor edge = color;
        if (glass) {
            edge = FMath::Lerp(color, FLinearColor::White, .12f);
            edge.A = color.A;
        }
        FLinearColor clear = edge;
        clear.A = 0;

        // Share the fill and feather boundary. Glass adds a one-pixel inset rim.
        auto section = [&](V2 origin, V2 normal) {
            const int32 rim = tintedVertex(origin + normal * (radius - .5f), edge);
            const int32 fill = glass ? vertex(origin + normal * std::max(0.f, radius - 1.5f)) : rim;
            const int32 outer = tintedVertex(origin + normal * (radius + .5f), clear);
            return std::array{fill, rim, outer};
        };
        const auto first = section(center + corners[3], axes[0]);
        auto previous = first;
        for (int corner = 0; corner < 4; ++corner) {
            const V2 origin = center + corners[corner];
            for (int i = 0; i <= steps; ++i) {
                const float angle = .5f * Pi * i / steps;
                const V2 normal = i == steps ? axes[corner+1] :
                    axes[corner] * std::cos(angle) + axes[corner+1] * std::sin(angle);
                const auto next = corner == 3 && i == steps ? first : section(origin, normal);
                const auto [fill0, rim0, outer0] = previous;
                const auto [fill1, rim1, outer1] = next;
                triangle(hub, fill0, fill1);
                if (glass) quad(fill0, rim0, rim1, fill1);
                quad(rim0, outer0, outer1, rim1);
                previous = next;
            }
        }
    } else if (item.kind == Glyph::Line) {
        // Canvas line primitives ignore alpha. Feather a strip over one pixel on each side.
        const V2 axis = unit(item.b - item.a);
        const float radius = .5f * std::max(1.f, item.size);
        const V2 inner = right(axis) * (radius - .5f), outer = right(axis) * (radius + .5f);
        const V2 a = item.a - axis * radius, b = item.b + axis * radius;
        // The first triangle needs the lowest vertex, or the engine draws part of this line over later shapes.
        const int32 edge0 = vertex(a - outer, 0), edge1 = vertex(b - outer, 0);
        const int32 a0 = vertex(a - inner), b0 = vertex(b - inner);
        const int32 a1 = vertex(a + inner), b1 = vertex(b + inner);
        quad(edge0, edge1, b0, a0);
        if (radius > .5f) quad(a0, b0, b1, a1);
        quad(a1, b1, vertex(b + outer, 0), vertex(a + outer, 0));
    }
}
} // namespace

void drawCanvas(UCanvas* target, const Canvas& canvas, UFont* font, const std::array<UTexture2D*,2>& covers,
                TConstArrayView<UTexture2D*> appIcons) {
    if (!target || !target->Canvas || canvas.items.empty()) return;
    FCanvas& screen = *target->Canvas;
    if (!font) font = UEngine::GetMediumFont();
    TSharedPtr<FSlateFontMeasure> measure;
    float pointsPerPixel[]{1.f,1.f,1.f};
    if (font && font->FontCacheType == EFontCacheType::Runtime) {
        if (FSlateApplication::IsInitialized() && FSlateApplication::Get().GetRenderer()) {
            measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
            FSlateFontInfo reference = font->GetLegacySlateFontInfo();
            reference.Size = 64.f;
            for (auto face:{Typeface::Label,Typeface::Emphasis,Typeface::Display}) {
                reference.TypefaceFontName=faceName(face);
                const float pixels=float(measure->GetMaxCharacterHeight(reference,1.f));
                pointsPerPixel[int(face)]=reference.Size/std::max(1.f,pixels);
            }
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
        if (picture(item.kind)) {
            if (item.b.x <= 0 || item.b.y <= 0) continue;
            UTexture2D* image = nullptr;
            if (item.kind == Glyph::Cover) {
                if (item.color < covers.size()) image = covers[item.color];
            } else {
                const auto found = std::ranges::find(AppIconNumbers, int(item.color));
                if (found == AppIconNumbers.end()) continue;
                const int index = int(found - AppIconNumbers.begin());
                if (appIcons.IsValidIndex(index)) image = appIcons[index];
            }
            const FTexture* texture = image ? image->GetResource() : nullptr;
            if (!texture) continue;
            auto* elements = screen.GetBatchedElements(FCanvas::ET_Triangle, nullptr, texture,
                                                       SE_BLEND_Translucent, FDepthFieldGlowInfo(), false);
            drawShape(*elements, hit, item, texture);
            batch = nullptr;
            continue;
        }
        if (!batch) {
            batch = screen.GetBatchedElements(FCanvas::ET_Triangle, nullptr, GWhiteTexture,
                                              SE_BLEND_Translucent, FDepthFieldGlowInfo(), false);
        }
        drawShape(*batch, hit, item, GWhiteTexture);
    }
}
} // namespace night::host
