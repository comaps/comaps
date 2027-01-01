import SwiftUI

extension View {
  func mapPanelOverlay<Panel: View>(isPresented: Bool,
                                    isCovered: Bool = false,
                                    onFrameChange: @escaping (CGRect) -> Void = { _ in },
                                    @ViewBuilder panel: @escaping () -> Panel) -> some View {
    modifier(MapPanelOverlay(isPresented: isPresented, isCovered: isCovered, onFrameChange: onFrameChange,
                             panel: panel))
  }
}

private struct MapPanelOverlay<Panel: View>: ViewModifier {
  let isPresented: Bool
  let isCovered: Bool
  let onFrameChange: (CGRect) -> Void
  @ViewBuilder let panel: () -> Panel

  @Environment(\.accessibilityReduceMotion) private var reduceMotion
  @ScaledMetric(relativeTo: .body) private var controlSize = MapPanelStyle.controlSize
  @State private var area = CGRect.zero

  private let bars = MapPanelBars.shared

  func body(content: Content) -> some View {
    let freeFrame = bars.freeFrame
    content
      .overlayPreferenceValue(MapControlsFramesKey.self, alignment: .topLeading) { controlsFrames in
        ZStack(alignment: .topLeading) {
          if isPresented {
            panel()
              .clipShape(.rect(cornerRadius: MapPanelStyle.cornerRadius))
              .mapPanelBackground()
              .avoidingWindowControls(sizeToFit: true)
              .onGeometryChange(for: CGRect.self) { proxy in
                proxy.frame(in: .global)
              } action: { frame in
                onFrameChange(frame)
              }
              .padding(.horizontal, MapPanelStyle.padding)
              .padding(.top, max(topInset(alignedWith: controlsFrames), topInset(below: freeFrame)))
              .padding(.bottom, max(bottomInset(alignedWith: controlsFrames), bottomInset(above: freeFrame)))
              .opacity(isCovered ? 0 : 1)
              .allowsHitTesting(!isCovered)
              .disabled(isCovered)
              .accessibilityHidden(isCovered)
              .transition(reduceMotion ? AnyTransition.opacity : .move(edge: .leading))
          }
        }
        .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading)
        .onGeometryChange(for: CGRect.self) { proxy in
          proxy.frame(in: .global)
        } action: { frame in
          area = frame
        }
      }
      .animation(reduceMotion ? .default : .spring, value: isPresented)
      .animation(reduceMotion ? .default : .spring, value: isCovered)
      .animation(reduceMotion ? .default : .spring, value: freeFrame)
  }

  private func topInset(below freeFrame: CGRect?) -> CGFloat {
    guard let freeFrame else { return 0 }
    return inset(besideOverlap: freeFrame.minY - area.minY)
  }

  private func bottomInset(above freeFrame: CGRect?) -> CGFloat {
    guard let freeFrame else { return 0 }
    return inset(besideOverlap: area.maxY - freeFrame.maxY)
  }

  private func inset(besideOverlap overlap: CGFloat) -> CGFloat {
    overlap.rounded() > 0 ? overlap + MapPanelStyle.padding : 0
  }

  private func topInset(alignedWith controlsFrames: MapControlsFrames) -> CGFloat {
    guard let top = controlsFrames.top else { return MapPanelStyle.padding }
    return max(0, top.midY - area.minY - MapPanelStyle.headerTopPadding - controlSize / 2)
  }

  private func bottomInset(alignedWith controlsFrames: MapControlsFrames) -> CGFloat {
    guard let bottom = controlsFrames.bottom else { return MapPanelStyle.padding }
    return max(0, area.maxY - bottom.maxY)
  }
}
