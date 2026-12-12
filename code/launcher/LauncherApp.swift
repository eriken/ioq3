// The ioquake3 launcher: picks the game data folder and starts the game app
// bundled in Contents/Helpers.

import AppKit
import SwiftUI

@main
struct LauncherApp: App {
    @NSApplicationDelegateAdaptor(AppDelegate.self) private var appDelegate

    init() {
        // The window isn't restorable (see WindowConfigurator), so the state
        // macOS saves says there were no windows. Restoring that, as it does
        // when it reopens apps after a restart, would leave the launcher
        // running without a window; ignore it and always open a new one.
        UserDefaults.standard.register(defaults: ["ApplePersistenceIgnoreState": true])
    }

    var body: some Scene {
        WindowGroup {
            LauncherView(launcher: Launcher.shared)
        }
        .windowStyle(.hiddenTitleBar)
        .commands {
            // A single launcher window is enough
            CommandGroup(replacing: .newItem) {}
        }
    }
}

final class AppDelegate: NSObject, NSApplicationDelegate {
    func applicationWillFinishLaunching(_ notification: Notification) {
        // The artwork is dark; keep the window chrome and panels dark too
        NSApp.appearance = NSAppearance(named: .darkAqua)
    }

    func applicationShouldTerminateAfterLastWindowClosed(_ sender: NSApplication) -> Bool {
        true
    }

    // quake3:// links, e.g. quake3://connect/example.com:27960
    func application(_ application: NSApplication, open urls: [URL]) {
        if let url = urls.first {
            Launcher.shared.play(uri: url.absoluteString)
        }
    }
}
