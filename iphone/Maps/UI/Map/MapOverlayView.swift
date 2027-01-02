import SwiftUI

/// The view for all the map overlays
struct MapOverlayView: View {
    // MARK: Properties
    
    /// The horizontal size class of the environment
    @Environment(\.horizontalSizeClass) private var horizontalSizeClass
    
    
    /// The vertical size class of the environment
    @Environment(\.verticalSizeClass) private var verticalSizeClass
    
    
    /// The width
    @State private var width: CGFloat = 0
    
    
    /// The height
    @State private var height: CGFloat = 0
    
    
    /// The height used by the window controls
    @State private var windowControlsHeight: CGFloat = 0
    
    
    /// The default height of a map control
    @State private var controlHeight: CGFloat = 0
    
    
    /// If the top map controls are being displayed
    @State private var hasTopControls: Bool = false
    
    
    /// The height of the top map controls
    @State private var topControlsHeight: CGFloat = 0
    
    
    /// If the bottom map controls are being displayed
    @State private var hasBottomControls: Bool = false
    
    
    /// The height of the bottom map controls
    @State private var bottomControlsHeight: CGFloat = 0
    
    
    /// If the zoom buttons are being displayed
    @State private var hasZoomButtons: Bool = false


    /// If the floor picker is being displayed
    @State private var hasFloorPicker: Bool = false
    
    
    /// If it is horizontally too tight to show the extended layers button
    private var isHorizontallyTooTight: Bool {
        return width < (11.6 * controlHeight)
    }
    
    
    /// If it is vertically too tight to show the extended layers button
    private var isVerticallyTooTight: Bool {
        return hasZoomButtons && height < (10.7 * controlHeight)
    }
    
    
    /// If the layer options are being presented via the extended layers button
    @AppStorage("IsPresentingMapLayers") private var isPresentingLayers: Bool = false
    
    
    /// If the layers options, that might being presented via the extended layers button, should be temporarily hidden, if necessary, to not be weirdly overlapped by for example the mode options
    @State private var shouldTemporarilyHideLayersIfNecessary: Bool = false
    
    
    /// If the layers options, that might being presented via the extended layers button, should be temporarily hidden to not be weirdly overlapped by for example the mode options
    private var shouldTemporarilyHideLayers: Bool {
        return shouldTemporarilyHideLayersIfNecessary && ((horizontalSizeClass == .compact && verticalSizeClass != .compact) || (isVerticallyTooTight && width < (14.3 * controlHeight)))
    }
    
    /// If the settings are being presented
    @Binding var isPresentingSettings: Bool
    
    
    /// If the app information is being presented
    @Binding var isPresentingInformation: Bool
    
    
    /// If the search is being presented externally
    @Environment(\.isSearchPresented) private var isSearchPresented


    /// A necessary adjusmented need for the externally presented search
    @Environment(\.mapPanelInset) private var searchAdjustment
    
    
    @Environment(\.mapPanelBottomInset) private var bottomAdjustment
    
    
    @Environment(\.mapPanelWidgetsInset) private var widgetsAdjustment
    
    
    /// If the keyboard is being presented externally
    @State private var isKeyboardPresented: Bool = false
    
    
    /// The publisher for receiving the updates on the user defaults
    private let userDefaultsDidChangeNotificationPublisher = NotificationCenter.default.publisher(for: UserDefaults.didChangeNotification)
    
    
    /// The publisher for receiving the updates on the keyboard being shown
    private let keyboardWillShowNotificationPublisher = NotificationCenter.default.publisher(for: UIResponder.keyboardWillShowNotification)
    
    
    /// The publisher for receiving the updates on the keyboard being hidden
    private let keyboardWillHideNotificationPublisher = NotificationCenter.default.publisher(for: UIResponder.keyboardWillHideNotification)
    
    
    /// The actual view
    var body: some View {
        GeometryReader { geometry in
            VStack {
                ZStack(alignment: .top) {
                    if hasTopControls {
                        HStack {
                            MapMoreButton()
                                .frame(width: controlHeight)
                                .avoidingWindowControls()
                            
                            Spacer(minLength: 0)
                            
                            MapLayersButton(isHorizontal: isVerticallyTooTight && !isHorizontallyTooTight, isPresentingLayers: $isPresentingLayers, shouldTemporarilyHideLayers: shouldTemporarilyHideLayers)
                                .frame(width: controlHeight)
                        }
                        .frame(height: controlHeight)
                        .fixedSize(horizontal: false, vertical: true)
                        .background {
                            GeometryReader { topControlsRowGeometry in
                                Color.clear
                                    .preference(key: MapControlsFramesKey.self, value: MapControlsFrames(top: topControlsRowGeometry.frame(in: .global)))
                            }
                        }
                        
                        MapModePicker(controlHeight: controlHeight, shouldTemporarilyHideLayersIfNecessary: $shouldTemporarilyHideLayersIfNecessary)
                            .frame(height: controlHeight)
                            .background(alignment: .top) {
                                MapTrackRecordingIndicator(controlHeight: controlHeight)
                                    .frame(height: controlHeight)
                                    .padding(.top, controlHeight)
                            }
                    }
                }
                .padding(.leading, searchAdjustment)
                .background {
                    GeometryReader { topControlsGeometry in
                        Color.black
                            .hidden()
                            .onAppear {
                                topControlsHeight = topControlsGeometry.size.height
                            }
                            .onGeometryChange(for: CGRect.self) { changedTopControlsGeometry in
                                changedTopControlsGeometry.frame(in: .global)
                            } action: { _ in
                                topControlsHeight = topControlsGeometry.size.height
                            }
                            .onReceive(userDefaultsDidChangeNotificationPublisher) { _ in
                                topControlsHeight = topControlsGeometry.size.height
                            }
                    }
                }
                
                Spacer(minLength: 0)
                
                ZStack(alignment: .bottom) {
                    if hasBottomControls {
                        HStack {
                            MapCustomButton()
                                .frame(width: controlHeight)
                            
                            Spacer(minLength: 0)
                            
                            MapPositionButton()
                                .frame(width: controlHeight)
                        }
                        .frame(height: controlHeight)
                        .fixedSize(horizontal: false, vertical: true)
                        .background {
                            GeometryReader { bottomControlsRowGeometry in
                                Color.clear
                                    .preference(key: MapControlsFramesKey.self, value: MapControlsFrames(bottom: bottomControlsRowGeometry.frame(in: .global)))
                            }
                        }
                        
                        if !isSearchPresented {
                            MapSearchButton(controlHeight: controlHeight)
                                .frame(height: controlHeight)
                        }
                    }
                }
                .padding(.leading, bottomAdjustment)
                .background {
                    GeometryReader { bottomControlsGeometry in
                        Color.black
                            .hidden()
                            .onAppear {
                                bottomControlsHeight = bottomControlsGeometry.size.height
                            }
                            .onGeometryChange(for: CGRect.self) { changedBottomControlsGeometry in
                                changedBottomControlsGeometry.frame(in: .global)
                            } action: { _ in
                                bottomControlsHeight = bottomControlsGeometry.size.height
                            }
                            .onReceive(userDefaultsDidChangeNotificationPublisher) { _ in
                                bottomControlsHeight = bottomControlsGeometry.size.height
                            }
                    }
                }
            }
            .frame(maxWidth: .infinity)
            .background(alignment: isHorizontallyTooTight && isVerticallyTooTight ? .bottomTrailing : .trailing) {
                if hasZoomButtons {
                    MapZoomButtons(maxDragHeight: height)
                        .frame(width: controlHeight, height: 24 + (2 * controlHeight))
                        .padding(.bottom, isHorizontallyTooTight && isVerticallyTooTight ? (bottomControlsHeight + 24) : 0)
                }
            }
            .overlay(alignment: .bottomLeading) {
                if hasBottomControls {
                    MapFloorPicker(controlHeight: controlHeight, isShown: $hasFloorPicker)
                        .frame(width: controlHeight)
                        .padding(.top, topControlsHeight + 24)
                        .padding(.bottom, bottomControlsHeight + 24)
                        .padding(.leading, searchAdjustment)
                }
            }
            .padding(.top, geometry.safeAreaInsets.top == 0 ? 16 : 0)
            .padding(.bottom, geometry.safeAreaInsets.bottom == 0 ? 16 : (isKeyboardPresented ? 16 : 0))
            .padding(.leading, geometry.safeAreaInsets.leading == 0 ? 16 : 0)
            .padding(.trailing, geometry.safeAreaInsets.trailing == 0 ? 16 : 0)
            .animation(.spring, value: isSearchPresented)
            .animation(.spring, value: searchAdjustment)
            .animation(.spring, value: bottomAdjustment)
            .animation(.spring.speed(7), value: isHorizontallyTooTight)
            .animation(.spring.speed(7), value: isVerticallyTooTight)
            .onAppear {
                updateControlVisbility(with: geometry, shouldAnimate: false)
            }
            .onChange(of: topControlsHeight) {
                updatePadding(with: geometry)
            }
            .onChange(of: bottomControlsHeight) {
                updatePadding(with: geometry)
            }
            .onChange(of: hasFloorPicker) {
                updatePadding(with: geometry)
            }
            .onReceive(userDefaultsDidChangeNotificationPublisher) { _ in
                updateControlVisbility(with: geometry)
            }
            .onChange(of: isSearchPresented) {
                updateControlVisbility(with: geometry)
            }
            .onChange(of: searchAdjustment) {
                updateControlVisbility(with: geometry)
            }
            .onChange(of: bottomAdjustment) {
                updateControlVisbility(with: geometry)
            }
            .onChange(of: widgetsAdjustment) {
                updatePadding(with: geometry)
            }
            .onReceive(keyboardWillShowNotificationPublisher) { _ in
                isKeyboardPresented = true
            }
            .onReceive(keyboardWillHideNotificationPublisher) { _ in
                isKeyboardPresented = false
            }
            .background {
                Color.black
                    .hidden()
                    .onGeometryChange(for: CGRect.self) { changedGeometry in
                        changedGeometry.frame(in: .global)
                    } action: { _ in
                        updatePadding(with: geometry)
                    }
                
                Image(systemName: "circle")
                    .font(.title2)
                    .dynamicTypeSize(.large)
                    .padding(13)
                    .hidden()
                    .background {
                        GeometryReader { controlGeometry in
                            Color.black
                                .hidden()
                                .onAppear {
                                    controlHeight = controlGeometry.size.height
                                }
                                .onGeometryChange(for: CGRect.self) { changedControlGeometry in
                                    changedControlGeometry.frame(in: .global)
                                } action: { _ in
                                    controlHeight = controlGeometry.size.height
                                }
                        }
                    }
            }
        }
    }
    
    
    
    // MARK: Methods
    
    /// Update the visibility of the controls
    /// - Parameter geometry: The geometry of the view
    /// - Parameter shouldAnimate: If the update should be animated
    func updateControlVisbility(with geometry: GeometryProxy, shouldAnimate: Bool = true) {
        if shouldAnimate {
            withAnimation(.spring.speed(1)) {
                hasTopControls = !MapControls.areMapControlsHidden
                hasBottomControls = !MapControls.areMapControlsHidden
                hasZoomButtons = !MapControls.areMapZoomButtonsHidden && Settings.hasZoomButtons
                
                updatePadding(with: geometry)
            }
        } else {
            hasTopControls = !MapControls.areMapControlsHidden
            hasBottomControls = !MapControls.areMapControlsHidden
            hasZoomButtons = !MapControls.areMapZoomButtonsHidden && Settings.hasZoomButtons
            
            updatePadding(with: geometry)
        }
    }
    
    
    /// Update the paddings
    /// - Parameter geometry: The geometry of the view
    func updatePadding(with geometry: GeometryProxy) {
        width = geometry.size.width
        height = geometry.size.height
        if #available(iOS 26.0, *) {
            windowControlsHeight = geometry.containerCornerInsets.topLeading.height
        }
        
        let top = windowControlsHeight + topControlsHeight + (geometry.safeAreaInsets.top == 0 ? 16 : geometry.safeAreaInsets.top) + 4
        let bottom = bottomControlsHeight + (geometry.safeAreaInsets.bottom == 0 ? 16 : geometry.safeAreaInsets.bottom)
        let leading = (geometry.safeAreaInsets.leading == 0 ? (16 + searchAdjustment) : (geometry.safeAreaInsets.leading + searchAdjustment))
        let bottomLeading = (geometry.safeAreaInsets.leading == 0 ? (16 + widgetsAdjustment) : (geometry.safeAreaInsets.leading + widgetsAdjustment))
        let trailing = (geometry.safeAreaInsets.trailing == 0 ? 16 : geometry.safeAreaInsets.trailing)
        
        let widgetBottomLeading = bottomLeading + (hasFloorPicker && hasBottomControls ? controlHeight + 8 : 0)
        
        MWMMapWidgetsHelper.updatePadding(forTop: top, bottom: bottom, leading: leading, bottomLeading: widgetBottomLeading, trailing: trailing)
    }
}



extension View {
    @ViewBuilder
    func avoidingWindowControls(sizeToFit: Bool = false) -> some View {
        if #available(iOS 26.0, *) {
            containerCornerOffset(.top, sizeToFit: sizeToFit)
        } else {
            self
        }
    }
}
