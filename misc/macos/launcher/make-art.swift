// Draws the launcher's artwork: the app icon (a molten "3" carved into a
// spiked, rusted iron plate), the same emblem on its own for the launcher
// window, and the window's stone-and-lava background. Original artwork for
// this fork (not id Software's logo).
//
// Usage (compiled, the textures are slow in the interpreter):
//   swiftc -O misc/macos/launcher/make-art.swift -o /tmp/make-art
//   /tmp/make-art misc/macos/launcher
// Writes AppIcon.icns, Emblem.png and Background.jpg.

import AppKit
import CoreGraphics

// MARK: - Noise

@inline(__always) func hash(_ x: Int32, _ y: Int32, _ seed: Int32) -> Float {
    var h = UInt32(bitPattern: x &* 374761393 &+ y &* 668265263 &+ seed &* 1442695041)
    h = (h ^ (h >> 13)) &* 1274126177
    h ^= h >> 16
    return Float(h & 0xffffff) / Float(0xffffff)
}

@inline(__always) func noise(_ x: Float, _ y: Float, _ seed: Int32) -> Float {
    let xf = x.rounded(.down), yf = y.rounded(.down)
    let fx = x - xf, fy = y - yf
    let ix = Int32(xf), iy = Int32(yf)
    let a = hash(ix, iy, seed), b = hash(ix + 1, iy, seed)
    let c = hash(ix, iy + 1, seed), d = hash(ix + 1, iy + 1, seed)
    let ux = fx * fx * (3 - 2 * fx), uy = fy * fy * (3 - 2 * fy)
    return a + (b - a) * ux + (c - a) * uy + (a - b - c + d) * ux * uy
}

func fbm(_ x: Float, _ y: Float, _ octaves: Int, _ seed: Int32) -> Float {
    var value: Float = 0, amplitude: Float = 0.5, frequency: Float = 1, total: Float = 0
    for octave in 0..<octaves {
        value += amplitude * noise(x * frequency, y * frequency, seed &+ Int32(octave) &* 31)
        total += amplitude
        amplitude *= 0.5
        frequency *= 2
    }
    return value / total
}

@inline(__always) func smoothstep(_ a: Float, _ b: Float, _ x: Float) -> Float {
    let t = min(max((x - a) / (b - a), 0), 1)
    return t * t * (3 - 2 * t)
}

typealias RGB = (Float, Float, Float)

func rgb(_ hex: UInt32) -> RGB {
    (Float((hex >> 16) & 0xff) / 255, Float((hex >> 8) & 0xff) / 255, Float(hex & 0xff) / 255)
}

@inline(__always) func mix(_ a: RGB, _ b: RGB, _ t: Float) -> RGB {
    (a.0 + (b.0 - a.0) * t, a.1 + (b.1 - a.1) * t, a.2 + (b.2 - a.2) * t)
}

@inline(__always) func scale(_ c: RGB, _ s: Float) -> RGB { (c.0 * s, c.1 * s, c.2 * s) }

/// An opaque texture; `shade` gets pixel coordinates with y pointing down.
func texture(_ width: Int, _ height: Int, _ shade: (Float, Float) -> RGB) -> CGImage {
    var pixels = [UInt8](repeating: 255, count: width * height * 4)
    for y in 0..<height {
        for x in 0..<width {
            let c = shade(Float(x), Float(y))
            let i = (y * width + x) * 4
            pixels[i] = UInt8(min(max(c.0, 0), 1) * 255)
            pixels[i + 1] = UInt8(min(max(c.1, 0), 1) * 255)
            pixels[i + 2] = UInt8(min(max(c.2, 0), 1) * 255)
        }
    }
    let provider = CGDataProvider(data: Data(pixels) as CFData)!
    return CGImage(width: width, height: height, bitsPerComponent: 8, bitsPerPixel: 32,
                   bytesPerRow: width * 4, space: CGColorSpace(name: CGColorSpace.sRGB)!,
                   bitmapInfo: CGBitmapInfo(rawValue: CGImageAlphaInfo.noneSkipLast.rawValue),
                   provider: provider, decode: nil, shouldInterpolate: true, intent: .defaultIntent)!
}

// MARK: - Materials

func rustedIron(_ x: Float, _ y: Float) -> RGB {
    let mottle = fbm(x * 0.006, y * 0.006, 5, 1)
    var c = mix(rgb(0x1b1917), rgb(0x45403b), mottle)
    let rust = smoothstep(0.5, 0.66, fbm(x * 0.004 + 9, y * 0.004, 6, 7))
    c = mix(c, mix(rgb(0x3e1a0b), rgb(0x8e4a20), fbm(x * 0.03, y * 0.03, 3, 9)), rust * 0.9)
    // Brushed scratches and grain
    c = scale(c, 0.86 + 0.22 * noise(x * 0.9, y * 0.06, 3) + 0.08 * noise(x * 1.7, y * 1.7, 4))
    if noise(x * 0.3, y * 0.3, 11) > 0.9 { c = scale(c, 0.55) } // pitting
    return c
}

func lava(_ x: Float, _ y: Float) -> RGB {
    let heat = fbm(x * 0.012, y * 0.012, 5, 21)
    let vein = 1 - abs(fbm(x * 0.02 + 4, y * 0.02, 4, 23) - 0.5) * 2
    let t = min(max(heat * 0.75 + pow(vein, 6) * 0.7, 0), 1)
    if t < 0.5 { return mix(rgb(0x7a1405), rgb(0xff5a14), t * 2) }
    return mix(rgb(0xff5a14), rgb(0xfff0a8), (t - 0.5) * 2)
}

/// Rough stone blocks in staggered courses, block size in pixels.
func stoneWall(_ x: Float, _ y: Float, block: Float) -> RGB {
    let bw = block * 2, bh = block
    let row = (y / bh).rounded(.down)
    let offset: Float = Int(row) % 2 == 0 ? 0 : bw / 2
    let col = ((x + offset) / bw).rounded(.down)
    let lx = x + offset - col * bw, ly = y - row * bh

    let ragged = (fbm(x * 0.06, y * 0.06, 3, 41) - 0.5) * block * 0.08
    let mortar = block * 0.045
    let top = ly + ragged, left = lx + ragged
    let bottom = bh - ly + ragged, right = bw - lx + ragged
    let edge = min(top, left, bottom, right)
    if edge < mortar {
        return scale(rgb(0x0b0908), 0.8 + 0.4 * noise(x * 0.5, y * 0.5, 43))
    }

    let tint = 0.75 + 0.4 * hash(Int32(col), Int32(row), 45)
    var c = mix(rgb(0x221d19), rgb(0x4d433a), fbm(x * 0.008, y * 0.008, 5, 47))
    c = scale(c, tint * (0.82 + 0.3 * noise(x * 1.3, y * 1.3, 49)))
    // Hairline cracks
    let crack = abs(fbm(x * 0.007 + 3, y * 0.007, 5, 51) - 0.5)
    if crack < 0.004 { c = scale(c, 0.55 + crack * 100) }
    // Chiselled bevel: light from the top left
    let bevel = block * 0.09
    if edge < mortar + bevel {
        let t = 1 - (edge - mortar) / bevel
        c = scale(c, (top == edge || left == edge) ? 1 + 0.35 * t : 1 - 0.45 * t)
    }
    return c
}

// MARK: - Drawing helpers

func color(_ hex: UInt32, _ alpha: CGFloat = 1) -> CGColor {
    CGColor(srgbRed: CGFloat((hex >> 16) & 0xff) / 255, green: CGFloat((hex >> 8) & 0xff) / 255,
            blue: CGFloat(hex & 0xff) / 255, alpha: alpha)
}

func gradient(_ stops: [(UInt32, CGFloat, CGFloat)]) -> CGGradient {
    CGGradient(colorsSpace: CGColorSpace(name: CGColorSpace.sRGB),
               colors: stops.map { color($0.0, $0.1) } as CFArray, locations: stops.map { $0.2 })!
}

func context(_ width: Int, _ height: Int) -> CGContext {
    let ctx = CGContext(data: nil, width: width, height: height, bitsPerComponent: 8, bytesPerRow: 0,
                        space: CGColorSpace(name: CGColorSpace.sRGB)!,
                        bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
    ctx.interpolationQuality = .high
    return ctx
}

func fill(_ ctx: CGContext, _ path: CGPath, with image: CGImage, in rect: CGRect) {
    ctx.saveGState()
    ctx.addPath(path)
    ctx.clip()
    ctx.draw(image, in: rect)
    ctx.restoreGState()
}

/// A shadow cast inward from the edges of `path`, as if it were cut in.
func innerShadow(_ ctx: CGContext, _ path: CGPath, offset: CGSize, blur: CGFloat, alpha: CGFloat) {
    ctx.saveGState()
    ctx.addPath(path)
    ctx.clip()
    let outside = CGMutablePath()
    outside.addRect(path.boundingBox.insetBy(dx: -200, dy: -200))
    outside.addPath(path)
    ctx.setShadow(offset: offset, blur: blur, color: color(0x000000, alpha))
    ctx.addPath(outside)
    ctx.setFillColor(color(0x000000))
    ctx.fillPath(using: .evenOdd)
    ctx.restoreGState()
}

func polygon(_ points: [CGPoint]) -> CGPath {
    let path = CGMutablePath()
    path.addLines(between: points)
    path.closeSubpath()
    return path
}

func octagon(_ c: CGPoint, _ r: CGFloat) -> CGPath {
    polygon((0..<8).map {
        let a = CGFloat($0) * .pi / 4 + .pi / 8
        return CGPoint(x: c.x + r * cos(a), y: c.y + r * sin(a))
    })
}

// The "3", in a 1000 x 1000 box with y pointing down
let glyph: [CGPoint] = [
    (300, 220), (700, 220), (770, 290), (770, 445), (715, 500), (770, 555),
    (770, 730), (700, 800), (300, 800), (215, 745), (300, 690), (640, 690),
    (660, 670), (660, 585), (640, 565), (430, 565), (330, 510), (430, 455),
    (640, 455), (660, 435), (660, 350), (640, 330), (300, 330), (215, 275),
].map { CGPoint(x: $0.0, y: $0.1) }

func glyphPath(in rect: CGRect) -> CGPath {
    polygon(glyph.map { CGPoint(x: rect.minX + $0.x / 1000 * rect.width,
                                y: rect.maxY - $0.y / 1000 * rect.height) })
}

// MARK: - The emblem

let iron = texture(1024, 1024, rustedIron)
let molten = texture(1024, 1024, lava)
let full = CGRect(x: 0, y: 0, width: 1024, height: 1024)

/// The spiked iron plate with the molten "3", centred on a 1024 canvas.
func drawEmblem(_ ctx: CGContext) {
    let c = CGPoint(x: 512, y: 512)

    // Four spikes on the diagonals, each with a lit and a shaded face
    for i in 0..<4 {
        let a = CGFloat(i) * .pi / 2 + .pi / 4
        let dir = CGPoint(x: cos(a), y: sin(a)), side = CGPoint(x: -sin(a), y: cos(a))
        let base = CGPoint(x: c.x + dir.x * 270, y: c.y + dir.y * 270)
        let tip = CGPoint(x: c.x + dir.x * 445, y: c.y + dir.y * 445)
        let l = CGPoint(x: base.x + side.x * 92, y: base.y + side.y * 92)
        let r = CGPoint(x: base.x - side.x * 92, y: base.y - side.y * 92)
        let spike = polygon([l, tip, r])
        ctx.saveGState()
        ctx.setShadow(offset: CGSize(width: 0, height: -8), blur: 18, color: color(0x000000, 0.8))
        ctx.addPath(spike)
        ctx.setFillColor(color(0x1a1512))
        ctx.fillPath()
        ctx.restoreGState()
        fill(ctx, spike, with: iron, in: full)
        // Light comes from the top: the face whose outward side points up is lit
        let litLeft = side.y > 0
        ctx.addPath(polygon([litLeft ? l : r, tip, base]))
        ctx.setFillColor(color(0xffffff, 0.16))
        ctx.fillPath()
        ctx.addPath(polygon([litLeft ? r : l, tip, base]))
        ctx.setFillColor(color(0x000000, 0.38))
        ctx.fillPath()
        ctx.addPath(spike)
        ctx.setStrokeColor(color(0x000000, 0.7))
        ctx.setLineWidth(3)
        ctx.strokePath()
    }

    // The plate
    let plate = octagon(c, 330)
    ctx.saveGState()
    ctx.setShadow(offset: CGSize(width: 0, height: -10), blur: 26, color: color(0x000000, 0.85))
    ctx.addPath(plate)
    ctx.setFillColor(color(0x1a1512))
    ctx.fillPath()
    ctx.restoreGState()
    fill(ctx, plate, with: iron, in: full)

    // Bevelled rim, lit from above
    let rim = CGMutablePath()
    rim.addPath(plate)
    rim.addPath(octagon(c, 300))
    ctx.saveGState()
    ctx.addPath(rim)
    ctx.clip(using: .evenOdd)
    ctx.drawLinearGradient(gradient([(0xffffff, 0.32, 0), (0xffffff, 0.05, 0.45), (0x000000, 0.55, 1)]),
                           start: CGPoint(x: 512, y: 842), end: CGPoint(x: 512, y: 182), options: [])
    ctx.restoreGState()
    ctx.addPath(octagon(c, 300))
    ctx.setStrokeColor(color(0x000000, 0.7))
    ctx.setLineWidth(5)
    ctx.strokePath()
    ctx.addPath(plate)
    ctx.setStrokeColor(color(0x000000, 0.8))
    ctx.setLineWidth(4)
    ctx.strokePath()

    // Heat on the plate around the glyph
    ctx.saveGState()
    ctx.addPath(octagon(c, 300))
    ctx.clip()
    ctx.drawRadialGradient(gradient([(0xff4a12, 0.35, 0), (0xff4a12, 0, 1)]),
                           startCenter: c, startRadius: 0, endCenter: c, endRadius: 300, options: [])
    ctx.restoreGState()

    // Bolts in the rim
    for i in 0..<8 {
        let a = CGFloat(i) * .pi / 4 + .pi / 8
        let p = CGPoint(x: c.x + 315 * cos(a), y: c.y + 315 * sin(a))
        let r: CGFloat = 13
        let bolt = CGPath(ellipseIn: CGRect(x: p.x - r, y: p.y - r, width: 2 * r, height: 2 * r), transform: nil)
        ctx.saveGState()
        ctx.setShadow(offset: CGSize(width: 0, height: -3), blur: 4, color: color(0x000000, 0.8))
        ctx.addPath(bolt)
        ctx.setFillColor(color(0x2a221c))
        ctx.fillPath()
        ctx.restoreGState()
        ctx.saveGState()
        ctx.addPath(bolt)
        ctx.clip()
        ctx.drawLinearGradient(gradient([(0xb59a80, 1, 0), (0x3a2c22, 1, 1)]),
                               start: CGPoint(x: p.x - r, y: p.y + r), end: CGPoint(x: p.x + r, y: p.y - r),
                               options: [])
        ctx.restoreGState()
    }

    // The glyph, carved in and filled with lava
    let glyphRect = CGRect(x: 512 - 290, y: 512 - 290, width: 580, height: 580)
    let path = glyphPath(in: glyphRect)
    ctx.saveGState()
    ctx.setShadow(offset: .zero, blur: 46, color: color(0xff3c0a, 0.95))
    ctx.addPath(path)
    ctx.setFillColor(color(0x7a1405))
    ctx.fillPath()
    ctx.restoreGState()
    fill(ctx, path, with: molten, in: full)
    innerShadow(ctx, path, offset: CGSize(width: 0, height: -14), blur: 16, alpha: 0.85)
    ctx.addPath(path)
    ctx.setStrokeColor(color(0x1a0602, 0.95))
    ctx.setLineWidth(5)
    ctx.setLineJoin(.miter)
    ctx.strokePath()
    // A lip of light on the lower edge of the cut
    ctx.saveGState()
    ctx.translateBy(x: 0, y: -4)
    ctx.addPath(path)
    ctx.setStrokeColor(color(0xffd9a0, 0.18))
    ctx.setLineWidth(2)
    ctx.strokePath()
    ctx.restoreGState()
}

func embers(_ ctx: CGContext, count: Int, in rect: CGRect, seed: UInt64, size: CGFloat) {
    var state = seed
    func random() -> CGFloat {
        state = state &* 6364136223846793005 &+ 1442695040888963407
        return CGFloat(state >> 33) / CGFloat(1 << 31)
    }
    for _ in 0..<count {
        // Denser and bigger near the bottom, where the heat is
        let rise = pow(random(), 1.8)
        let p = CGPoint(x: rect.minX + random() * rect.width, y: rect.minY + rise * rect.height)
        let r = size * (0.4 + random() * 1.1) * (1.2 - rise)
        ctx.saveGState()
        ctx.setShadow(offset: .zero, blur: r * 5, color: color(0xff5a14, 0.9))
        ctx.addEllipse(in: CGRect(x: p.x - r, y: p.y - r, width: 2 * r, height: 2 * r))
        ctx.setFillColor(color(random() > 0.5 ? 0xffd27a : 0xff8a2a, 0.55 + 0.45 * (1 - rise)))
        ctx.fillPath()
        ctx.restoreGState()
    }
}

// MARK: - Icon

func drawIcon() -> CGImage {
    let ctx = context(1024, 1024)
    let tile = CGRect(x: 100, y: 100, width: 824, height: 824)
    let tilePath = CGPath(roundedRect: tile, cornerWidth: 185, cornerHeight: 185, transform: nil)

    ctx.saveGState()
    ctx.setShadow(offset: CGSize(width: 0, height: -12), blur: 28, color: color(0x000000, 0.5))
    ctx.addPath(tilePath)
    ctx.setFillColor(color(0x110d0b))
    ctx.fillPath()
    ctx.restoreGState()

    ctx.saveGState()
    ctx.addPath(tilePath)
    ctx.clip()
    ctx.draw(texture(1024, 1024) { scale(stoneWall($0, $1, block: 150), 0.7) }, in: full)
    ctx.drawRadialGradient(gradient([(0xff3c0a, 0.45, 0), (0xff3c0a, 0, 1)]),
                           startCenter: CGPoint(x: 512, y: 380), startRadius: 0,
                           endCenter: CGPoint(x: 512, y: 380), endRadius: 560, options: [])
    ctx.drawRadialGradient(gradient([(0x000000, 0, 0.55), (0x000000, 0.75, 1)]),
                           startCenter: CGPoint(x: 512, y: 512), startRadius: 0,
                           endCenter: CGPoint(x: 512, y: 512), endRadius: 600, options: [])
    embers(ctx, count: 40, in: tile, seed: 7, size: 5)
    ctx.restoreGState()

    // Scale the emblem so its spikes stay inside the tile
    ctx.saveGState()
    ctx.translateBy(x: 512, y: 512)
    ctx.scaleBy(x: 0.9, y: 0.9)
    ctx.translateBy(x: -512, y: -512)
    drawEmblem(ctx)
    ctx.restoreGState()

    ctx.addPath(CGPath(roundedRect: tile.insetBy(dx: 3, dy: 3), cornerWidth: 182, cornerHeight: 182,
                       transform: nil))
    ctx.setStrokeColor(color(0xffffff, 0.1))
    ctx.setLineWidth(4)
    ctx.strokePath()
    return ctx.makeImage()!
}

func resized(_ image: CGImage, _ size: Int) -> CGImage {
    let ctx = context(size, size)
    ctx.draw(image, in: CGRect(x: 0, y: 0, width: size, height: size))
    return ctx.makeImage()!
}

// MARK: - Window background

/// 860 x 520 points at 2x. The left part, behind the emblem, glows; the right,
/// behind the controls, stays darker.
func drawBackground() -> CGImage {
    let w = 1720, h = 1040
    let ctx = context(w, h)
    let rect = CGRect(x: 0, y: 0, width: w, height: h)
    ctx.draw(texture(w, h) { scale(stoneWall($0, $1, block: 150), 0.62) }, in: rect)

    // Iron band along the bottom; the launcher puts its footer on it
    let band = CGRect(x: 0, y: 0, width: CGFloat(w), height: 70)
    ctx.saveGState()
    ctx.setShadow(offset: CGSize(width: 0, height: 6), blur: 14, color: color(0x000000, 0.8))
    ctx.addRect(band)
    ctx.setFillColor(color(0x1a1512))
    ctx.fillPath()
    ctx.restoreGState()
    fill(ctx, CGPath(rect: band, transform: nil), with: texture(w, 70, rustedIron), in: band)
    ctx.saveGState()
    ctx.addRect(band)
    ctx.clip()
    ctx.drawLinearGradient(gradient([(0xffffff, 0.22, 0), (0xffffff, 0, 0.3), (0x000000, 0.5, 1)]),
                           start: CGPoint(x: 0, y: 70), end: CGPoint(x: 0, y: 0), options: [])
    ctx.restoreGState()

    // Lava light from below the emblem, then darkness at the edges
    let heart = CGPoint(x: 420, y: 150)
    ctx.setBlendMode(.screen)
    ctx.drawRadialGradient(gradient([(0xff5a1a, 0.75, 0), (0xb3240c, 0.38, 0.4), (0x000000, 0, 1)]),
                           startCenter: heart, startRadius: 0, endCenter: heart, endRadius: 1000, options: [])
    ctx.drawLinearGradient(gradient([(0xff3c0a, 0.45, 0), (0x8a1a06, 0.15, 0.3), (0x000000, 0, 0.6)]),
                           start: CGPoint(x: 0, y: 0), end: CGPoint(x: 0, y: CGFloat(h)), options: [])
    ctx.setBlendMode(.normal)
    ctx.drawLinearGradient(gradient([(0x000000, 0, 0.35), (0x000000, 0.55, 1)]),
                           start: CGPoint(x: 0, y: 0), end: CGPoint(x: CGFloat(w), y: 0), options: [])
    ctx.drawRadialGradient(gradient([(0x000000, 0, 0.5), (0x000000, 0.7, 1)]),
                           startCenter: CGPoint(x: w / 2, y: h / 2), startRadius: 0,
                           endCenter: CGPoint(x: w / 2, y: h / 2), endRadius: CGFloat(w) * 0.62, options: [])
    embers(ctx, count: 90, in: CGRect(x: 0, y: 70, width: 1000, height: 900), seed: 3, size: 3.5)
    return ctx.makeImage()!
}

// MARK: - Output

func write(_ image: CGImage, _ type: NSBitmapImageRep.FileType, to url: URL,
           _ properties: [NSBitmapImageRep.PropertyKey: Any] = [:]) {
    try! NSBitmapImageRep(cgImage: image).representation(using: type, properties: properties)!.write(to: url)
}

let outDir = URL(fileURLWithPath: CommandLine.arguments.count > 1 ? CommandLine.arguments[1] : ".")
let iconset = FileManager.default.temporaryDirectory.appendingPathComponent("AppIcon.iconset")
try? FileManager.default.removeItem(at: iconset)
try! FileManager.default.createDirectory(at: iconset, withIntermediateDirectories: true)

let icon = drawIcon()
for base in [16, 32, 128, 256, 512] {
    write(resized(icon, base), .png, to: iconset.appendingPathComponent("icon_\(base)x\(base).png"))
    write(resized(icon, base * 2), .png, to: iconset.appendingPathComponent("icon_\(base)x\(base)@2x.png"))
}
let iconutil = Process()
iconutil.executableURL = URL(fileURLWithPath: "/usr/bin/iconutil")
iconutil.arguments = ["-c", "icns", iconset.path, "-o", outDir.appendingPathComponent("AppIcon.icns").path]
try! iconutil.run()
iconutil.waitUntilExit()

let emblem = context(1024, 1024)
drawEmblem(emblem)
write(resized(emblem.makeImage()!, 640), .png, to: outDir.appendingPathComponent("Emblem.png"))
write(drawBackground(), .jpeg, to: outDir.appendingPathComponent("Background.jpg"), [.compressionFactor: 0.82])
write(icon, .png, to: FileManager.default.temporaryDirectory.appendingPathComponent("AppIcon-preview.png"))
print("Wrote AppIcon.icns, Emblem.png and Background.jpg to \(outDir.path)")
