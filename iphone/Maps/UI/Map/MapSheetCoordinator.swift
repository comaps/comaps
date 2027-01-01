import Observation

@MainActor
@Observable
@objc(MapSheetCoordinator)
final class MapSheetCoordinator: NSObject {
  static let shared = MapSheetCoordinator()

  var placement = MapPanelPlacement.sheet {
    didSet {
      if oldValue != placement {
        SearchModel.shared.placementDidChange()
      }
    }
  }
  var isSuspended = false
  private(set) var isMapCovered = false

  private override init() {
    super.init()
  }

  var canPresentSheet: Bool {
    placement == .sheet && !isSuspended && !isMapCovered
  }

  @objc static func setMapCovered(_ isCovered: Bool) {
    shared.isMapCovered = isCovered
  }
}
