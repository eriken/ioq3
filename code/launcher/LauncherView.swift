import SwiftUI

struct LauncherView: View {
    /// The content area, below the title bar. The artwork extends up under
    /// the (transparent) title bar, so the window is a little taller.
    static let size = CGSize(width: 860, height: 490)

    @ObservedObject var launcher: Launcher

    var body: some View {
        VStack(spacing: 0) {
            HStack(spacing: 0) {
                brand
                    .frame(width: 380)
                controls
                    .frame(maxWidth: .infinity)
                    .padding(.trailing, 44)
            }
            .frame(maxHeight: .infinity)
            // On the iron band at the bottom of the artwork
            footer
                .padding(.horizontal, 20)
                .frame(height: 35)
        }
        .frame(width: Self.size.width, height: Self.size.height)
        .background(
            Image(nsImage: Artwork.background)
                .resizable()
                .aspectRatio(contentMode: .fill)
                .ignoresSafeArea()
        )
        .background(WindowConfigurator(size: Self.size))
        .preferredColorScheme(.dark)
        .onAppear { launcher.refresh() }
        .onReceive(NotificationCenter.default.publisher(for: NSApplication.didBecomeActiveNotification)) { _ in
            launcher.refresh()
        }
    }

    // MARK: Left: emblem and name

    private var brand: some View {
        VStack(spacing: 0) {
            Image(nsImage: Artwork.emblem)
                .resizable()
                .frame(width: 250, height: 250)
                .shadow(color: Color.emberGlow.opacity(0.35), radius: 30)

            Text("IOQUAKE3")
                .font(.heading(54))
                .tracking(3)
                .foregroundColor(.clear)
                .overlay(Color.steel.mask(Text("IOQUAKE3").font(.heading(54)).tracking(3)))
                .shadow(color: .black.opacity(0.9), radius: 2, y: 2)
                .shadow(color: Color.emberGlow.opacity(0.35), radius: 14)
                .padding(.top, 4)

            Text("FOR APPLE SILICON")
                .font(.system(size: 11, weight: .bold))
                .tracking(5)
                .foregroundColor(Color.brass)
                .shadow(color: .black, radius: 2, y: 1)
        }
        .padding(.top, 20)
    }

    // MARK: Right: data and Play

    @ViewBuilder
    private var controls: some View {
        if launcher.needsSetup {
            VStack(spacing: 0) {
                Spacer(minLength: 0)
                SetupView(setup: launcher.setup, launcher: launcher)
                Spacer(minLength: 0)
            }
            .padding(.top, 24)
        } else {
            playControls
        }
    }

    private var playControls: some View {
        VStack(alignment: .leading, spacing: 0) {
            Spacer(minLength: 0)

            sectionTitle("GAME DATA")
            dataPanel
                .padding(.top, 8)

            if launcher.data.level != .missing {
                sectionTitle("ROCKET ARENA")
                    .padding(.top, 18)
                RocketArenaPanel(rocketArena: launcher.rocketArena)
                    .padding(.top, 8)
            }

            Button(action: { launcher.play() }) {
                Text(playTitle)
                    .transaction { $0.animation = nil }
            }
            .buttonStyle(PlayButtonStyle())
            .disabled(!launcher.canPlay)
            .keyboardShortcut(.defaultAction)
            .padding(.top, 20)

            Text(launcher.message ?? " ")
                .font(.footnote)
                .foregroundColor(Color(hex: 0xffb340))
                .frame(maxWidth: .infinity, minHeight: 28)
                .padding(.top, 4)

            Spacer(minLength: 0)
        }
        .padding(.top, 24)
    }

    private var dataPanel: some View {
        VStack(alignment: .leading, spacing: 10) {
            HStack(spacing: 10) {
                Image(systemName: "folder.fill")
                    .foregroundColor(Color.brass)
                Text(folderLabel)
                    .font(.system(size: 12, design: .monospaced))
                    .foregroundColor(launcher.data.folder == nil ? .white.opacity(0.4) : .white)
                    .lineLimit(1)
                    .truncationMode(.middle)
                    .help(launcher.data.folder?.path ?? "")
                Spacer(minLength: 8)
                Button("Change…") { launcher.showSetup = true }
                    .buttonStyle(SteelButtonStyle())
                    .disabled(launcher.phase != .idle)
            }

            HStack(alignment: .top, spacing: 8) {
                Image(systemName: statusSymbol)
                    .foregroundColor(statusColor)
                Text(launcher.engineAvailable ? launcher.data.summary
                                              : "The game is missing from this app. Reinstall ioquake3.")
                    .font(.callout)
                    .foregroundColor(.white.opacity(0.75))
                    .fixedSize(horizontal: false, vertical: true)
            }
        }
        .padding(14)
        .background(panel)
    }

    private var footer: some View {
        HStack {
            Button(action: { launcher.openHomeFolder() }) {
                HStack(spacing: 5) {
                    Image(systemName: "gearshape")
                    Text("Settings & Saves")
                }
            }
            .buttonStyle(PlainButtonStyle())
            .help("Open \(Launcher.homePath.path)")
            Spacer()
            if let version = Bundle.main.object(forInfoDictionaryKey: "CFBundleShortVersionString") as? String {
                Text("v\(version)")
            }
        }
        .font(.system(size: 11, weight: .medium))
        .foregroundColor(Color(hex: 0xe8d8c6, opacity: 0.75))
        .shadow(color: .black.opacity(0.9), radius: 1, y: 1)
    }

    private var playTitle: String {
        switch launcher.phase {
        case .idle: return "PLAY"
        case .launching: return "STARTING…"
        case .running: return "IN GAME"
        }
    }

    private var folderLabel: String {
        guard let folder = launcher.data.folder else { return "Not set" }
        return (folder.path as NSString).abbreviatingWithTildeInPath
    }

    private var statusSymbol: String {
        guard launcher.engineAvailable else { return "xmark.octagon.fill" }
        switch launcher.data.level {
        case .ready: return "checkmark.circle.fill"
        case .incomplete: return "exclamationmark.triangle.fill"
        case .missing: return launcher.data.folder == nil ? "questionmark.circle.fill" : "xmark.octagon.fill"
        }
    }

    private var statusColor: Color {
        guard launcher.engineAvailable else { return .red }
        switch launcher.data.level {
        case .ready: return .green
        case .incomplete: return .yellow
        case .missing: return launcher.data.folder == nil ? .white.opacity(0.5) : .red
        }
    }
}

/// Whether Rocket Arena's maps are installed, and installing them.
struct RocketArenaPanel: View {
    @ObservedObject var rocketArena: RocketArena

    var body: some View {
        VStack(alignment: .leading, spacing: 8) {
            HStack(alignment: .center, spacing: 8) {
                Image(systemName: symbol)
                    .foregroundColor(color)
                Text(rocketArena.summary)
                    .font(.callout)
                    .foregroundColor(.white.opacity(0.75))
                    .lineLimit(2)
                    .fixedSize(horizontal: false, vertical: true)
                Spacer(minLength: 8)
                button
            }
            if rocketArena.isWorking {
                if let progress = rocketArena.progress {
                    ProgressView(value: progress)
                        .progressViewStyle(.linear)
                        .accentColor(Color.ember)
                } else {
                    ProgressView()
                        .progressViewStyle(.linear)
                        .accentColor(Color.ember)
                }
            }
            if let error = rocketArena.error {
                Text(error)
                    .font(.footnote)
                    .foregroundColor(Color(hex: 0xffb340))
                    .fixedSize(horizontal: false, vertical: true)
            }
        }
        .padding(14)
        .background(panel)
    }

    @ViewBuilder
    private var button: some View {
        switch rocketArena.state {
        case .working:
            Button("Cancel") { rocketArena.cancel() }
                .buttonStyle(SteelButtonStyle())
        case .missing:
            Button("Install") { rocketArena.install() }
                .buttonStyle(SteelButtonStyle())
        case .outdated, .installed:
            Button("Rebuild") { rocketArena.install() }
                .buttonStyle(SteelButtonStyle())
                .help("Build the map pack again")
        case .checking:
            EmptyView()
        }
    }

    private var symbol: String {
        switch rocketArena.state {
        case .installed: return "checkmark.circle.fill"
        case .outdated: return "exclamationmark.triangle.fill"
        case .working: return "hammer.fill"
        case .missing, .checking: return "arrow.down.circle"
        }
    }

    private var color: Color {
        switch rocketArena.state {
        case .installed: return .green
        case .outdated: return .yellow
        case .working: return Color.ember
        case .missing, .checking: return .white.opacity(0.6)
        }
    }
}
