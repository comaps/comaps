import SwiftUI

extension View {
  func mapPanelLayout() -> some View {
    modifier(MapPanelLayout())
  }
}

private struct MapPanelLayout: ViewModifier {
  @ScaledMetric(relativeTo: .body) private var preferredPanelWidth = MapPanelStyle.width
  @State private var containerWidth: CGFloat = 0
  @State private var controlsFrames = MapControlsFrames()

  private let placePage = PlacePageModel.shared
  private let search = SearchModel.shared

  private var isAnyPanelPresented: Bool {
    placePage.isPanelPresented || search.isPanelPresented
  }

  private var panelWidth: CGFloat {
    guard containerWidth > 0 else { return MapPanelStyle.width }
    return min(preferredPanelWidth, containerWidth * MapPanelStyle.maxWidthFraction)
  }

  private var panelInset: CGFloat {
    isAnyPanelPresented ? panelWidth + 2 * MapPanelStyle.padding : 0
  }

  private func panelInset(withClearance clearance: CGFloat) -> CGFloat {
    let panelFrame = placePage.isPanelPresented ? placePage.panelFrame : search.panelFrame
    guard let panelFrame, let bottomControlsFrame = controlsFrames.bottom else { return panelInset }
    return panelFrame.maxY + clearance > bottomControlsFrame.minY ? panelInset : 0
  }

  func body(content: Content) -> some View {
    content
      .environment(\.mapPanelWidth, panelWidth)
      .environment(\.mapPanelInset, panelInset)
      .environment(\.mapPanelBottomInset, panelInset(withClearance: MapPanelStyle.padding))
      .environment(\.mapPanelWidgetsInset, panelInset(withClearance: MapPanelStyle.widgetsClearance))
      .onGeometryChange(for: CGFloat.self) { proxy in
        proxy.size.width
      } action: { width in
        containerWidth = width
      }
      .onChange(of: panelInset, initial: true) {
        MapViewController.shared()?.setPanelLeadingBound(panelInset)
      }
      .onPreferenceChange(MapControlsFramesKey.self) { frames in
        controlsFrames = frames
      }
  }
}
