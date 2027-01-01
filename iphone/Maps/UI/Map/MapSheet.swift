import SwiftUI

extension View {
  func mapSheet<SheetContent: View>(_ sheet: MapSheetCoordinator.Sheet,
                                    isPresented: Binding<Bool>,
                                    detents: Set<PresentationDetent>,
                                    selection: Binding<PresentationDetent>,
                                    largestInteractiveDetent: PresentationDetent = .medium,
                                    onDismiss: @escaping () -> Void = {},
                                    onHeightChange: @escaping (CGFloat) -> Void,
                                    @ViewBuilder content: @escaping () -> SheetContent) -> some View {
    modifier(MapSheet(sheet: sheet, isPresented: isPresented, detents: detents, selection: selection,
                      largestInteractiveDetent: largestInteractiveDetent, onDismiss: onDismiss,
                      onHeightChange: onHeightChange, sheetContent: content))
  }
}

private struct MapSheet<SheetContent: View>: ViewModifier {
  let sheet: MapSheetCoordinator.Sheet
  @Binding var isPresented: Bool
  let detents: Set<PresentationDetent>
  @Binding var selection: PresentationDetent
  let largestInteractiveDetent: PresentationDetent
  let onDismiss: () -> Void
  let onHeightChange: (CGFloat) -> Void
  @ViewBuilder let sheetContent: () -> SheetContent

  private let coordinator = MapSheetCoordinator.shared

  func body(content: Content) -> some View {
    content
      .sheet(isPresented: $isPresented, onDismiss: didDismiss) {
        sheetContent()
          .onGeometryChange(for: CGFloat.self) { proxy in
            proxy.frame(in: .global).minY
          } action: { top in
            coordinator.sheetDidMove(toTop: top)
            updateHeight()
          }
          .onAppear {
            coordinator.sheetDidAppear(sheet)
            updateHeight()
          }
          .presentationDetents(detents, selection: $selection)
          .presentationBackgroundInteraction(.enabled(upThrough: largestInteractiveDetent))
          .presentationDragIndicator(.visible)
      }
  }

  private func updateHeight() {
    if let height = coordinator.sheetHeight {
      onHeightChange(height)
    }
  }

  private func didDismiss() {
    coordinator.sheetDidDisappear(sheet)
    onHeightChange(0)
    onDismiss()
  }
}
