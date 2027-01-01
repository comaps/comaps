import SwiftUI

@MainActor
@Observable
final class MapSheetDetents {
  enum Stop {
    case compact
    case medium
    case large
  }

  var stop = Stop.compact
  var isCompactOnly = false
  private(set) var compactHeight: CGFloat?
  private(set) var contentHeight: CGFloat = 0

  var all: Set<PresentationDetent> {
    guard let compactHeight else { return [.medium, .large] }
    return isCompactOnly ? [.height(compactHeight)] : [.height(compactHeight), .medium, .large]
  }

  var largestInteractive: PresentationDetent {
    guard isCompactOnly, let compactHeight else { return .medium }
    return .height(compactHeight)
  }

  var selection: PresentationDetent {
    get {
      switch stop {
      case .compact:
        return compactHeight.map { .height($0) } ?? .medium
      case .medium:
        return .medium
      case .large:
        return .large
      }
    }
    set {
      switch newValue {
      case .large:
        stop = .large
      case .medium:
        stop = .medium
      default:
        stop = .compact
      }
    }
  }

  func update(compactHeight: CGFloat?, contentHeight: CGFloat) {
    if abs(contentHeight - self.contentHeight) > 0.5 {
      self.contentHeight = contentHeight
    }
    switch (compactHeight, self.compactHeight) {
    case let (new?, old?) where abs(new - old) <= 0.5:
      break
    case (nil, nil):
      break
    default:
      self.compactHeight = compactHeight
    }
  }
}
