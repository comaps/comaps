import SwiftUI

struct PlacePageView: View {
  let content: PlacePageContent
  let placement: MapPanelPlacement

  @State private var heights = Heights()
  @ScaledMetric(relativeTo: .body) private var peekHeight: CGFloat = 56

  private struct Heights: Equatable {
    var header: CGFloat = 0
    var preview: CGFloat = 0
    var scrollContent: CGFloat = 0
    var actionBar: CGFloat = 0
  }

  var body: some View {
    VStack(spacing: 0) {
      PlacePageHeader(content: content, placement: placement)
        .fixedSize(horizontal: false, vertical: true)
        .onGeometryChange(for: CGFloat.self) { $0.size.height } action: { heights.header = $0 }
      ScrollView {
        VStack(alignment: .leading, spacing: 0) {
          if content.hasPreview {
            PlacePagePreview(content: content)
              .onGeometryChange(for: CGFloat.self) { $0.size.height } action: { heights.preview = $0 }
          }
          PlacePageSections(content: content)
        }
      }
      .scrollBounceBehavior(.basedOnSize)
      .onScrollGeometryChange(for: CGFloat.self) { $0.contentSize.height } action: { _, height in
        heights.scrollContent = height
      }
      PlacePageActionBar(content: content)
        .fixedSize(horizontal: false, vertical: true)
        .onGeometryChange(for: CGFloat.self) { $0.size.height } action: { heights.actionBar = $0 }
    }
    .onChange(of: heights, initial: true) {
      let contentHeight = heights.header + heights.scrollContent + heights.actionBar
      PlacePageModel.shared.detents.update(compactHeight: previewHeight, contentHeight: contentHeight)
    }
  }

  private var previewHeight: CGFloat? {
    guard content.hasPreview, heights.preview > 0, heights.scrollContent > 0 else { return nil }
    let visibleContent = content.objectType == .track
      ? heights.scrollContent
      : min(heights.preview + peekHeight, heights.scrollContent)
    return heights.header + visibleContent + heights.actionBar
  }
}
