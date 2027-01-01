import Observation

@MainActor
@Observable
@objc(MapSheetCoordinator)
final class MapSheetCoordinator: NSObject {
  static let shared = MapSheetCoordinator()

  enum Sheet {
    case search
    case placePage
  }

  var placement = MapPanelPlacement.sheet {
    didSet {
      if oldValue != placement {
        SearchModel.shared.placementDidChange()
      }
    }
  }
  var isSuspended = false
  private(set) var isMapCovered = false {
    didSet {
      if oldValue && !isMapCovered {
        PlacePageModel.shared.mapDidUncover()
      }
    }
  }
  private(set) var sheetOnScreen: Sheet?

  @ObservationIgnored private var sheetTop: CGFloat?

  private override init() {
    super.init()
  }

  var sheetHeight: CGFloat? {
    guard sheetOnScreen != nil, let sheetTop,
          let mapHeight = MapViewController.shared()?.view.bounds.height else { return nil }
    return max(0, mapHeight - sheetTop)
  }

  func canPresent(_ sheet: Sheet) -> Bool {
    placement == .sheet && !isSuspended && !isMapCovered && (sheetOnScreen == nil || sheetOnScreen == sheet)
  }

  func sheetDidAppear(_ sheet: Sheet) {
    sheetOnScreen = sheet
  }

  func sheetDidMove(toTop top: CGFloat) {
    sheetTop = top
  }

  func sheetDidDisappear(_ sheet: Sheet) {
    guard sheetOnScreen == nil || sheetOnScreen == sheet else { return }
    sheetOnScreen = nil
    sheetTop = nil
  }

  @objc static func setMapCovered(_ isCovered: Bool) {
    shared.isMapCovered = isCovered
  }
}
