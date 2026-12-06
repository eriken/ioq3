// First-run setup: gets the game data from the copy of Quake III the player
// owns into the engine's home folder. GOG sells it as a Windows installer,
// unpacked with innoextract; Steam's Windows depot is downloaded with
// SteamCMD. Both tools come from Homebrew, which the setup helps install.

import AppKit
import Combine

enum Store: String, CaseIterable, Identifiable {
    case gog, steam
    var id: String { rawValue }
}

final class Setup: ObservableObject {
    enum Step: Equatable {
        case homebrew          // Homebrew is missing
        case store             // GOG or Steam?
        case gog               // needs innoextract, then the installer
        case steam             // needs steamcmd, then a download
        case importing         // unpacking or moving the paks
    }

    @Published private(set) var step: Step = .store
    @Published private(set) var progress: Double = 0
    @Published private(set) var status = ""
    @Published var error: String?
    @Published var steamUser = "" {
        didSet {
            let clean = steamUser.filter { $0.isLetter || $0.isNumber || $0 == "_" }
            if clean != steamUser { steamUser = clean }
        }
    }
    @Published var steamTeamArena = true

    /// Where imported paks go: the engine's home folder, which it always searches.
    let target: URL
    private let onImported: (URL) -> Void
    private var process: Process?
    private var timer: Timer?
    private var homebrewMissing = false

    init(target: URL, onImported: @escaping (URL) -> Void) {
        self.target = target
        self.onImported = onImported
        refresh()
    }

    // MARK: Tools

    /// Homebrew's bin folder (Apple Silicon first)
    var brewBin: URL? {
        ["/opt/homebrew/bin", "/usr/local/bin"].map { URL(fileURLWithPath: $0) }
            .first { FileManager.default.isExecutableFile(atPath: $0.appendingPathComponent("brew").path) }
    }

    func tool(_ name: String) -> URL? {
        guard let bin = brewBin else { return nil }
        let url = bin.appendingPathComponent(name)
        return FileManager.default.isExecutableFile(atPath: url.path) ? url : nil
    }

    var hasInnoextract: Bool { tool("innoextract") != nil }
    var hasSteamCMD: Bool { tool("steamcmd") != nil }

    static let homebrewCommand =
        #"/bin/bash -c "$(curl -fsSL https://raw.githubusercontent.com/Homebrew/install/HEAD/install.sh)""#
    static let innoextractCommand = "brew install innoextract"
    static let steamCMDCommand = "brew install --cask steamcmd"

    /// Re-checks the tools, e.g. after the player installed one in Terminal.
    func refresh() {
        objectWillChange.send()
        homebrewMissing = brewBin == nil
        if homebrewMissing && step != .importing {
            step = .homebrew
        } else if step == .homebrew {
            step = .store
        }
    }

    func copy(_ text: String) {
        NSPasteboard.general.clearContents()
        NSPasteboard.general.setString(text, forType: .string)
    }

    func openTerminal() {
        if let terminal = NSWorkspace.shared.urlForApplication(withBundleIdentifier: "com.apple.Terminal") {
            NSWorkspace.shared.openApplication(at: terminal, configuration: NSWorkspace.OpenConfiguration())
        }
    }

    // MARK: Steps

    func choose(_ store: Store) {
        error = nil
        step = store == .gog ? .gog : .steam
    }

    func back() {
        error = nil
        step = homebrewMissing ? .homebrew : .store
    }

    // MARK: GOG

    func chooseInstaller() {
        let panel = NSOpenPanel()
        panel.canChooseFiles = true
        panel.canChooseDirectories = true
        panel.allowsMultipleSelection = false
        panel.prompt = "Import"
        panel.message = "Choose the GOG installer (setup_quake3_….exe) or the folder it's in."
        panel.directoryURL = FileManager.default.urls(for: .downloadsDirectory, in: .userDomainMask).first
        if panel.runModal() == .OK, let url = panel.url {
            importGOG(from: url)
        }
    }

    /// The installer itself, given it or the folder it's in.
    private func installer(at url: URL) -> URL? {
        var isDirectory: ObjCBool = false
        guard FileManager.default.fileExists(atPath: url.path, isDirectory: &isDirectory) else { return nil }
        if !isDirectory.boolValue {
            return url.pathExtension.lowercased() == "exe" ? url : nil
        }
        let exes = ((try? FileManager.default.contentsOfDirectory(at: url, includingPropertiesForKeys: nil)) ?? [])
            .filter { $0.pathExtension.lowercased() == "exe" }
        return exes.first { $0.lastPathComponent.lowercased().contains("quake") } ?? exes.first
    }

    func importGOG(from url: URL) {
        error = nil
        guard let innoextract = tool("innoextract") else { return }
        guard let exe = installer(at: url) else {
            error = "No GOG installer (.exe) there."
            return
        }

        let filters = ["-I", "app/baseq3", "-I", "app/missionpack"]
        // List first: checks it's the right installer and gives the total size
        let listing = run(innoextract, ["-l"] + filters + [exe.path])
        guard listing.status == 0, listing.output.contains("baseq3/pak0.pk3") else {
            error = "That isn't a Quake III installer from GOG."
            return
        }
        let total = Self.totalSize(of: listing.output)

        let staging = target.appendingPathComponent(".gog-import")
        try? FileManager.default.removeItem(at: staging)
        try? FileManager.default.createDirectory(at: staging, withIntermediateDirectories: true)

        start(innoextract, ["-e", "-L", "-q", "-d", staging.path] + filters + [exe.path],
              status: "Unpacking \(exe.lastPathComponent)…", staging: staging, total: total) { [weak self] in
            self?.finishImport(from: staging.appendingPathComponent("app"), cleanup: staging)
        }
    }

    /// Adds up the "(457 MiB)" sizes in innoextract's listing.
    static func totalSize(of listing: String) -> Double {
        let units: [String: Double] = ["B": 1, "bytes": 1, "KiB": 1024, "MiB": 1_048_576, "GiB": 1_073_741_824]
        var total: Double = 0
        for line in listing.split(separator: "\n") {
            guard let open = line.lastIndex(of: "("), let close = line.lastIndex(of: ")"), open < close else { continue }
            let parts = line[line.index(after: open)..<close].split(separator: " ")
            if parts.count == 2, let value = Double(parts[0]), let unit = units[String(parts[1])] {
                total += value * unit
            }
        }
        return total
    }

    // MARK: Steam

    /// Where SteamCMD downloads to, before the paks are moved into place.
    var steamFolder: URL { target.appendingPathComponent("SteamCMD") }

    var steamCommand: String {
        let user = steamUser.isEmpty ? "YOUR_STEAM_NAME" : steamUser
        var command = "steamcmd +@sSteamCmdForcePlatformType windows"
            + " +force_install_dir \"\(steamFolder.path)\" +login \(user) +app_update 2200 validate"
        if steamTeamArena {
            command += " +app_update 2350 validate"
        }
        return command + " +quit"
    }

    var steamDownloaded: Bool { findGameRoot(in: steamFolder) != nil }

    func importSteam() {
        error = nil
        guard let root = findGameRoot(in: steamFolder) else {
            error = "Nothing downloaded yet. Run the command in Terminal first."
            return
        }
        finishImport(from: root, cleanup: steamFolder)
    }

    /// The folder holding baseq3 within `folder`, a few levels down at most.
    private func findGameRoot(in folder: URL, depth: Int = 3) -> URL? {
        let fm = FileManager.default
        if fm.fileExists(atPath: folder.appendingPathComponent("baseq3/pak0.pk3").path) { return folder }
        guard depth > 0, let items = try? fm.contentsOfDirectory(at: folder, includingPropertiesForKeys: [.isDirectoryKey]) else {
            return nil
        }
        for item in items where (try? item.resourceValues(forKeys: [.isDirectoryKey]).isDirectory) == true {
            if let root = findGameRoot(in: item, depth: depth - 1) { return root }
        }
        return nil
    }

    // MARK: Importing

    /// Moves the paks from `source` (holding baseq3 and maybe missionpack)
    /// into the target, then removes `cleanup`.
    private func finishImport(from source: URL, cleanup: URL) {
        let fm = FileManager.default
        do {
            for game in Game.allCases {
                let from = source.appendingPathComponent(game.rawValue)
                guard let items = try? fm.contentsOfDirectory(at: from, includingPropertiesForKeys: nil) else { continue }
                let to = target.appendingPathComponent(game.rawValue)
                try fm.createDirectory(at: to, withIntermediateDirectories: true)
                for item in items where item.pathExtension.lowercased() == "pk3" {
                    let destination = to.appendingPathComponent(item.lastPathComponent.lowercased())
                    try? fm.removeItem(at: destination)
                    try fm.moveItem(at: item, to: destination)
                }
            }
            try? fm.removeItem(at: cleanup)
            step = .store
            onImported(target)
        } catch {
            step = homebrewMissing ? .homebrew : .store
            self.error = "Couldn't move the game files: \(error.localizedDescription)"
        }
    }

    func cancel() {
        process?.terminate()
    }

    private func start(_ tool: URL, _ arguments: [String], status: String, staging: URL, total: Double,
                       completion: @escaping () -> Void) {
        let process = Process()
        process.executableURL = tool
        process.arguments = arguments
        let errors = Pipe()
        process.standardError = errors
        process.standardOutput = FileHandle.nullDevice

        self.status = status
        progress = 0
        step = .importing
        timer = Timer.scheduledTimer(withTimeInterval: 0.4, repeats: true) { [weak self] _ in
            guard total > 0 else { return }
            self?.progress = min(Self.size(of: staging) / total, 1)
        }

        process.terminationHandler = { process in
            let message = String(data: errors.fileHandleForReading.readDataToEndOfFile(), encoding: .utf8) ?? ""
            DispatchQueue.main.async {
                self.timer?.invalidate()
                self.process = nil
                if process.terminationStatus == 0 {
                    completion()
                } else {
                    try? FileManager.default.removeItem(at: staging)
                    self.step = .gog
                    self.error = process.terminationReason == .uncaughtSignal
                        ? nil : "Unpacking failed. \(message.trimmingCharacters(in: .whitespacesAndNewlines))"
                }
            }
        }
        do {
            try process.run()
            self.process = process
        } catch {
            timer?.invalidate()
            step = .gog
            self.error = "Couldn't run \(tool.lastPathComponent): \(error.localizedDescription)"
        }
    }

    private func run(_ tool: URL, _ arguments: [String]) -> (status: Int32, output: String) {
        let process = Process()
        process.executableURL = tool
        process.arguments = arguments
        let output = Pipe()
        process.standardOutput = output
        process.standardError = output
        guard (try? process.run()) != nil else { return (-1, "") }
        let data = output.fileHandleForReading.readDataToEndOfFile()
        process.waitUntilExit()
        return (process.terminationStatus, String(data: data, encoding: .utf8) ?? "")
    }

    private static func size(of folder: URL) -> Double {
        guard let files = FileManager.default.enumerator(at: folder, includingPropertiesForKeys: [.fileSizeKey]) else {
            return 0
        }
        var total = 0
        for case let file as URL in files {
            total += (try? file.resourceValues(forKeys: [.fileSizeKey]).fileSize) ?? 0
        }
        return Double(total)
    }
}
