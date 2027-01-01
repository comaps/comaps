import SwiftUI

struct MapControlsFramesKey: PreferenceKey {
  static let defaultValue = MapControlsFrames()

  static func reduce(value: inout MapControlsFrames, nextValue: () -> MapControlsFrames) {
    let next = nextValue()
    value.top = next.top ?? value.top
    value.bottom = next.bottom ?? value.bottom
  }
}
