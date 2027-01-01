import SwiftUI

@MainActor
@Observable
final class PlacePageModel {
  static let shared = PlacePageModel()

  private(set) var content: PlacePageContent?
  private(set) var isOpen = false
  var panelFrame: CGRect?

  let detents = MapSheetDetents()

  var topControlsBound: CGFloat = 0 {
    didSet {
      if oldValue != topControlsBound && sheetHeight > 0 {
        setMapTopBound(sheetHeight)
      }
    }
  }

  private var sheetHeight: CGFloat = 0
  private let coordinator = MapSheetCoordinator.shared

  private init() {}

  private var isSizedToContent: Bool {
    content?.objectType == .track
  }

  var isSheetPresented: Bool {
    get {
      coordinator.canPresent(.placePage) && isOpen && content != nil
    }
    set {
      if !newValue && isSheetPresented {
        FrameworkHelper.deactivateMapSelection()
      }
    }
  }

  var isPanelPresented: Bool {
    coordinator.placement == .panel && isOpen && content != nil
  }

  func show(_ data: PlacePageData) {
    content?.stop()
    content = PlacePageContent(data: data)
    isOpen = true
    detents.isCompactOnly = isSizedToContent
    detents.stop = data.isPreviewPlus && !isSizedToContent ? .medium : .compact
  }

  func close() {
    content?.stop()
    isOpen = false
    setMapTopBound(0)
    if coordinator.sheetOnScreen != .placePage {
      content = nil
    }
  }

  func expand() {
    guard !isSizedToContent else { return }
    switch detents.stop {
    case .compact:
      detents.stop = .medium
    case .medium:
      detents.stop = .large
    case .large:
      break
    }
  }

  func mapDidUncover() {
    content?.refresh()
  }

  func sheetHeightDidChange(_ height: CGFloat) {
    sheetHeight = height
    setMapTopBound(height)
  }

  func sheetDidDismiss() {
    if !isOpen {
      content = nil
    }
  }

  private func setMapTopBound(_ bound: CGFloat) {
    let mapViewController = MapViewController.shared()
    mapViewController?.setPlacePageTopBound(bound)
    mapViewController?.setTopControlsBound(bound > 0 ? topControlsBound : 0)
  }
}
