// The ioquake3 launcher: picks the game data folder and starts the game app
// bundled in Contents/Helpers.

import AppKit
import SwiftUI

@main
struct LauncherApp: App {
    @NSApplicationDelegateAdaptor(AppDelegate.self) private var appDelegate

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
