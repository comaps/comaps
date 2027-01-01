import Observation

@MainActor
@Observable
final class MapPanelBars {
  static let shared = MapPanelBars()

  var freeFrame: CGRect?

  private init() {}
}
