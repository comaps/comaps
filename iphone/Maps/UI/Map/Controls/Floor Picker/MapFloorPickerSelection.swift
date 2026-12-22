import SwiftUI

extension MapFloorPicker {
    enum Selection: Hashable {
        case level(Double)
        case outside



        // MARK: Properties

        var image: Image? {
            switch self {
                case .level:
                    return nil
                case .outside:
                    return Image(systemName: "building.2")
            }
        }


        var shortDescription: String {
            switch self {
                case .level(let level):
                    return level.formatted(.number.precision(.fractionLength(0...1)))
                case .outside:
                    return String(localized: "indoor_outside")
            }
        }


        var description: String {
            switch self {
                case .level:
                    return String(format: String(localized: "indoor_floor"), shortDescription)
                case .outside:
                    return shortDescription
            }
        }
    }
}
