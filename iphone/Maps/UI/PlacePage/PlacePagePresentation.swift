import SwiftUI

extension View {
  func placePagePresentation() -> some View {
    modifier(PlacePagePresentation())
  }
}

private struct PlacePagePresentation: ViewModifier {
  @Environment(\.mapPanelWidth) private var panelWidth

  private let model = PlacePageModel.shared

  func body(content: Content) -> some View {
    @Bindable var model = model
    @Bindable var detents = model.detents
    content
      .mapPanelOverlay(isPresented: model.isPanelPresented, onFrameChange: { model.panelFrame = $0 }) {
        if let content = model.content {
          PlacePageView(content: content, placement: .panel)
            .id(ObjectIdentifier(content))
            .frame(width: panelWidth)
            .frame(maxHeight: detents.contentHeight > 0 ? detents.contentHeight : nil)
        }
      }
      .mapSheet(.placePage, isPresented: $model.isSheetPresented, detents: detents.all, selection: $detents.selection,
                largestInteractiveDetent: detents.largestInteractive, onDismiss: { model.sheetDidDismiss() },
                onHeightChange: { model.sheetHeightDidChange($0) }) {
        if let content = model.content {
          PlacePageView(content: content, placement: .sheet)
            .id(ObjectIdentifier(content))
        }
      }
      .onPreferenceChange(MapControlsFramesKey.self) { frames in
        model.topControlsBound = frames.top?.maxY ?? 0
      }
  }
}
