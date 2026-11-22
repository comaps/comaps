import SwiftUI

extension EnvironmentValues {
  @Entry var isSearchPresented = false
}

extension View {
  func searchPresentation() -> some View {
    modifier(SearchPresentation())
  }
}

private struct SearchPresentation: ViewModifier {
  @ScaledMetric(relativeTo: .body) private var preferredPanelWidth = MapPanelStyle.width
  @State private var containerWidth: CGFloat = 0

  private let model = SearchModel.shared

  private var panelWidth: CGFloat {
    guard containerWidth > 0 else { return MapPanelStyle.width }
    return min(preferredPanelWidth, containerWidth * MapPanelStyle.maxWidthFraction)
  }

  private var isPlacePagePanelPresented: Bool {
    PlacePageModel.shared.isPanelPresented
  }

  private var panelInset: CGFloat {
    model.isPanelPresented || isPlacePagePanelPresented ? panelWidth + 2 * MapPanelStyle.padding : 0
  }

  func body(content: Content) -> some View {
    @Bindable var model = model
    content
      .environment(model)
      .environment(\.isSearchPresented, model.isOpen && !model.isCollapsed)
      .environment(\.mapPanelInset, panelInset)
      .environment(\.mapPanelWidth, panelWidth)
      .onGeometryChange(for: CGFloat.self) { proxy in
        proxy.size.width
      } action: { width in
        containerWidth = width
      }
      .mapPanelOverlay(isPresented: model.isPanelPresented, isCovered: isPlacePagePanelPresented) {
        SearchView(model: model, placement: .panel)
          .frame(width: panelWidth)
      }
      .sheet(isPresented: $model.isSheetPresented, onDismiss: { model.isSheetOnScreen = false }) {
        SearchView(model: model, placement: .sheet)
          .onAppear {
            model.isSheetOnScreen = true
          }
          .presentationDetents([.medium, .large], selection: $model.detent)
          .presentationBackgroundInteraction(.enabled(upThrough: .medium))
          .presentationDragIndicator(.visible)
      }
      .onChange(of: panelInset, initial: true) {
        MapViewController.shared()?.setPanelLeadingBound(panelInset)
      }
  }
}

private extension SearchModel {
  var detent: PresentationDetent {
    get { step.detent }
    set { didSelectStep(.init(newValue)) }
  }
}

private extension ModalPresentationStep {
  var detent: PresentationDetent {
    switch self {
    case .fullScreen:
      return .large
    case .halfScreen, .compact, .hidden:
      return .medium
    }
  }

  init(_ detent: PresentationDetent) {
    switch detent {
    case .large:
      self = .fullScreen
    default:
      self = .halfScreen
    }
  }
}
