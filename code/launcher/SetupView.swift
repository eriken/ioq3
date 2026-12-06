import SwiftUI

/// The first-run setup, shown in place of the Play controls until there's
/// game data.
struct SetupView: View {
    @ObservedObject var setup: Setup
    @ObservedObject var launcher: Launcher

    var body: some View {
        VStack(alignment: .leading, spacing: 0) {
            HStack(alignment: .firstTextBaseline) {
                sectionTitle("SET UP GAME DATA")
                Spacer()
                if launcher.data.level != .missing && setup.step != .importing {
                    Button("Cancel") { launcher.showSetup = false }
                        .buttonStyle(LinkStyle())
                }
            }

            Group {
                switch setup.step {
                case .homebrew: homebrew
                case .store: store
                case .gog: gog
                case .steam: steam
                case .importing: importing
                }
            }
            .padding(.top, 10)

            if let error = setup.error {
                Label(error, systemImage: "exclamationmark.triangle.fill")
                    .font(.callout)
                    .foregroundColor(Color(hex: 0xffb340))
                    .fixedSize(horizontal: false, vertical: true)
                    .padding(.top, 12)
            }
        }
        .onReceive(NotificationCenter.default.publisher(for: NSApplication.didBecomeActiveNotification)) { _ in
            setup.refresh()
        }
    }

    // MARK: Steps

    private var homebrew: some View {
        VStack(alignment: .leading, spacing: 14) {
            Text("The launcher uses Homebrew to unpack or download your copy of Quake III. Install it from Terminal with:")
                .bodyText()
            CommandBox(command: Setup.homebrewCommand, setup: setup)
            HStack {
                Button("Check Again") { setup.refresh() }
                    .buttonStyle(SteelButtonStyle())
                Spacer()
                folderLink
            }
        }
    }

    private var store: some View {
        VStack(alignment: .leading, spacing: 12) {
            Text("Which copy of Quake III do you have?")
                .bodyText()
            HStack(spacing: 10) {
                StoreCard(title: "GOG", detail: "The Windows installer, setup_quake3_….exe") {
                    setup.choose(.gog)
                }
                StoreCard(title: "STEAM", detail: "Downloaded with SteamCMD") {
                    setup.choose(.steam)
                }
            }
            .fixedSize(horizontal: false, vertical: true)
            folderLink
                .padding(.top, 4)
        }
    }

    private var gog: some View {
        VStack(alignment: .leading, spacing: 14) {
            if setup.hasInnoextract {
                Text("Choose the installer you downloaded from GOG, or the folder it's in. The launcher unpacks the game files into ~/Library/Application Support/Quake3; the installer isn't changed.")
                    .bodyText()
                Button("Choose Installer…") { setup.chooseInstaller() }
                    .buttonStyle(SteelButtonStyle())
            } else {
                Text("GOG's installer is made for Windows. innoextract unpacks it; install it from Terminal with:")
                    .bodyText()
                CommandBox(command: Setup.innoextractCommand, setup: setup)
                Button("Check Again") { setup.refresh() }
                    .buttonStyle(SteelButtonStyle())
            }
            backLink
        }
    }

    private var steam: some View {
        VStack(alignment: .leading, spacing: 12) {
            if setup.hasSteamCMD {
                Text("Download the Windows version with SteamCMD. Run this in Terminal; it asks for your Steam password and Steam Guard code there, then the launcher imports the files.")
                    .bodyText()
                HStack(spacing: 10) {
                    TextField("Steam account name", text: $setup.steamUser)
                        .textFieldStyle(RoundedBorderTextFieldStyle())
                        .frame(width: 180)
                    Toggle("I own Team Arena", isOn: $setup.steamTeamArena)
                        .font(.callout)
                }
                CommandBox(command: setup.steamCommand, setup: setup)
                    .disabled(setup.steamUser.isEmpty)
                Button("Import Download") { setup.importSteam() }
                    .buttonStyle(SteelButtonStyle())
                    .disabled(!setup.steamDownloaded)
            } else {
                Text("Steam only offers Quake III for Windows. SteamCMD, Valve's command-line client, can download it on a Mac; install it from Terminal with:")
                    .bodyText()
                CommandBox(command: Setup.steamCMDCommand, setup: setup)
                Button("Check Again") { setup.refresh() }
                    .buttonStyle(SteelButtonStyle())
            }
            backLink
        }
    }

    private var importing: some View {
        VStack(alignment: .leading, spacing: 12) {
            Text(setup.status)
                .bodyText()
            ProgressView(value: setup.progress)
                .accentColor(Color.ember)
            HStack {
                Text("\(Int(setup.progress * 100))%")
                    .font(.system(size: 11, design: .monospaced))
                    .foregroundColor(.white.opacity(0.5))
                Spacer()
                Button("Cancel") { setup.cancel() }
                    .buttonStyle(SteelButtonStyle())
            }
        }
    }

    // MARK: Links

    private var folderLink: some View {
        Button("I already have the game files…") {
            launcher.chooseFolder()
            if launcher.data.level != .missing {
                launcher.showSetup = false
            }
        }
        .buttonStyle(LinkStyle())
    }

    private var backLink: some View {
        Button("‹ Back") { setup.back() }
            .buttonStyle(LinkStyle())
    }
}

/// A shell command with Copy and Open Terminal buttons.
struct CommandBox: View {
    let command: String
    let setup: Setup
    @Environment(\.isEnabled) private var isEnabled

    var body: some View {
        VStack(alignment: .leading, spacing: 8) {
            Text(command)
                .font(.system(size: 11, design: .monospaced))
                .foregroundColor(Color(hex: 0xffd9a0).opacity(isEnabled ? 1 : 0.4))
                .fixedSize(horizontal: false, vertical: true)
                .frame(maxWidth: .infinity, alignment: .leading)
            HStack(spacing: 8) {
                Button(action: { setup.copy(command) }) {
                    Label("Copy", systemImage: "doc.on.doc")
                }
                Button(action: { setup.openTerminal() }) {
                    Label("Open Terminal", systemImage: "terminal")
                }
            }
            .buttonStyle(SteelButtonStyle())
        }
        .padding(12)
        .background(panel)
    }
}

struct StoreCard: View {
    let title: String
    let detail: String
    let action: () -> Void

    var body: some View {
        Button(action: action) {
            VStack(alignment: .leading, spacing: 4) {
                Text(title)
                    .font(.heading(22))
                    .tracking(2)
                    .foregroundColor(.white)
                Text(detail)
                    .font(.system(size: 11))
                    .foregroundColor(.white.opacity(0.5))
                    .fixedSize(horizontal: false, vertical: true)
            }
            .padding(12)
            .frame(maxWidth: .infinity, minHeight: 78, alignment: .topLeading)
            .background(
                RoundedRectangle(cornerRadius: 8)
                    .fill(Color.black.opacity(0.5))
                    .overlay(RoundedRectangle(cornerRadius: 8).stroke(Color.ember.opacity(0.6), lineWidth: 1))
            )
            .contentShape(Rectangle())
        }
        .buttonStyle(PlainButtonStyle())
    }
}

struct LinkStyle: ButtonStyle {
    func makeBody(configuration: Configuration) -> some View {
        configuration.label
            .font(.system(size: 12, weight: .medium))
            .foregroundColor(Color(hex: 0xffb340).opacity(configuration.isPressed ? 0.6 : 0.9))
            .contentShape(Rectangle())
    }
}

extension Text {
    func bodyText() -> some View {
        self.font(.callout)
            .foregroundColor(.white.opacity(0.8))
            .fixedSize(horizontal: false, vertical: true)
    }
}

func sectionTitle(_ title: String) -> some View {
    Text(title)
        .font(.system(size: 10, weight: .heavy))
        .tracking(3)
        .foregroundColor(Color.brass.opacity(0.85))
        .shadow(color: .black, radius: 2, y: 1)
}

/// Dark glass over the stone, edged in brass.
var panel: some View {
    RoundedRectangle(cornerRadius: 8)
        .fill(Color.black.opacity(0.55))
        .overlay(RoundedRectangle(cornerRadius: 8).stroke(Color.brass.opacity(0.25), lineWidth: 1))
}
