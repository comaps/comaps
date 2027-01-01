import SwiftUI

enum MapPanelPlacement {
  case sheet
  case panel
}

extension EnvironmentValues {
  var mapPanelPlacement: MapPanelPlacement {
    horizontalSizeClass == .compact && verticalSizeClass == .regular ? .sheet : .panel
  }
}
