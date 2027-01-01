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
  @Environment(\.mapPanelWidth) private var panelWidth

  private let model = SearchModel.shared

  func body(content: Content) -> some View {
    @Bindable var model = model
    content
      .environment(model)
      .environment(\.isSearchPresented, model.isOpen && !model.isCollapsed)
      .mapPanelOverlay(isPresented: model.isPanelPresented, isCovered: PlacePageModel.shared.isPanelPresented,
                       onFrameChange: { model.panelFrame = $0 }) {
        SearchView(model: model, placement: .panel)
          .frame(width: panelWidth)
      }
      .mapSheet(.search, isPresented: $model.isSheetPresented, detents: [.medium, .large], selection: $model.detent,
                onHeightChange: { MapViewController.shared()?.setSearchSheetTopBound($0) }) {
        SearchView(model: model, placement: .sheet)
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
