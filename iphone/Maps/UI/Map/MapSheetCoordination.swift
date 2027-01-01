import SwiftUI

extension View {
  func mapSheetCoordination(isSuspended: Bool) -> some View {
    modifier(MapSheetCoordination(isSuspended: isSuspended))
  }
}

private struct MapSheetCoordination: ViewModifier {
  let isSuspended: Bool

  @Environment(\.mapPanelPlacement) private var placement

  private let coordinator = MapSheetCoordinator.shared

  func body(content: Content) -> some View {
    content
      .onChange(of: placement, initial: true) {
        coordinator.placement = placement
      }
      .onChange(of: isSuspended, initial: true) {
        coordinator.isSuspended = isSuspended
      }
  }
}
