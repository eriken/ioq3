// Rocket Arena's maps come from the Rocket Arena 3 mod, which is freely
// distributable with its readme. The launcher builds the map pack the game
// reads (see MapPack.swift) from a copy of the mod in the game data's arena
// folder, or else from the original ra3180.zip, downloaded from our mirror
// and checked against a pinned hash.

import AppKit
import Combine
import CryptoKit

final class RocketArena: NSObject, ObservableObject, URLSessionDownloadDelegate {
    enum State: Equatable { case checking, missing, outdated, installed, working }

    static let downloadURL = URL(string: "https://github.com/eriken/rocket-arena-3/releases/download/v1.80/ra3180.zip")!
    static let downloadSHA256 = "95d590cb516b01355ef38ccf54427961c69b0a596b41a6137135451891533a29"
    static let mirrorPage = URL(string: "https://github.com/eriken/rocket-arena-3")!

    @Published private(set) var state: State = .checking
    @Published private(set) var status = ""
    /// 0...1 while working, or nil when the step can't tell
    @Published private(set) var progress: Double?
    @Published var error: String?

    private var dataFolder: URL?
    private var download: URLSessionDownloadTask?
    private var downloadDone: ((Result<URL, Error>) -> Void)?
    private var pack: MapPack?
    private var work: URL?

    private static var home: URL { Launcher.homePath }
    private static var output: URL {
        home.appendingPathComponent("baseq3").appendingPathComponent(MapPack.fileName)
    }
    private static var bspc: URL? {
        let url = Bundle.main.bundleURL.appendingPathComponent("Contents/Helpers/bspc")
        return FileManager.default.isExecutableFile(atPath: url.path) ? url : nil
    }

    var isWorking: Bool { state == .working }

    // MARK: Checking

    /// Looks for a map pack where the game reads it, and whether it's
    /// recent enough to have the team sizes Skirmish reads.
    func refresh(dataFolder: URL?) {
        self.dataFolder = dataFolder
        guard state != .working else { return }
        let packs = ([dataFolder, Self.home].compactMap { $0 })
            .map { $0.appendingPathComponent("baseq3").appendingPathComponent(MapPack.fileName) }
            .filter { FileManager.default.fileExists(atPath: $0.path) }
        DispatchQueue.global(qos: .userInitiated).async {
            let state: State
            if packs.isEmpty {
                state = .missing
            } else {
                state = packs.contains { Self.isCurrent(arenaFile: Self.arenaFile(in: $0)) } ? .installed : .outdated
            }
            DispatchQueue.main.async {
                if self.state != .working { self.state = state }
            }
        }
    }

    /// Recent enough: team sizes for Skirmish, rocket jumps for bots
    private static func isCurrent(arenaFile: String) -> Bool {
        arenaFile.contains("teamsize") && arenaFile.contains(MapPack.rocketJumpMark)
    }

    private static func arenaFile(in pack: URL) -> String {
        let process = Process()
        process.executableURL = URL(fileURLWithPath: "/usr/bin/unzip")
        process.arguments = ["-p", pack.path, MapPack.arenaFile]
        let output = Pipe()
        process.standardOutput = output
        process.standardError = FileHandle.nullDevice
        guard (try? process.run()) != nil else { return "" }
        let data = output.fileHandleForReading.readDataToEndOfFile()
        process.waitUntilExit()
        return String(decoding: data, as: UTF8.self)
    }

    /// A copy of the mod already in the game data, as the mod installs it
    private var localMod: URL? {
        [dataFolder, Self.home].compactMap { $0?.appendingPathComponent("arena") }
            .first { !MapPack.mapPk3s(in: $0).isEmpty }
    }

    var summary: String {
        switch state {
        case .checking: return "Looking for the Rocket Arena maps…"
        case .missing: return localMod == nil ? "Not installed. Install downloads Rocket Arena 3 and builds its maps."
                                              : "Not installed. Install builds the maps from your Rocket Arena 3."
        case .outdated: return "The maps are from an older version. Rebuild them so bots can rocket jump."
        case .installed: return "Installed. Pick Rocket Arena under Game Type in Skirmish."
        case .working: return status
        }
    }

    // MARK: Installing

    func install() {
        guard state != .working, let data = dataFolder else { return }
        error = nil
        state = .working
        progress = nil
        let fm = FileManager.default
        let work = fm.temporaryDirectory.appendingPathComponent("ra3-install-\(UUID().uuidString)")
        self.work = work
        try? fm.createDirectory(at: work, withIntermediateDirectories: true)

        if let mod = localMod {
            build(from: mod, baseq3: data.appendingPathComponent("baseq3"))
            return
        }
        guard !Self.downloadSHA256.isEmpty else {
            finish(error: "Rocket Arena 3 isn't available to download yet. Put its files in \(Launcher.homePath.path)/arena and try again.")
            return
        }
        status = "Downloading Rocket Arena 3…"
        progress = 0
        fetch { [weak self] result in
            guard let self = self else { return }
            switch result {
            case .failure(let error):
                self.finish(error: (error as? URLError)?.code == .cancelled ? nil
                            : "The download failed: \(error.localizedDescription)")
            case .success(let zip):
                self.status = "Unpacking Rocket Arena 3…"
                self.progress = nil
                DispatchQueue.global(qos: .userInitiated).async {
                    let result = Self.unpack(zip, into: work.appendingPathComponent("mod"))
                    DispatchQueue.main.async {
                        switch result {
                        case .failure(let error): self.finish(error: error.localizedDescription)
                        case .success(let mod): self.build(from: mod, baseq3: data.appendingPathComponent("baseq3"))
                        }
                    }
                }
            }
        }
    }

    func cancel() {
        download?.cancel()
        pack?.cancel()
    }

    private func build(from mod: URL, baseq3: URL) {
        guard state == .working else { return }
        let pack = MapPack(source: mod, baseq3: baseq3, output: Self.output, bspc: Self.bspc)
        pack.onStage = { [weak self] stage in
            DispatchQueue.main.async {
                guard let self = self, self.state == .working else { return }
                switch stage {
                case .reading:
                    self.status = "Reading the maps…"
                    self.progress = nil
                case .navigation(let done, let total):
                    self.status = "Building bot navigation (\(done) of \(total) maps)…"
                    self.progress = total > 0 ? Double(done) / Double(total) : nil
                case .writing:
                    self.status = "Writing the map pack…"
                    self.progress = nil
                }
            }
        }
        self.pack = pack
        DispatchQueue.global(qos: .userInitiated).async {
            var message: String?
            do {
                try pack.build()
            } catch is CancellationError {
            } catch {
                message = error.localizedDescription
            }
            DispatchQueue.main.async { self.finish(error: message) }
        }
    }

    private func finish(error: String?) {
        if let work = work { try? FileManager.default.removeItem(at: work) }
        work = nil
        pack = nil
        download = nil
        self.error = error
        status = ""
        progress = nil
        state = .checking
        refresh(dataFolder: dataFolder)
    }

    /// Unpacks the zip and returns the folder holding its ra3map*.pk3s.
    private static func unpack(_ zip: URL, into folder: URL) -> Result<URL, Error> {
        do {
            try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
            let process = Process()
            process.executableURL = URL(fileURLWithPath: "/usr/bin/ditto")
            process.arguments = ["-x", "-k", zip.path, folder.path]
            try process.run()
            process.waitUntilExit()
            guard process.terminationStatus == 0 else { throw MapPackError("Couldn't unpack ra3180.zip.") }
            guard let mod = find(in: folder) else { throw MapPackError("ra3180.zip has no Rocket Arena maps.") }
            return .success(mod)
        } catch {
            return .failure(error)
        }
    }

    private static func find(in folder: URL, depth: Int = 3) -> URL? {
        if !MapPack.mapPk3s(in: folder).isEmpty { return folder }
        guard depth > 0, let items = try? FileManager.default.contentsOfDirectory(
            at: folder, includingPropertiesForKeys: [.isDirectoryKey]) else { return nil }
        for item in items where (try? item.resourceValues(forKeys: [.isDirectoryKey]).isDirectory) == true {
            if let found = find(in: item, depth: depth - 1) { return found }
        }
        return nil
    }

    // MARK: Downloading

    private func fetch(_ done: @escaping (Result<URL, Error>) -> Void) {
        downloadDone = done
        let session = URLSession(configuration: .ephemeral, delegate: self, delegateQueue: .main)
        let task = session.downloadTask(with: Self.downloadURL)
        download = task
        task.resume()
        session.finishTasksAndInvalidate()
    }

    func urlSession(_ session: URLSession, downloadTask: URLSessionDownloadTask,
                    didWriteData bytesWritten: Int64, totalBytesWritten: Int64, totalBytesExpectedToWrite: Int64) {
        guard totalBytesExpectedToWrite > 0 else { return }
        progress = Double(totalBytesWritten) / Double(totalBytesExpectedToWrite)
        status = String(format: "Downloading Rocket Arena 3 (%.0f of %.0f MB)…",
                        Double(totalBytesWritten) / 1_000_000, Double(totalBytesExpectedToWrite) / 1_000_000)
    }

    func urlSession(_ session: URLSession, downloadTask: URLSessionDownloadTask, didFinishDownloadingTo location: URL) {
        // The file is gone once this returns, so move it first
        guard let work = work else { return }
        let zip = work.appendingPathComponent("ra3180.zip")
        let status = (downloadTask.response as? HTTPURLResponse)?.statusCode ?? 0
        do {
            guard status == 200 else { throw MapPackError("The server answered \(status).") }
            try FileManager.default.moveItem(at: location, to: zip)
            guard Self.sha256(of: zip) == Self.downloadSHA256 else {
                throw MapPackError("The downloaded file isn't the expected ra3180.zip.")
            }
            downloadDone?(.success(zip))
        } catch {
            downloadDone?(.failure(error))
        }
        downloadDone = nil
    }

    func urlSession(_ session: URLSession, task: URLSessionTask, didCompleteWithError error: Error?) {
        if let error = error {
            downloadDone?(.failure(error))
            downloadDone = nil
        }
    }

    private static func sha256(of file: URL) -> String {
        guard let handle = try? FileHandle(forReadingFrom: file) else { return "" }
        defer { try? handle.close() }
        var hash = SHA256()
        while let chunk = try? handle.read(upToCount: 1 << 20), !chunk.isEmpty {
            hash.update(data: chunk)
        }
        return hash.finalize().map { String(format: "%02x", $0) }.joined()
    }
}
