import SwiftUI

/// The floating button style used for map buttons
struct MapButtonStyle: ButtonStyle {
    var isClear = false
    
    func makeBody(configuration: Configuration) -> some View {
        GeometryReader { geometry in
            configuration.label
                .labelStyle(.iconOnly)
                .font(.title2)
                .dynamicTypeSize(.large)
                .scaleEffect(1.1)
                .aspectRatio(1, contentMode: .fill)
                .frame(width: geometry.size.width, height: geometry.size.width)
                .background {
                    MapControlBackground(isClear: isClear, isPressed: configuration.isPressed)
                        .aspectRatio(1, contentMode: .fill)
                }
                .foregroundStyle(configuration.role == .destructive ? Color(.BaseColors.red) : Color.primary)
                .scaleEffect(configuration.isPressed ? 0.96 : 1)
                .contentShape(Rectangle())
                .animation(.smooth, value: configuration.isPressed)
        }
    }
}
