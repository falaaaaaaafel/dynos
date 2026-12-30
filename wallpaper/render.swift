// Renders the dynOS wallpapers with Metal. macOS only, no extra packages.
// swiftc -O render.swift -o render && ./render series.metal|newton.metal OUTPUT WIDTH HEIGHT SAMPLES jpg|png [number...]
import Foundation; import Metal; import ImageIO; import UniformTypeIdentifiers
let sets = ["series": ["mist-twilight", "mist-dawn", "mist-sea", "mist-peach", "hills-dusk", "hills-dawn", "hills-moon", "hills-forest", "island-eclipse", "island-ripple", "island-tunnel", "island-pearl", "glass-lens", "glass-dew", "glass-rain", "glass-pill",
                       "folds-night", "folds-morning", "folds-ember", "folds-sand", "lines-contour", "lines-echo", "lines-ripple", "lines-wind", "tiles-night", "tiles-day", "tiles-fullmoon", "tiles-wave"],
            "newton": ["prism", "rings", "orbits", "cradle", "wells"].flatMap { ["newton-\($0)-light", "newton-\($0)-dark"] }]
struct U { var w: UInt32, h: UInt32, id: UInt32, s: UInt32, n: UInt32 }
let a = CommandLine.arguments, W = Int(a[3])!, H = Int(a[4])!, N = Int(a[5])!, ext = a[6]
let quality = a[1].hasSuffix("newton.metal") ? 0.97 : 0.93   // Newton has the smoother gradients: finer steps in the JPEG
let names = sets[URL(fileURLWithPath: a[1]).deletingPathExtension().lastPathComponent]!, ids = a.count > 7 ? a[7...].map { Int($0)! } : Array(names.indices)
let dev = MTLCreateSystemDefaultDevice()!, q = dev.makeCommandQueue()!, lib = try! dev.makeLibrary(source: String(contentsOfFile: a[1], encoding: .utf8), options: nil)
let k1 = try! dev.makeComputePipelineState(function: lib.makeFunction(name: "draw")!), k2 = try! dev.makeComputePipelineState(function: lib.makeFunction(name: "finish")!)
let acc = dev.makeBuffer(length: W * H * 16, options: .storageModePrivate)!, out = dev.makeBuffer(length: W * H * 4, options: .storageModeShared)!
func done(_ c: MTLCommandBuffer) { c.commit(); c.waitUntilCompleted(); if let x = c.error { print("GPU FAILED:", x); exit(1) } }
func run(_ k: MTLComputePipelineState, _ b: [MTLBuffer], _ u: U, _ t: MTLTexture? = nil) {
    var u = u; let c = q.makeCommandBuffer()!, e = c.makeComputeCommandEncoder()!; e.setComputePipelineState(k); e.setTexture(t, index: 0)
    for (i, x) in b.enumerated() { e.setBuffer(x, offset: 0, index: i) }; e.setBytes(&u, length: MemoryLayout<U>.size, index: b.count)
    e.dispatchThreads(MTLSize(width: W, height: H, depth: 1), threadsPerThreadgroup: MTLSize(width: 16, height: 16, depth: 1)); e.endEncoding(); done(c)
}
// Light tracing, only for shaders that have a `trace` kernel: it follows each ray through the scene and writes its straight pieces;
// they are then added up as thin lines into a float texture that `draw` reads. RAYS and PIECES must match the shader.
struct Light {
    static let rays = 1 << 17, pieces = 16, batches = 32
    let k: MTLComputePipelineState, r: MTLRenderPipelineState, b: MTLBuffer, t: MTLTexture
    init?() {
        guard let f = lib.makeFunction(name: "trace") else { return nil }; k = try! dev.makeComputePipelineState(function: f)
        let d = MTLRenderPipelineDescriptor(), c = d.colorAttachments[0]!; d.vertexFunction = lib.makeFunction(name: "lineV"); d.fragmentFunction = lib.makeFunction(name: "lineF")
        c.pixelFormat = .rgba32Float; c.isBlendingEnabled = true; c.sourceRGBBlendFactor = .one; c.destinationRGBBlendFactor = .one; c.sourceAlphaBlendFactor = .one; c.destinationAlphaBlendFactor = .one
        r = try! dev.makeRenderPipelineState(descriptor: d); b = dev.makeBuffer(length: Light.rays * Light.pieces * 32, options: .storageModePrivate)!
        let x = MTLTextureDescriptor.texture2DDescriptor(pixelFormat: .rgba32Float, width: W, height: H, mipmapped: true); x.usage = [.renderTarget, .shaderRead]; x.storageMode = .private; t = dev.makeTexture(descriptor: x)!
    }
    func render(_ u: U) {
        var u = u; let c = q.makeCommandBuffer()!, e = c.makeComputeCommandEncoder()!; e.setComputePipelineState(k); e.setBuffer(b, offset: 0, index: 0); e.setBytes(&u, length: MemoryLayout<U>.size, index: 1)
        e.dispatchThreads(MTLSize(width: Light.rays, height: 1, depth: 1), threadsPerThreadgroup: MTLSize(width: 64, height: 1, depth: 1)); e.endEncoding(); done(c)
        let n = Light.rays * Light.pieces / Light.batches
        for i in 0..<Light.batches {   // small batches: a single long one could be stopped by the system
            let c = q.makeCommandBuffer()!, d = MTLRenderPassDescriptor(); d.colorAttachments[0].texture = t; d.colorAttachments[0].loadAction = i == 0 ? .clear : .load; d.colorAttachments[0].storeAction = .store
            let e = c.makeRenderCommandEncoder(descriptor: d)!; e.setRenderPipelineState(r); e.setVertexBuffer(b, offset: 0, index: 0); e.setVertexBytes(&u, length: MemoryLayout<U>.size, index: 1)
            e.drawPrimitives(type: .triangle, vertexStart: i * n * 6, vertexCount: n * 6); e.endEncoding()
            if i == Light.batches - 1 { let m = c.makeBlitCommandEncoder()!; m.generateMipmaps(for: t); m.endEncoding() }; done(c)
        }
    }
}
let light = Light()
for id in ids {
    let t = Date(); var u = U(w: UInt32(W), h: UInt32(H), id: UInt32(id), s: 0, n: UInt32(N)); light?.render(u)
    for s in 0..<N { u.s = UInt32(s); run(k1, [acc], u, light?.t) }; run(k2, [acc, out], u)
    let cs = CGColorSpace(name: CGColorSpace.sRGB)!, d = CGDataProvider(data: NSData(bytesNoCopy: out.contents(), length: W * H * 4, freeWhenDone: false))!
    let im = CGImage(width: W, height: H, bitsPerComponent: 8, bitsPerPixel: 32, bytesPerRow: W * 4, space: cs, bitmapInfo: CGBitmapInfo(rawValue: CGImageAlphaInfo.noneSkipLast.rawValue), provider: d, decode: nil, shouldInterpolate: false, intent: .defaultIntent)!
    let f = URL(fileURLWithPath: a[2]).appendingPathComponent("\(names[id]).\(ext)"), w = CGImageDestinationCreateWithURL(f as CFURL, (ext == "png" ? UTType.png : UTType.jpeg).identifier as CFString, 1, nil)!
    CGImageDestinationAddImage(w, im, [kCGImageDestinationLossyCompressionQuality: quality] as CFDictionary); guard CGImageDestinationFinalize(w) else { print("SAVE FAILED", f.path); exit(1) }
    print(id, names[id], String(format: "%.1f s", Date().timeIntervalSince(t)))
}
