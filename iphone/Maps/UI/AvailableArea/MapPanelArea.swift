import SwiftUI

@MainActor
@Observable
final class MapPanelBars {
  static let shared = MapPanelBars()

  var freeFrame: CGRect?

  private init() {}
}

@objc(MWMMapPanelArea)
final class MapPanelArea: AvailableArea {
  @objc(installInView:)
  static func install(in view: UIView) {
    let area = MapPanelArea()
    area.isHidden = true
    area.isUserInteractionEnabled = false
    area.translatesAutoresizingMaskIntoConstraints = false
    view.insertSubview(area, at: 0)

    let guide = view.safeAreaLayoutGuide
    let top = area.topAnchor.constraint(equalTo: guide.topAnchor)
    let bottom = area.bottomAnchor.constraint(equalTo: guide.bottomAnchor)
    top.priority = UILayoutPriority(1)
    bottom.priority = UILayoutPriority(1)
    NSLayoutConstraint.activate([
      top,
      bottom,
      area.leadingAnchor.constraint(equalTo: guide.leadingAnchor),
      area.trailingAnchor.constraint(equalTo: guide.trailingAnchor),
    ])
  }

  override func isAreaAffectingView(_ other: UIView) -> Bool {
    return !other.mapPanelAreaAffectDirections.isEmpty
  }

  override func addAffectingView(_ other: UIView) {
    addConstraints(otherView: other, directions: other.mapPanelAreaAffectDirections)
  }

  override func notifyObserver() {
    guard let superview else { return }
    let freeFrame = superview.convert(frame, to: nil)
    if MapPanelBars.shared.freeFrame != freeFrame {
      MapPanelBars.shared.freeFrame = freeFrame
    }
  }
}

extension UIView {
  @objc var mapPanelAreaAffectDirections: MWMAvailableAreaAffectDirections { return [] }
}
