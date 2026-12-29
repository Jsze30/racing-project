#include "Host/NSPictures.h"
#include "Engine/Texture2D.h"
#include "Misc/ScopeExit.h"
#include "RHIDefinitions.h"
#include "TextureResource.h"

#if PLATFORM_MAC
#include "Mac/MacSystemIncludes.h"
#import <Accelerate/Accelerate.h>
#import <ImageIO/ImageIO.h>
#endif

namespace night::host {
namespace {
std::size_t squareBytes(TConstArrayView<int> sizes) {
    if (sizes.IsEmpty() || sizes[0] > (1 << (MAX_TEXTURE_MIP_COUNT-1))) return 0;
    std::size_t bytes = 0;
    int expected = sizes[0];
    for (const int size : sizes) {
        if (size <= 0 || size != expected) return 0;
        bytes += size * size * 4;
        expected /= 2;
    }
    return bytes;
}
}

std::vector<uint8> squarePixels(TConstArrayView<uint8> data, TConstArrayView<int> sizes, bool alpha) {
#if PLATFORM_MAC
    const auto bytes = squareBytes(sizes);
    if (!bytes || data.IsEmpty()) return {};
    @autoreleasepool {
        CFDataRef encoded = CFDataCreateWithBytesNoCopy(nullptr, data.GetData(), data.Num(), kCFAllocatorNull);
        if (!encoded) return {};
        CGImageSourceRef source = CGImageSourceCreateWithData(encoded, nullptr);
        CFRelease(encoded);
        if (!source) return {};
        CGImageRef image = CGImageSourceCreateThumbnailAtIndex(source, 0, (__bridge CFDictionaryRef)@{
            (__bridge NSString*)kCGImageSourceCreateThumbnailFromImageAlways:@YES,
            (__bridge NSString*)kCGImageSourceThumbnailMaxPixelSize:@(2*sizes[0])});
        CFRelease(source);
        if (!image) return {};
        ON_SCOPE_EXIT { CGImageRelease(image); };
        CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        if (!space) return {};
        ON_SCOPE_EXIT { CGColorSpaceRelease(space); };
        const double wide = CGImageGetWidth(image), tall = CGImageGetHeight(image);
        const uint32 format = uint32(alpha ? kCGImageAlphaPremultipliedFirst : kCGImageAlphaNoneSkipFirst)
                            | uint32(kCGBitmapByteOrder32Little);
        std::vector<uint8> pixels(bytes);
        uint8* level = pixels.data();
        for (const std::size_t size : sizes) {
            CGContextRef paper = CGBitmapContextCreate(level, size, size, 8, size*4, space, format);
            if (!paper) return {};
            const double scale = size / std::min(wide, tall);
            CGContextSetInterpolationQuality(paper, kCGInterpolationHigh);
            CGContextDrawImage(paper, CGRectMake(.5*(size-wide*scale), .5*(size-tall*scale), wide*scale, tall*scale), image);
            CGContextRelease(paper);
            if (alpha) {
                // Canvas multiplies by opacity when blending. Remove Quartz's first multiplication.
                const vImage_Buffer buffer{level, size, size, size*4};
                if (vImageUnpremultiplyData_BGRA8888(&buffer, &buffer, kvImageDoNotTile) != kvImageNoError) return {};
            } else {
                for (std::size_t i=3; i<size*size*4; i+=4) level[i] = 255;
            }
            level += size*size*4;
        }
        return pixels;
    }
#else
    return {};
#endif
}

UTexture2D* squareTexture(const std::vector<uint8>& pixels, TConstArrayView<int> sizes) {
    if (pixels.empty() || pixels.size() != squareBytes(sizes)) return nullptr;
    const int size = sizes[0];
    const int bytes = size*size*4;
    auto* texture = UTexture2D::CreateTransient(size, size, PF_B8G8R8A8, NAME_None,
                                                TConstArrayView64<uint8>(pixels.data(), bytes));
    if (!texture) return nullptr;
    const uint8* from = pixels.data() + bytes;
    for (int i=1; i<sizes.Num(); ++i) {
        const int smaller = sizes[i], count = smaller*smaller*4;
        auto* mip = new FTexture2DMipMap(smaller, smaller, 1);
        mip->BulkData.Lock(LOCK_READ_WRITE);
        FMemory::Memcpy(mip->BulkData.Realloc(count), from, count);
        mip->BulkData.Unlock();
        texture->GetPlatformData()->Mips.Add(mip);
        from += count;
    }
    texture->SRGB = true;
    texture->Filter = TF_Trilinear;
    texture->AddressX = texture->AddressY = TA_Clamp;
    texture->NeverStream = true;
    texture->UpdateResource();
    return texture;
}
} // namespace night::host
