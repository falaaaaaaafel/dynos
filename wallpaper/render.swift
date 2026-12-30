// Merender wallpaper DynOS dengan Metal. macOS saja, tanpa paket tambahan.
// swiftc -O render.swift -o render && ./render seri.metal KELUARAN LEBAR TINGGI SAMPEL jpg|png [nomor...]
import Foundation; import Metal; import ImageIO; import UniformTypeIdentifiers
let nama = ["kabut-senja", "kabut-fajar", "kabut-laut", "kabut-persik", "bukit-petang", "bukit-subuh", "bukit-bulan", "bukit-rimba", "pulau-gerhana", "pulau-riak", "pulau-lorong", "pulau-mutiara", "kaca-lensa", "kaca-embun", "kaca-hujan", "kaca-pil",
            "lipatan-malam", "lipatan-pagi", "lipatan-bara", "lipatan-pasir", "garis-kontur", "garis-gema", "garis-riak", "garis-angin", "ubin-malam", "ubin-siang", "ubin-purnama", "ubin-ombak"]
struct U { var w: UInt32, h: UInt32, id: UInt32, s: UInt32, n: UInt32 }
let a = CommandLine.arguments, W = Int(a[3])!, H = Int(a[4])!, N = Int(a[5])!, ext = a[6], ids = a.count > 7 ? a[7...].map { Int($0)! } : Array(0..<28)
let dev = MTLCreateSystemDefaultDevice()!, q = dev.makeCommandQueue()!, lib = try! dev.makeLibrary(source: String(contentsOfFile: a[1], encoding: .utf8), options: nil)
let k1 = try! dev.makeComputePipelineState(function: lib.makeFunction(name: "gambar")!), k2 = try! dev.makeComputePipelineState(function: lib.makeFunction(name: "selesai")!)
let acc = dev.makeBuffer(length: W * H * 16, options: .storageModePrivate)!, out = dev.makeBuffer(length: W * H * 4, options: .storageModeShared)!
func jalan(_ k: MTLComputePipelineState, _ b: [MTLBuffer], _ u: U) {
    var u = u; let c = q.makeCommandBuffer()!, e = c.makeComputeCommandEncoder()!; e.setComputePipelineState(k)
    for (i, x) in b.enumerated() { e.setBuffer(x, offset: 0, index: i) }; e.setBytes(&u, length: MemoryLayout<U>.size, index: b.count)
    e.dispatchThreads(MTLSize(width: W, height: H, depth: 1), threadsPerThreadgroup: MTLSize(width: 16, height: 16, depth: 1)); e.endEncoding(); c.commit(); c.waitUntilCompleted()
    if let x = c.error { print("GAGAL GPU:", x); exit(1) }
}
for id in ids {
    let t = Date(); var u = U(w: UInt32(W), h: UInt32(H), id: UInt32(id), s: 0, n: UInt32(N))
    for s in 0..<N { u.s = UInt32(s); jalan(k1, [acc], u) }; jalan(k2, [acc, out], u)
    let cs = CGColorSpace(name: CGColorSpace.sRGB)!, d = CGDataProvider(data: NSData(bytesNoCopy: out.contents(), length: W * H * 4, freeWhenDone: false))!
    let im = CGImage(width: W, height: H, bitsPerComponent: 8, bitsPerPixel: 32, bytesPerRow: W * 4, space: cs, bitmapInfo: CGBitmapInfo(rawValue: CGImageAlphaInfo.noneSkipLast.rawValue), provider: d, decode: nil, shouldInterpolate: false, intent: .defaultIntent)!
    let f = URL(fileURLWithPath: a[2]).appendingPathComponent("\(nama[id]).\(ext)"), w = CGImageDestinationCreateWithURL(f as CFURL, (ext == "png" ? UTType.png : UTType.jpeg).identifier as CFString, 1, nil)!
    CGImageDestinationAddImage(w, im, [kCGImageDestinationLossyCompressionQuality: 0.93] as CFDictionary); guard CGImageDestinationFinalize(w) else { print("GAGAL simpan", f.path); exit(1) }
    print(id, nama[id], String(format: "%.1f dtk", Date().timeIntervalSince(t)))
}
