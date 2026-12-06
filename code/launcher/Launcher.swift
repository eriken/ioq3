import AppKit
import Combine

enum Game: String, CaseIterable, Identifiable {
    case quake3 = "baseq3"
    case teamArena = "missionpack"

    var id: String { rawValue }

    var title: String {
        switch self {
        case .quake3: return "Quake III Arena"
        case .teamArena: return "Team Arena"
        }
    }
}

/// What the chosen folder contains.
struct GameData: Equatable {
    enum Level { case missing, incomplete, ready }

    let folder: URL?
    let level: Level
    let summary: String
    let hasTeamArena: Bool

    /// The folder holding baseq3, given the folder the user picked (which may
    /// be baseq3 or missionpack itself).
    static func root(of folder: URL) -> URL {
        let name = folder.lastPathComponent.lowercased()
        if name == Game.quake3.rawValue || name == Game.teamArena.rawValue {
            return folder.deletingLastPathComponent()
        }
        return folder
    }

    static func inspect(_ folder: URL?) -> GameData {
        guard let folder = folder else {
            return GameData(folder: nil, level: .missing,
                            summary: "Choose the folder with your Quake III game data.",
                            hasTeamArena: false)
        }

        let fm = FileManager.default
        let base = folder.appendingPathComponent(Game.quake3.rawValue)
        func exists(_ url: URL) -> Bool { fm.fileExists(atPath: url.path) }

        guard exists(base.appendingPathComponent("pak0.pk3")) else {
            return GameData(folder: folder, level: .missing,
                            summary: "No baseq3/pak0.pk3 in this folder.",
                            hasTeamArena: false)
        }

        let teamArena = exists(folder.appendingPathComponent(Game.teamArena.rawValue)
                                     .appendingPathComponent("pak0.pk3"))
        let missing = (1...8).filter { !exists(base.appendingPathComponent("pak\($0).pk3")) }
        if !missing.isEmpty {
            return GameData(folder: folder, level: .incomplete,
                            summary: "pak1–pak8.pk3 from the 1.32 point release are missing; online play needs them.",
                            hasTeamArena: teamArena)
        }

        return GameData(folder: folder, level: .ready,
                        summary: teamArena ? "Quake III Arena and Team Arena found."
                                           : "Quake III Arena found.",
                        hasTeamArena: teamArena)
    }
}

final class Launcher: ObservableObject {
    static let shared = Launcher()

    enum Phase { case idle, launching, running }

    @Published private(set) var data: GameData
    @Published private(set) var phase: Phase = .idle
    @Published var message: String?
    /// The setup is shown when there's no game data, or when asked for.
    @Published var showSetup = false
    @Published var game: Game {
        didSet { UserDefaults.standard.set(game.rawValue, forKey: Self.gameKey) }
    }

    let engineURL: URL
    let engineID: String?

    private static let folderKey = "GameDataFolder"
    private static let gameKey = "Game"
    private var observers: [NSObjectProtocol] = []

    /// The engine's default home path, which it always searches.
    static let homePath = FileManager.default
        .urls(for: .applicationSupportDirectory, in: .userDomainMask)[0]
        .appendingPathComponent("Quake3")

    /// Where the setup imports game data to.
    static var importTarget = homePath

    lazy var setup = Setup(target: Self.importTarget) { [weak self] folder in
        self?.setFolder(folder)
        self?.showSetup = false
    }

    var needsSetup: Bool { showSetup || data.level == .missing }

    private init() {
        engineURL = Bundle.main.bundleURL
            .appendingPathComponent("Contents/Helpers/ioquake3.app")
        engineID = Bundle(url: engineURL)?.bundleIdentifier

        let defaults = UserDefaults.standard
        var folder = defaults.string(forKey: Self.folderKey).map { URL(fileURLWithPath: $0) }
        if folder == nil {
            folder = Self.candidates.first { GameData.inspect($0).level != .missing }
        }
        data = GameData.inspect(folder)
        game = Game(rawValue: defaults.string(forKey: Self.gameKey) ?? "") ?? .quake3

        watchEngine()
    }

    /// Where the game data is usually found.
    private static var candidates: [URL] {
        let support = FileManager.default
            .urls(for: .applicationSupportDirectory, in: .userDomainMask)[0]
        return [
            homePath,
            support.appendingPathComponent("Steam/steamapps/common/Quake 3 Arena"),
            URL(fileURLWithPath: "/Applications/Quake3"),
            URL(fileURLWithPath: "/Applications/Quake III Arena"),
        ]
    }

    var engineAvailable: Bool { engineID != nil }

    var canPlay: Bool {
        engineAvailable && data.level != .missing && phase == .idle
    }

    func setFolder(_ url: URL) {
        let root = GameData.root(of: url)
        UserDefaults.standard.set(root.path, forKey: Self.folderKey)
        data = GameData.inspect(root)
        if game == .teamArena && !data.hasTeamArena {
            game = .quake3
        }
    }

    func refresh() {
        data = GameData.inspect(data.folder)
    }

    func chooseFolder() {
        let panel = NSOpenPanel()
        panel.canChooseDirectories = true
        panel.canChooseFiles = false
        panel.allowsMultipleSelection = false
        panel.prompt = "Choose"
        panel.message = "Choose the folder that contains baseq3 (and missionpack for Team Arena)."
        panel.directoryURL = data.folder ?? Self.homePath
        if panel.runModal() == .OK, let url = panel.url {
            setFolder(url)
        }
    }

    func play(uri: String? = nil) {
        refresh()
        guard canPlay, let folder = data.folder else {
            if phase != .idle {
                message = uri == nil ? nil : "Quit the game first to follow that link."
            } else if data.level == .missing {
                message = "Choose your game data before playing."
            }
            return
        }

        var arguments = ["+set", "fs_datapath", folder.path]
        if game == .teamArena && data.hasTeamArena {
            arguments += ["+set", "fs_game", Game.teamArena.rawValue]
        }
        // The engine ignores everything after --uri, so it goes last
        if let uri = uri {
            arguments += ["--uri", uri]
        }

        let configuration = NSWorkspace.OpenConfiguration()
        configuration.arguments = arguments
        configuration.activates = true

        message = nil
        phase = .launching
        NSWorkspace.shared.openApplication(at: engineURL, configuration: configuration) { app, error in
            DispatchQueue.main.async {
                if let error = error {
                    self.phase = .idle
                    self.message = "Couldn't start the game: \(error.localizedDescription)"
                } else if app?.isTerminated == false {
                    self.phase = .running
                } else {
                    self.updatePhase()
                }
            }
        }
    }

    func openHomeFolder() {
        try? FileManager.default.createDirectory(at: Self.homePath, withIntermediateDirectories: true)
        NSWorkspace.shared.open(Self.homePath)
    }

    private func isEngine(_ note: Notification) -> Bool {
        let app = note.userInfo?[NSWorkspace.applicationUserInfoKey] as? NSRunningApplication
        return app?.bundleIdentifier != nil && app?.bundleIdentifier == engineID
    }

    private func updatePhase() {
        guard let id = engineID else { return }
        let running = NSRunningApplication.runningApplications(withBundleIdentifier: id)
            .contains { !$0.isTerminated }
        if running {
            phase = .running
        } else if phase == .running {
            phase = .idle
        }
    }

    private func watchEngine() {
        let center = NSWorkspace.shared.notificationCenter
        observers.append(center.addObserver(forName: NSWorkspace.didLaunchApplicationNotification,
                                            object: nil, queue: .main) { [weak self] note in
            guard let self = self, self.isEngine(note) else { return }
            self.phase = .running
        })
        observers.append(center.addObserver(forName: NSWorkspace.didTerminateApplicationNotification,
                                            object: nil, queue: .main) { [weak self] note in
            guard let self = self, self.isEngine(note) else { return }
            self.phase = .idle
            self.refresh()
            NSApp.activate(ignoringOtherApps: true)
        })
        updatePhase()
    }
}
