// Builds the Rocket Arena map pack, as misc/rocket-arena/install-maps.py
// does: Rocket Arena 3's map pk3s become one pk3 in baseq3 with
//   - each map pk3's files, except any file the base game already has
//     (some carry copies, one an older version of a base shader file that
//     would break base maps);
//   - shaders from those left-out shader files that the base game lacks;
//   - bot navigation (maps/*.aas), built with bspc;
//   - scripts/rocketarena.arena, which lists the maps under "Rocket Arena"
//     in Skirmish, with each map's arenas and team sizes.
// Nothing of Rocket Arena 3's menus or game code is copied. pk3s are zip
// files, read with /usr/bin/unzip and written with /usr/bin/zip.

import Foundation

struct MapPackError: LocalizedError {
    let errorDescription: String?
    init(_ message: String) { errorDescription = message }
}

final class MapPack {
    static let fileName = "zz-rocket-arena-maps.pk3"
    static let arenaFile = "scripts/rocketarena.arena"
    /// In the arena file of a pack whose bot navigation has rocket jumps
    static let rocketJumpMark = "navigation: rocket jumps"

    enum Stage { case reading, navigation(done: Int, total: Int), writing }

    /// Folder with ra3map*.pk3 (Rocket Arena 3's arena folder)
    let source: URL
    /// The game's baseq3, holding pak*.pk3
    let baseq3: URL
    /// Where the pack goes
    let output: URL
    /// bspc built with misc/rocket-arena/bspc-macos.patch; without it, the
    /// navigation in an earlier pack at `output` is kept
    let bspc: URL?
    var onStage: (Stage) -> Void = { _ in }

    private let lock = NSLock()
    private var running: [Process] = []
    private var cancelled = false

    init(source: URL, baseq3: URL, output: URL, bspc: URL?) {
        self.source = source
        self.baseq3 = baseq3
        self.output = output
        self.bspc = bspc
    }

    static func mapPk3s(in folder: URL) -> [URL] {
        let items = (try? FileManager.default.contentsOfDirectory(at: folder, includingPropertiesForKeys: nil)) ?? []
        return items.filter {
            let name = $0.lastPathComponent.lowercased()
            return name.hasPrefix("ra3map") && name.hasSuffix(".pk3")
        }.sorted { $0.lastPathComponent < $1.lastPathComponent }
    }

    func cancel() {
        lock.lock()
        cancelled = true
        let processes = running
        lock.unlock()
        processes.forEach { $0.terminate() }
    }

    private func checkCancelled() throws {
        lock.lock(); defer { lock.unlock() }
        if cancelled { throw CancellationError() }
    }

    /// Builds the pack; blocks, so call it off the main thread.
    func build() throws {
        let fm = FileManager.default
        let work = fm.temporaryDirectory.appendingPathComponent("ra3-pack-\(UUID().uuidString)")
        try fm.createDirectory(at: work, withIntermediateDirectories: true)
        defer { try? fm.removeItem(at: work) }
        onStage(.reading)

        // The base game's files and shader names
        let paks = ((try? fm.contentsOfDirectory(at: baseq3, includingPropertiesForKeys: nil)) ?? [])
            .filter { let n = $0.lastPathComponent.lowercased(); return n.hasPrefix("pak") && n.hasSuffix(".pk3") }
            .sorted { $0.lastPathComponent < $1.lastPathComponent }
        guard !paks.isEmpty else { throw MapPackError("No pak*.pk3 in \(baseq3.path).") }
        var baseFiles = Set<String>()
        var baseShaders = Set<String>()
        let baseScripts = work.appendingPathComponent("base")
        for (i, pak) in paks.enumerated() {
            try checkCancelled()
            baseFiles.formUnion(try Self.list(pak).map { $0.lowercased() })
            let dir = baseScripts.appendingPathComponent("\(i)")
            try Self.unzip(pak, to: dir, only: ["scripts/*.shader"])
            for file in Self.files(in: dir) where file.lowercased().hasSuffix(".shader") {
                let data = try Data(contentsOf: dir.appendingPathComponent(file))
                baseShaders.formUnion(Self.shaders(in: data).map(\.name))
            }
        }

        let maps = Self.mapPk3s(in: source)
        guard !maps.isEmpty else { throw MapPackError("No ra3map*.pk3 in \(source.path).") }

        // Each map pk3's files go into the staging folder, the first copy of
        // a name winning, except those the base game has
        let stage = work.appendingPathComponent("pack")
        try fm.createDirectory(at: stage, withIntermediateDirectories: true)
        var written = Set<String>()
        func add(_ name: String, _ data: Data) throws {
            guard written.insert(name.lowercased()).inserted else { return }
            let url = stage.appendingPathComponent(name)
            try fm.createDirectory(at: url.deletingLastPathComponent(), withIntermediateDirectories: true)
            try data.write(to: url)
        }
        var arenas: [(map: String, title: String, names: [String], sizes: [Int])] = []
        var bsps: [(name: String, data: Data)] = []
        for map in maps {
            try checkCancelled()
            let pk3 = map.deletingPathExtension().lastPathComponent
            let dir = work.appendingPathComponent("maps/\(pk3)")
            try Self.unzip(map, to: dir)
            for name in Self.files(in: dir) {
                let data = try Data(contentsOf: dir.appendingPathComponent(name))
                let low = name.lowercased()
                if baseFiles.contains(low) {
                    if low.hasSuffix(".shader") {
                        let extra = Self.shaders(in: data).filter { !baseShaders.contains($0.name) }
                        if !extra.isEmpty {
                            var text = Data(extra.map(\.text).joined(separator: Data("\n\n".utf8)))
                            text.append(0x0a)
                            try add("scripts/\(pk3)_extra.shader", text)
                        }
                    }
                    continue
                }
                let wasNew = !written.contains(low)
                try add(name, data)
                if wasNew, low.hasPrefix("maps/"), low.hasSuffix(".bsp") {
                    let m = ((name as NSString).lastPathComponent as NSString).deletingPathExtension
                    let info = Self.mapInfo(data)
                    arenas.append((m, info.title.isEmpty ? m : info.title, info.names, info.sizes))
                    bsps.append((m, data))
                }
            }
            try? fm.removeItem(at: dir)
        }

        // Bot navigation: build it, or keep what an earlier pack has
        var aas: [String: Data] = [:]
        if let bspc = bspc {
            aas = try buildNavigation(bspc, bsps, in: work.appendingPathComponent("aas"))
        } else if fm.fileExists(atPath: output.path) {
            let dir = work.appendingPathComponent("old")
            try Self.unzip(output, to: dir, only: ["maps/*.aas"])
            for name in Self.files(in: dir) {
                let m = ((name as NSString).lastPathComponent as NSString).deletingPathExtension
                aas[m] = try Data(contentsOf: dir.appendingPathComponent(name))
            }
        }
        for (m, data) in aas.sorted(by: { $0.key < $1.key }) {
            try add("maps/\(m).aas", data)
        }

        // "arenas" and "arena<n>" name the arenas for Skirmish's "Start In";
        // "teamsize<n>" says how many bots it adds. The first line marks
        // navigation built with rocket jumps (see RocketArena.isCurrent).
        var text = bspc != nil ? "// \(Self.rocketJumpMark)\n\n" : ""
        for a in arenas.sorted(by: { $0.map < $1.map }) {
            text += "{\nmap \"\(a.map)\"\nlongname \"\(a.title)\"\ntype \"ra3\"\narenas \"\(a.names.count)\"\n"
            for (i, n) in a.names.enumerated() { text += "arena\(i + 1) \"\(n)\"\n" }
            for (i, n) in a.sizes.enumerated() { text += "teamsize\(i + 1) \"\(n)\"\n" }
            text += "}\n\n"
        }
        try add(Self.arenaFile, text.data(using: .isoLatin1) ?? Data(text.utf8))

        try checkCancelled()
        onStage(.writing)
        let temporary = output.deletingLastPathComponent()
            .appendingPathComponent(".\(output.lastPathComponent).tmp")
        try? fm.removeItem(at: temporary)
        try fm.createDirectory(at: output.deletingLastPathComponent(), withIntermediateDirectories: true)
        // Pictures are stored, everything else deflated; no folder entries
        try run(URL(fileURLWithPath: "/usr/bin/zip"),
                ["-q", "-r", "-D", "-X", "-n", ".jpg:.JPG:.png:.PNG", temporary.path, "."], in: stage)
        _ = try fm.replaceItemAt(output, withItemAt: temporary)
    }

    // MARK: bspc

    private func buildNavigation(_ bspc: URL, _ bsps: [(name: String, data: Data)], in work: URL) throws -> [String: Data] {
        let fm = FileManager.default
        var results: [String: Data] = [:]
        var done = 0
        onStage(.navigation(done: 0, total: bsps.count))
        let queue = OperationQueue()
        queue.maxConcurrentOperationCount = max(1, ProcessInfo.processInfo.activeProcessorCount - 2)
        for (name, data) in bsps {
            queue.addOperation { [self] in
                let dir = work.appendingPathComponent(name)
                let bsp = dir.appendingPathComponent("\(name).bsp")
                var aas: Data?
                if (try? checkCancelled()) != nil,
                   (try? fm.createDirectory(at: dir, withIntermediateDirectories: true)) != nil,
                   (try? data.write(to: bsp)) != nil {
                    // -forcesidesvisible: without it bspc drops most of these
                    // maps. ra3map3 and ra3map7 have holes in their outer
                    // walls; BSPC_ALLOW_LEAK (from bspc-macos.patch) builds
                    // them anyway. The arenas have no items, so
                    // BSPC_WEAPONJUMP_ALL lets bots rocket jump to any floor.
                    var env = ProcessInfo.processInfo.environment
                    env["BSPC_ALLOW_LEAK"] = "1"
                    env["BSPC_WEAPONJUMP_ALL"] = "1"
                    _ = try? run(bspc, ["-forcesidesvisible", "-bsp2aas", bsp.path, "-output", dir.path],
                                 in: dir, environment: env, check: false)
                    aas = try? Data(contentsOf: dir.appendingPathComponent("\(name).aas"))
                    try? fm.removeItem(at: dir)
                }
                lock.lock()
                if let aas = aas { results[name] = aas }
                done += 1
                let count = done
                lock.unlock()
                onStage(.navigation(done: count, total: bsps.count))
            }
        }
        queue.waitUntilAllOperationsAreFinished()
        try checkCancelled()
        return results
    }

    // MARK: Tools

    @discardableResult
    private func run(_ tool: URL, _ arguments: [String], in folder: URL? = nil,
                     environment: [String: String]? = nil, check: Bool = true) throws -> String {
        let process = Process()
        process.executableURL = tool
        process.arguments = arguments
        process.currentDirectoryURL = folder
        if let environment = environment { process.environment = environment }
        let output = Pipe()
        process.standardOutput = output
        process.standardError = output
        lock.lock()
        if cancelled { lock.unlock(); throw CancellationError() }
        try process.run()
        running.append(process)
        lock.unlock()
        let data = output.fileHandleForReading.readDataToEndOfFile()
        process.waitUntilExit()
        lock.lock()
        running.removeAll { $0 === process }
        lock.unlock()
        try checkCancelled()
        let text = String(decoding: data, as: UTF8.self)
        if check && process.terminationStatus != 0 {
            throw MapPackError("\(tool.lastPathComponent) failed: \(text.trimmingCharacters(in: .whitespacesAndNewlines))")
        }
        return text
    }

    private static func list(_ zip: URL) throws -> [String] {
        let process = Process()
        process.executableURL = URL(fileURLWithPath: "/usr/bin/unzip")
        process.arguments = ["-Z1", zip.path]
        let output = Pipe()
        process.standardOutput = output
        process.standardError = FileHandle.nullDevice
        try process.run()
        let data = output.fileHandleForReading.readDataToEndOfFile()
        process.waitUntilExit()
        guard process.terminationStatus == 0 else { throw MapPackError("Couldn't read \(zip.lastPathComponent).") }
        return String(decoding: data, as: UTF8.self).split(separator: "\n")
            .map(String.init).filter { !$0.hasSuffix("/") }
    }

    private static func unzip(_ zip: URL, to folder: URL, only patterns: [String] = []) throws {
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
        let process = Process()
        process.executableURL = URL(fileURLWithPath: "/usr/bin/unzip")
        // -n: of names differing only in case, the first one wins
        process.arguments = ["-q", "-n", zip.path] + patterns + ["-d", folder.path]
        process.standardOutput = FileHandle.nullDevice
        process.standardError = FileHandle.nullDevice
        try process.run()
        process.waitUntilExit()
        // 11: no file matched the patterns
        guard [0, 1, 11].contains(process.terminationStatus) else {
            throw MapPackError("Couldn't unpack \(zip.lastPathComponent).")
        }
    }

    /// The files under `folder`, as paths relative to it, in a stable order.
    private static func files(in folder: URL) -> [String] {
        let base = folder.standardizedFileURL.resolvingSymlinksInPath().path + "/"
        guard let items = FileManager.default.enumerator(at: folder, includingPropertiesForKeys: [.isRegularFileKey]) else {
            return []
        }
        var out: [String] = []
        for case let url as URL in items {
            guard (try? url.resourceValues(forKeys: [.isRegularFileKey]).isRegularFile) == true else { continue }
            let path = url.standardizedFileURL.resolvingSymlinksInPath().path
            if path.hasPrefix(base) { out.append(String(path.dropFirst(base.count))) }
        }
        return out.sorted()
    }

    // MARK: Parsing

    /// Each shader's name (lowercase) and full text, from a .shader file, in
    /// order; a repeated name keeps its first place and its last text.
    static func shaders(in data: Data) -> [(name: String, text: Data)] {
        // Drop // comments
        var text = [UInt8]()
        text.reserveCapacity(data.count)
        let bytes = [UInt8](data)
        var i = 0
        while i < bytes.count {
            if bytes[i] == 0x2f, i + 1 < bytes.count, bytes[i + 1] == 0x2f {
                while i < bytes.count, bytes[i] != 0x0a { i += 1 }
            } else {
                text.append(bytes[i]); i += 1
            }
        }
        func isSpace(_ c: UInt8) -> Bool { c == 0x20 || (c >= 0x09 && c <= 0x0d) }
        let open: UInt8 = 0x7b, close: UInt8 = 0x7d
        var order: [String] = []
        var texts: [String: Data] = [:]
        i = 0
        let n = text.count
        while i < n {
            var j = i
            while j < n, isSpace(text[j]) { j += 1 }
            let start = j
            while j < n, !isSpace(text[j]), text[j] != open, text[j] != close { j += 1 }
            guard j > start else { break }
            let end = j
            while j < n, isSpace(text[j]) { j += 1 }
            guard j < n, text[j] == open else { break }
            var depth = 1
            j += 1
            while j < n, depth > 0 {
                if text[j] == open { depth += 1 } else if text[j] == close { depth -= 1 }
                j += 1
            }
            let name = String(decoding: text[start..<end], as: UTF8.self).lowercased()
            if texts.updateValue(Data(text[start..<j]), forKey: name) == nil { order.append(name) }
            i = j
        }
        return order.map { ($0, texts[$0]!) }
    }

    /// Players per side for an arena with this many spawn points. Keep in
    /// step with TeamSizeForSpawns() in code/game/g_ra3.c.
    static func teamSize(_ spawns: Int) -> Int {
        spawns >= 30 ? 4 : spawns >= 16 ? 3 : spawns >= 8 ? 2 : 1
    }

    /// The map's title, arena names and team sizes, from its entities.
    static func mapInfo(_ bsp: Data) -> (title: String, names: [String], sizes: [Int]) {
        guard bsp.count >= 16 else { return ("", [], []) }
        func int32(_ at: Int) -> Int {
            Int(Int32(littleEndian: bsp.withUnsafeBytes { $0.loadUnaligned(fromByteOffset: at, as: Int32.self) }))
        }
        let offset = int32(8), length = int32(12)
        guard offset >= 0, length >= 0, offset + length <= bsp.count else { return ("", [], []) }
        let lump = String(data: bsp.subdata(in: offset..<offset + length), encoding: .isoLatin1) ?? ""

        let entityPattern = try! NSRegularExpression(pattern: #"\{([^{}]*)\}"#)
        let pairPattern = try! NSRegularExpression(pattern: #""([^"]*)"\s+"([^"]*)""#)
        let ns = lump as NSString
        var ents: [[String: String]] = []
        for m in entityPattern.matches(in: lump, range: NSRange(location: 0, length: ns.length)) {
            let body = ns.substring(with: m.range(at: 1))
            let nb = body as NSString
            var e: [String: String] = [:]
            for p in pairPattern.matches(in: body, range: NSRange(location: 0, length: nb.length)) {
                e[nb.substring(with: p.range(at: 1))] = nb.substring(with: p.range(at: 2))
            }
            ents.append(e)
        }
        func clean(_ s: String) -> String {
            String(s.filter { $0 != "\\" && $0 != "\"" && $0 != ";" }).trimmingCharacters(in: .whitespacesAndNewlines)
        }
        func number(_ s: String?) -> Int { Int(s ?? "") ?? 0 }
        let world = ents.first ?? [:]
        let count = number(world["arena"])
        var names = (0..<max(count, 0)).map { "Arena \($0 + 1)" }
        // each arena's spectator camera carries its name, as the game reads it
        for e in ents where e["classname"] == "info_player_intermission" {
            if let message = e["message"], !message.isEmpty {
                let a = number(e["arena"])
                if a >= 1 && a <= count { names[a - 1] = String(clean(message).prefix(31)) }
            }
        }
        var spawns = [Int](repeating: 0, count: max(count, 0))
        for e in ents where e["classname"] == "info_player_deathmatch" {
            let a = number(e["arena"])
            if a >= 1 && a <= count { spawns[a - 1] += 1 }
        }
        return (clean(world["message"] ?? ""), names, spawns.map(teamSize))
    }
}
