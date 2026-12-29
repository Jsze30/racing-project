import ImageIO
import SwiftUI

func fail(_ message: String) -> Never {
    fputs("\(message)\n", stderr)
    exit(EXIT_FAILURE)
}

let args = CommandLine.arguments
guard args.count >= 5 else {
    fail("Usage: swift prepare_icon.swift SCREENSHOT.png Assets.xcassets FAVICON.png DEFAULT_ICON.png [ALTERNATE.png ...]")
}
let assets = URL(fileURLWithPath: args[2], isDirectory: true)
let icons = assets.appendingPathComponent("AppIcon.appiconset", isDirectory: true)
let favicon = URL(fileURLWithPath: args[3])
let defaultIcon = URL(fileURLWithPath: args[4])
let runtime = defaultIcon.deletingLastPathComponent()

func screenshot(_ path: String) -> CGImage {
    guard let source = CGImageSourceCreateWithURL(URL(fileURLWithPath: path) as CFURL, nil),
          let photo = CGImageSourceCreateImageAtIndex(source, 0, nil),
          photo.width == photo.height else {
        fail("Expected a square game screenshot at \(path)")
    }
    return photo
}

func render(_ photo: CGImage, pixels: Int, mac: Bool = true) -> Data {
    guard let context = CGContext(data: nil, width: pixels, height: pixels, bitsPerComponent: 8,
                                  bytesPerRow: 0, space: CGColorSpace(name: CGColorSpace.sRGB)!,
                                  bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue) else {
        fail("Cannot create \(pixels)px icon")
    }
    let canvas = CGRect(x: 0, y: 0, width: pixels, height: pixels)
    // Fit a single 824px tile on the Mac 1024px canvas, aligned to whole pixels.
    let inset = mac ? (canvas.width * 100 / 1024).rounded() : 0
    let tile = canvas.insetBy(dx: inset, dy: inset)
    let shape = RoundedRectangle(cornerRadius: tile.width * 185 / 824, style: .continuous)
    context.addPath(shape.path(in: tile).cgPath)
    context.clip()
    context.interpolationQuality = .high
    context.draw(photo, in: tile)

    let data = NSMutableData()
    guard let image = context.makeImage(),
          let png = CGImageDestinationCreateWithData(data, "public.png" as CFString, 1, nil) else {
        fail("Cannot encode \(pixels)px icon")
    }
    CGImageDestinationAddImage(png, image, nil)
    guard CGImageDestinationFinalize(png) else { fail("Cannot finalize \(pixels)px icon") }
    return data as Data
}

func writeContents(_ directory: URL, images: [[String: String]] = []) throws {
    var catalog: [String: Any] = ["info": ["author": "xcode", "version": 1]]
    if !images.isEmpty { catalog["images"] = images }
    let data = try JSONSerialization.data(withJSONObject: catalog, options: .sortedKeys)
    try data.write(to: directory.appendingPathComponent("Contents.json"), options: .atomic)
}

do {
    let photo = screenshot(args[1])
    try FileManager.default.createDirectory(at: icons, withIntermediateDirectories: true)
    try FileManager.default.createDirectory(at: runtime, withIntermediateDirectories: true)
    var images = [[String: String]]()
    for size in [16, 32, 128, 256, 512] {
        for scale in [1, 2] {
            let name = "Nightspan-\(size)@\(scale)x.png"
            let pixels = size * scale
            let png = render(photo, pixels: pixels)
            try png.write(to: icons.appendingPathComponent(name), options: .atomic)
            if pixels == 1024 { try png.write(to: defaultIcon, options: .atomic) }
            images.append(["idiom": "mac", "size": "\(size)x\(size)", "scale": "\(scale)x", "filename": name])
        }
    }
    try render(photo, pixels: 192, mac: false).write(to: favicon, options: .atomic)
    for path in args.dropFirst(5) {
        let output = runtime.appendingPathComponent(URL(fileURLWithPath: path).lastPathComponent)
        try render(screenshot(path), pixels: 1024).write(to: output, options: .atomic)
    }
    try writeContents(assets)
    try writeContents(icons, images: images)
} catch {
    fail("Cannot prepare icons: \(error)")
}
