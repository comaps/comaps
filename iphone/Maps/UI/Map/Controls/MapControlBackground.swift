import SwiftUI

struct MapControlBackground: View {
    // MARK: Properties

    var isClear: Bool = false


    var isPressed: Bool = false


    private let shape = RoundedRectangle(cornerRadius: 28, style: .continuous)


    var body: some View {
        if #unavailable(iOS 27, macOS 27) {
            shape
                .stroke(Color.MapButtons.border, lineWidth: 1)
                .background {
                    shape
                        .fill(EllipticalGradient(colors: [Color.MapButtons.backgroundGlow, Color.MapButtons.background]))
                        .opacity(isPressed ? 0.9 : 1)
                }
                .shadow(radius: 2)
                .compositingGroup()
        } else {
            shape
                .fill(Color.MapButtons.background.opacity(isClear ? 0 : 0.3))
                .glassEffect(isClear ? .clear : .regular, in: shape)
                .shadow(radius: 2)
                .opacity(isPressed ? 0.9 : 1)
        }
    }
}
