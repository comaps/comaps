import SwiftUI

/// View for the building floor picker
struct MapFloorPicker: View {
    // MARK: Properties

    @Environment(\.accessibilityReduceMotion) private var reduceMotion


    var controlHeight: CGFloat


    @Binding var isShown: Bool


    @State private var levels: [Double] = []


    @State private var selection: Selection = .outside


    /// Selection state to help VoiceOver announce only non-user interacted changes
    @State private var requestedSelection: Selection?


    private let indoorLevelsPublisher = NotificationCenter.default.publisher(for: MapControls.indoorLevelsNotificationName)


    private let contentPadding: CGFloat = 4


    private let dividerHeight: CGFloat = 5


    private var rowHeight: CGFloat {
        controlHeight - (2 * contentPadding)
    }


    private var animation: Animation {
        reduceMotion ? .easeInOut(duration: 0.2) : .spring.speed(2)
    }


    private var transition: AnyTransition {
        reduceMotion ? .opacity : .opacity.combined(with: .scale(scale: 0.8, anchor: .bottom))
    }


    var body: some View {
        GeometryReader { geometry in
            VStack(spacing: 0) {
                if !levels.isEmpty {
                    content(availableHeight: geometry.size.height)
                        .frame(width: controlHeight)
                        .background {
                            MapControlBackground()
                        }
                        .transition(transition)
                }
            }
            .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .bottom)
            .accessibilityElement(children: .contain)
        }
        .animation(animation, value: levels.isEmpty)
        .onAppear {
            MapControls.observeIndoorLevels()
            update()
        }
        .onReceive(indoorLevelsPublisher) { _ in
            update()
        }
    }


    private func content(availableHeight: CGFloat) -> some View {
        let availableRowsHeight = availableHeight - (2 * contentPadding) - rowHeight - dividerHeight
        // Show max 5 floors, with half a floor visible to signal you need to scroll
        let fittingRows = min(max(availableRowsHeight / rowHeight, 1.5), 5.5)
        let rowCount = CGFloat(levels.count)
        let visibleRows = rowCount > fittingRows ? (fittingRows - 0.5).rounded(.down) + 0.5 : rowCount

        return VStack(spacing: 0) {
            row(for: .outside)
                .accessibilityHint(Text("indoor_outside_hint"))

            // The default separator color is barely visible in dark mode
            Divider()
                .overlay(Color(uiColor: .secondaryLabel))
                .padding(.horizontal, 10)
                .frame(height: dividerHeight)

            ScrollViewReader { proxy in
                ScrollView(.vertical, showsIndicators: false) {
                    VStack(spacing: 0) {
                        ForEach(levels, id: \.self) { level in
                            row(for: .level(level))
                        }
                    }
                }
                .frame(height: visibleRows * rowHeight)
                .onAppear {
                    scrollToSelection(with: proxy)
                }
                .onChange(of: selection) { _ in
                    withAnimation(animation) {
                        scrollToSelection(with: proxy)
                    }
                }
                .onChange(of: levels) { _ in
                    scrollToSelection(with: proxy)
                }
            }
        }
        .padding(contentPadding)
    }


    private func row(for rowSelection: Selection) -> some View {
        let isSelected = rowSelection == selection
        return Button {
            select(rowSelection)
        } label: {
            ZStack {
                if let image = rowSelection.image {
                    image
                } else {
                    Text(rowSelection.shortDescription)
                        .monospacedDigit()
                        .lineLimit(1)
                        .minimumScaleFactor(0.5)
                        .padding(.horizontal, 6)
                }
            }
            .font(.title3)
            .foregroundStyle(isSelected ? Color.white : Color.primary)
            .frame(width: rowHeight, height: rowHeight)
            .background {
                if isSelected {
                    Circle()
                        .fill(Color.accentColor)
                }
            }
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .dynamicTypeSize(.large)
        .accessibilityLabel(Text(rowSelection.description))
        .accessibilityAddTraits(isSelected ? .isSelected : [])
        .accessibilityShowsLargeContentViewer {
            Label {
                Text(rowSelection.description)
            } icon: {
                rowSelection.image
            }
        }
    }



    // MARK: Methods

    private func scrollToSelection(with proxy: ScrollViewProxy) {
        if case .level(let level) = selection {
            proxy.scrollTo(level)
        }
    }


    private func select(_ newSelection: Selection) {
        guard newSelection != selection else { return }
        requestedSelection = newSelection
        UISelectionFeedbackGenerator().selectionChanged()
        MapControls.indoorSelection = newSelection
    }


    private func update() {
        let wasShown = !levels.isEmpty
        let newLevels = MapControls.indoorLevels
        let newSelection = MapControls.indoorSelection

        let isUserChange = newSelection == requestedSelection
        let shouldAnnounce = !newLevels.isEmpty && (!wasShown || (newSelection != selection && !isUserChange))

        levels = newLevels
        selection = newSelection
        requestedSelection = nil
        isShown = !newLevels.isEmpty

        if shouldAnnounce {
            UIAccessibility.post(notification: .announcement, argument: newSelection.description)
        }
    }
}
