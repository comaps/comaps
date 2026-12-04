import SwiftUI

/// View for the settings
struct SettingsView: View {
    // MARK: Properties
    
    /// The dismiss action of the environment
    @Environment(\.dismiss) private var dismiss
    
    
    /// If automatic map downloads should be enabled
    @State private var hasAutomaticDownload: Bool = true
    
    
    /// The selected mobile data policy
    @State private var selectedMobileDataPolicy: Settings.MobileDataPolicy = .always


    /// The saved custom map server shown in the settings row
    @State private var customMapDownloadUrl: String = ""


    /// The selected power saving mode
    @State private var selectedPowerSavingMode: Settings.PowerSavingMode = .never
    
    
    /// The selected distance unit
    @State private var selectedDistanceUnit: Settings.DistanceUnit = .metric
    
    
    /// The selected appearance
    @State private var selectedAppearance: Settings.Appearance = .auto

    
    /// The selected custom button type
    @State private var selectedCustomButtonKind: MapCustomButton.Kind = .favourites
    
    
    /// If zoom buttons should be displayed
    @State private var hasZoomButtons: Bool = false
    
    
    /// The selected map appearance
    @State private var selectedMapAppearance: Settings.Appearance = .auto
    
    
    /// Font size to use for map labels
    @State private var fontScaleFactor: Double = 1.0
    
    
    /// The selected language for the map
    @State var selectedLanguageForMap: Settings.MapLanguage.ID? = nil
    
    
    /// The selected way to handle alternatve map languages
    @State private var alternativeMapLanguageHandling: Settings.AlternativeMapLanguageHandling = .localOnly
    
    
    /// If names should be transliterated to Latin
    @State private var shouldTransliterateToLatin: Bool = false
    
    /// The selected bookmarks label position
    @State private var showBookmarkLabels: Bool = false
    
    
    /// If the bookmarks should be synced via iCloud
    @State private var shouldSync: Bool = false
    
    
    /// If the sync beta alert should be shown
    @State private var showSyncBetaAlert: Bool = false
    
    
    /// If the sync is possible
    @State private var isSyncPossible: Bool = true
    
    
    /// If our custom logging is enabled
    @State private var isLogging: Bool = false
    
    
    /// The name of the OpenStreetMap profile
    @State private var profileName: String? = nil
    
    
    /// The actual view
    var body: some View {
        NavigationView {
            List {
                Section {
                    NavigationLink {
                        ProfileView()
                    } label: {
                        HStack {
                            Image(systemName: "person.fill")
                            
                            Text("osm_profile")
                                .lineLimit(1)
                                .layoutPriority(2)
                            
                            Spacer(minLength: 0)
                                .layoutPriority(0)
                            
                            Text(profileName ?? String())
                                .lineLimit(1)
                                .foregroundStyle(.secondary)
                                .layoutPriority(1)
                        }
                    }
                }
                
                Section {
                    Toggle("autodownload", isOn: $hasAutomaticDownload)
                        .tint(.accent)
                    
                    Picker(selection: $selectedMobileDataPolicy) {
                        ForEach(Settings.MobileDataPolicy.allCases) { mobileDataPolicy in
                            Text(mobileDataPolicy.description)
                        }
                    } label: {
                        Text("mobile_data")
                    }

                    
                    Picker(selection: $selectedPowerSavingMode) {
                        ForEach(Settings.PowerSavingMode.allCases) { powerSavingMode in
                            Text(powerSavingMode.description)
                        }
                    } label: {
                        Text("power_managment_title")
                    }
                    
                    Picker(selection: $selectedDistanceUnit) {
                        ForEach(Settings.DistanceUnit.allCases) { distanceUnit in
                            Text(distanceUnit.description)
                        }
                    } label: {
                        Text("measurement_units")
                    }
                } header: {
                    HStack(spacing: 4) {
                        Image(systemName: "gearshape.2")
                            .imageScale(.small)
                        
                        Text("general")
                    }
                }
                
                Section {
                    Picker(selection: $selectedAppearance) {
                        ForEach(Settings.Appearance.allCases) { appearance in
                            Text(appearance.description)
                        }
                    } label: {
                        Text("pref_appearance_title")
                    }
                    
                    Picker(selection: $selectedCustomButtonKind) {
                        ForEach(MapCustomButton.Kind.allCases) { customButtonKind in
                            Text(customButtonKind.description)
                        }
                    } label: {
                        Text("pref_custom_button_type")
                    }
                    
                    Toggle("pref_zoom_title", isOn: $hasZoomButtons)
                        .tint(.accent)
                } header: {
                    HStack(spacing: 4) {
                        Image(systemName: "slider.horizontal.below.rectangle")
                            .imageScale(.small)
                        
                        Text("interface")
                    }
                }
                
                Section {
                    Picker(selection: $selectedMapAppearance) {
                        ForEach(Settings.Appearance.allCases) { mapAppearance in
                            Text(mapAppearance.description)
                        }
                    } label: {
                        Text("pref_mapappearance_title")
                    }

                    VStack(alignment: .leading) {
                        Text("pref_font_size")
                        Slider(
                            value: $fontScaleFactor,
                            in: 1.0...4.0,
                            step: 0.25,
                        ) {
                            Text("font_size")
                        } minimumValueLabel: {
                            Text(verbatim: "100%")
                        } maximumValueLabel: {
                            Text(verbatim: "400%")
                        }
                            .tint(.accent)
                    }
                    
                    Picker(selection: $selectedLanguageForMap) {
                        ForEach(Settings.availableLanguagesForMap) { languageForMap in
                            Text(languageForMap.localizedName)
                                .tag(languageForMap.id)
                            
                            if languageForMap.id == "auto" || languageForMap.id == "default" {
                                Divider()
                            }
                        }
                    } label: {
                        Text("pref_maplanguage_title")
                    }
                    
                    Toggle("bookmarks_text_placement_title", isOn: $showBookmarkLabels)
                        .tint(.accent)
                    
                    Picker(selection: $alternativeMapLanguageHandling) {
                        ForEach(Settings.AlternativeMapLanguageHandling.allCases) { alternativeMapLanguageHandling in
                            Text(alternativeMapLanguageHandling.description)
                        }
                    } label: {
                        VStack(alignment: .leading) {
                            Text("pref_alt_map_lang_handling")
                            
                            if selectedLanguageForMap == "default" {
                                Text("transliteration_title_disabled_summary")
                                    .font(.footnote)
                                    .foregroundStyle(.secondary)
                            }
                        }
                    }
                    .disabled(selectedLanguageForMap == "default")
                    
                    Toggle(isOn: $shouldTransliterateToLatin) {
                        Text("transliteration_title")
                    }
                    .tint(.accent)
                } header: {
                    HStack(spacing: 4) {
                        Image(systemName: "map")
                            .imageScale(.small)
                        
                        Text("map")
                    }
                }
                
                NavigationLink(destination: SettingsNavigationView()) {
                    HStack {
                        Image(systemName: "arrow.up.right.diamond")
                        
                        Text("prefs_group_route")
                            .lineLimit(1)
                    }
                }
                
                Section {
                    Toggle(isOn: $shouldSync) {
                        VStack(alignment: .leading) {
                            HStack {
                                Image(systemName: "icloud")
                                
                                Text("icloud_sync")
                            }
                            
                            if !isSyncPossible {
                                Text("icloud_disabled_message")
                                    .font(.footnote)
                                    .foregroundStyle(.secondary)
                            }
                        }
                    }
                    .tint(.accent)
                    .disabled(!isSyncPossible)
                    .alert("enable_icloud_synchronization_title", isPresented: $showSyncBetaAlert) {
                        Button {
                            Settings.hasShownSyncBetaAlert = true
                            Settings.shouldSync = true
                            shouldSync = true
                        } label: {
                            Text("enable")
                        }
                        
                        Button {
                            Settings.createBookmarksBackupBecauseOfSyncBeta { hasCreatedBackup in
                                if hasCreatedBackup {
                                    Settings.hasShownSyncBetaAlert = true
                                    Settings.shouldSync = true
                                    shouldSync = true
                                } else {
                                    Settings.shouldSync = false
                                    shouldSync = false
                                }
                            }
                        } label: {
                            Text("backup")
                        }
                        
                        Button(role: .cancel) {
                            // Do nothing
                        } label: {
                            Text("cancel")
                        }
                    } message: {
                        Text("enable_icloud_synchronization_message")
                    }
                    
                }
                
                Section {
                    NavigationLink {
                        CustomMapServerView { url in
                            customMapDownloadUrl = url
                        }
                    } label: {
                        HStack {
                            Text("custom_map_server")
                            Spacer()
                            if customMapDownloadUrl.isEmpty {
                                Text("not_set")
                                    .foregroundStyle(.gray)
                            } else {
                                Text(customMapDownloadUrl)
                                    .foregroundStyle(.gray)
                                    .lineLimit(1)
                            }
                        }
                    }

                    Toggle(isOn: $isLogging) {
                        VStack(alignment: .leading) {
                            Text("enable_logging")
                            
                            if isLogging {
                                Text(Settings.logSize, formatter: Settings.logSizeFormatter)
                                    .font(.footnote)
                                    .foregroundStyle(.secondary)
                            }
                        }
                    }
                    .tint(.accent)
                } footer: {
                    Text("enable_logging_warning_message")
                }
            }
            .navigationTitle("settings")
            .navigationBarTitleDisplayMode(.inline)
            .toolbar {
                ToolbarItem(placement: .confirmationAction) {
                    if #available(iOS 26, *) {
                        Button {
                            dismiss()
                        } label: {
                            Label("close", systemImage: "xmark")
                        }
                        .buttonStyle(.glassProminent)
                    } else {
                        Button {
                            dismiss()
                        } label: {
                            Text("close")
                        }
                    }
                }
            }
            .onAppear {
                // Refresh the profile name to handle login / logout
                profileName = Profile.name
            }
        }
        .navigationViewStyle(StackNavigationViewStyle())
        .onAppear {
            hasAutomaticDownload = Settings.hasAutomaticDownload
            selectedMobileDataPolicy = Settings.mobileDataPolicy
            customMapDownloadUrl = Settings.customMapDownloadUrl
            selectedPowerSavingMode = Settings.powerSavingMode
            selectedDistanceUnit = Settings.distanceUnit
            selectedAppearance = Settings.appearance
            selectedCustomButtonKind = Settings.customButtonKind
            hasZoomButtons = Settings.hasZoomButtons
            selectedMapAppearance = Settings.mapAppearance
            fontScaleFactor = Settings.fontScaleFactor
            selectedLanguageForMap = Settings.languageForMap
            alternativeMapLanguageHandling = Settings.alternativeMapLanguageHandling
            shouldTransliterateToLatin = Settings.shouldTransliterateToLatin
            showBookmarkLabels = Settings.showBookmarkLabels
            shouldSync = Settings.shouldSync
            isLogging = Settings.isLogging
        }
        .onChange(of: hasAutomaticDownload) { changedHasAutomaticDownload in
            Settings.hasAutomaticDownload = changedHasAutomaticDownload
        }
        .onChange(of: selectedMobileDataPolicy) { changedSelectedMobileDataPolicy in
            Settings.mobileDataPolicy = changedSelectedMobileDataPolicy
        }
        .onChange(of: selectedPowerSavingMode) { changedSelectedPowerSavingMode in
            Settings.powerSavingMode = changedSelectedPowerSavingMode
        }
        .onChange(of: selectedDistanceUnit) { changedSelectedDistanceUnit in
            Settings.distanceUnit = changedSelectedDistanceUnit
        }
        .onChange(of: selectedAppearance) { changedSelectedAppearance in
            Settings.appearance = changedSelectedAppearance
        }
        .onChange(of: selectedCustomButtonKind) { changedSelectedCustomButtonKind in
            Settings.customButtonKind = changedSelectedCustomButtonKind
        }
        .onChange(of: hasZoomButtons) { changedHasZoomButtons in
            Settings.hasZoomButtons = changedHasZoomButtons
        }
        .onChange(of: selectedMapAppearance) { changedSelectedMapAppearance in
            Settings.mapAppearance = changedSelectedMapAppearance
        }
        .onChange(of: fontScaleFactor) { changedFontScaleFactor in
            Settings.fontScaleFactor = changedFontScaleFactor
        }
        .onChange(of: selectedLanguageForMap) { changedSelectedLanguageForMap in
            if let changedSelectedLanguageForMap {
                Settings.languageForMap = changedSelectedLanguageForMap
            }
        }
        .onChange(of: alternativeMapLanguageHandling) { changedAlternativeMapLanguageHandling in
            Settings.alternativeMapLanguageHandling = changedAlternativeMapLanguageHandling
        }
        .onChange(of: shouldTransliterateToLatin) { changedShouldTransliterateToLatin in
            Settings.shouldTransliterateToLatin = changedShouldTransliterateToLatin
        }
        .onChange(of: showBookmarkLabels) { showBookmarkLabels in
            Settings.showBookmarkLabels = showBookmarkLabels
        }
        .onChange(of: shouldSync) { changedShouldSync in
            if changedShouldSync, !Settings.hasShownSyncBetaAlert {
                showSyncBetaAlert = true
                shouldSync = false
            } else {
                Settings.shouldSync = changedShouldSync
            }
        }
        .onChange(of: isLogging) { changedIsLogging in
            Settings.isLogging = changedIsLogging
        }
        .onReceive(Settings.syncStatePublisher) { syncState in
            isSyncPossible = syncState.isAvailable
        }
        .accentColor(.toolbarAccent)
    }

}
