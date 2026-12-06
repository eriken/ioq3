import AppKit
import SwiftUI

extension Color {
    init(hex: UInt32, opacity: Double = 1) {
        self.init(.sRGB,
                  red: Double((hex >> 16) & 0xff) / 255,
                  green: Double((hex >> 8) & 0xff) / 255,
                  blue: Double(hex & 0xff) / 255,
                  opacity: opacity)
    }

    static let ember = Color(hex: 0xff5a1a)
    static let emberGlow = Color(hex: 0xff4a12)
    static let brass = Color(hex: 0xc08a52)
    static let molten = LinearGradient(
        gradient: Gradient(stops: [
            .init(color: Color(hex: 0xfff1b0), location: 0),
            .init(color: Color(hex: 0xffb340), location: 0.3),
            .init(color: Color(hex: 0xff5a1a), location: 0.65),
            .init(color: Color(hex: 0x9e1a08), location: 1),
        ]),
        startPoint: .top, endPoint: .bottom)
    static let steel = LinearGradient(
        gradient: Gradient(colors: [Color(hex: 0xf4efe9), Color(hex: 0xb9b0a6), Color(hex: 0x7d736a)]),
        startPoint: .top, endPoint: .bottom)
}

/// Artwork from the app's Resources (drawn by misc/macos/launcher/make-art.swift).
enum Artwork {
    static let emblem = Bundle.main.image(forResource: "Emblem") ?? NSImage()
    static let background = Bundle.main.image(forResource: "Background") ?? NSImage()
}

/// Heavy condensed type for headings, with a system fallback.
extension Font {
    static func heading(_ size: CGFloat) -> Font {
        NSFont(name: "Futura-CondensedExtraBold", size: size) != nil
            ? .custom("Futura-CondensedExtraBold", size: size)
            : .system(size: size, weight: .black)
    }
}

/// A small riveted-steel button, for Choose….
struct SteelButtonStyle: ButtonStyle {
    @Environment(\.isEnabled) private var isEnabled

    func makeBody(configuration: Configuration) -> some View {
        configuration.label
            .font(.system(size: 12, weight: .semibold))
            .foregroundColor(.white.opacity(isEnabled ? 0.9 : 0.35))
            .padding(.horizontal, 12)
            .padding(.vertical, 6)
            .background(
                RoundedRectangle(cornerRadius: 6)
                    .fill(LinearGradient(gradient: Gradient(colors: [Color(hex: 0x4a423b), Color(hex: 0x2a2420)]),
                                         startPoint: .top, endPoint: .bottom))
                    .overlay(RoundedRectangle(cornerRadius: 6)
                                .stroke(Color.white.opacity(configuration.isPressed ? 0.05 : 0.14), lineWidth: 1))
            )
            .opacity(configuration.isPressed ? 0.8 : 1)
    }
}

struct PlayButtonStyle: ButtonStyle {
    @Environment(\.isEnabled) private var isEnabled

    func makeBody(configuration: Configuration) -> some View {
        configuration.label
            .font(.heading(30))
            .tracking(8)
            .foregroundColor(isEnabled ? Color(hex: 0x2a0802) : .white.opacity(0.35))
            .frame(maxWidth: .infinity)
            .frame(height: 62)
            .background(
                ZStack {
                    if isEnabled {
                        RoundedRectangle(cornerRadius: 10).fill(Color.molten)
                    } else {
                        RoundedRectangle(cornerRadius: 10).fill(Color(hex: 0x241f1c, opacity: 0.9))
                    }
                    RoundedRectangle(cornerRadius: 10)
                        .stroke(isEnabled ? Color(hex: 0xfff1b0, opacity: 0.6) : Color.white.opacity(0.08),
                                lineWidth: 1)
                }
            )
            .shadow(color: isEnabled ? Color.emberGlow.opacity(configuration.isPressed ? 0.3 : 0.65) : .clear,
                    radius: 16)
            .scaleEffect(configuration.isPressed ? 0.98 : 1)
            .contentShape(Rectangle())
    }
}

/// Makes the hosting window fixed in size (no resizing or full screen), with
/// a transparent title bar over the artwork, draggable by its background.
struct WindowConfigurator: NSViewRepresentable {
    /// The content area below the title bar
    let size: CGSize

    func makeNSView(context: Context) -> NSView {
        let view = NSView()
        DispatchQueue.main.async {
            guard let window = view.window else { return }
            window.styleMask.remove(.resizable)
            window.styleMask.insert(.fullSizeContentView)
            window.titlebarAppearsTransparent = true
            window.titleVisibility = .hidden
            window.isMovableByWindowBackground = true
            window.collectionBehavior.insert(.fullScreenNone)
            window.standardWindowButton(.zoomButton)?.isEnabled = false
            // Always open at the designed size, not a size saved earlier
            window.isRestorable = false
            let titleBar = window.frame.height - window.contentLayoutRect.height
            var frame = window.frame
            frame.origin.y += frame.height - (size.height + titleBar)
            frame.size = CGSize(width: size.width, height: size.height + titleBar)
            window.setFrame(frame, display: true)
        }
        return view
    }

    func updateNSView(_ nsView: NSView, context: Context) {}
}
