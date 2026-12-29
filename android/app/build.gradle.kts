import com.android.build.api.variant.BuildConfigField
import com.android.build.api.variant.ResValue
import com.github.benmanes.gradle.versions.updates.DependencyUpdatesTask
import com.github.triplet.gradle.androidpublisher.ReleaseStatus
import org.jetbrains.kotlin.gradle.dsl.JvmTarget
import org.gradle.nativeplatform.platform.internal.DefaultNativePlatform
import ru.cian.huawei.publish.BuildFormat
import ru.cian.huawei.publish.DeployType
import ru.cian.huawei.publish.ReleaseNote
import ru.cian.huawei.publish.ReleaseNotesExtension
import java.util.Locale

buildscript {
    repositories {
        google()
        mavenCentral()
    }

    dependencies {
        classpath(libs.android.tools)
        classpath(libs.triplet.play.publisher)
        classpath(libs.huawei.publish)
    }
}

plugins {
    id("com.android.application")
    id("com.github.triplet.play") version libs.versions.tripletPlayPublisher
    id("ru.cian.huawei-publish-gradle-plugin") version libs.versions.huaweiPublish
    alias(libs.plugins.compose.compiler)
    alias(libs.plugins.dependencyUpdates)
}

tasks.named<DependencyUpdatesTask>("dependencyUpdates") {
  revision = "release"
  rejectPreReleases = true
}

java {
    toolchain {
        languageVersion.set(JavaLanguageVersion.of(21))
    }
}

kotlin {
    compilerOptions {
        jvmTarget = JvmTarget.fromTarget("21")
    }
}

val appName = "CoMaps"
val appId = "app.comaps"
// These are properly set in the 'secure.properties.*' files but must be declared here for build sync to succeed.
project.ext["secretTestStoreFile"] = "comaps-test.keystore"
project.ext["secretTestStorePassword"] = ""
project.ext["secretTestKeyAlias"] = "CoMaps Test"
project.ext["secretTestKeyPassword"] = ""
project.ext["secretReleaseStoreFile"] = "comaps-release.keystore"
project.ext["secretReleaseStorePassword"] = ""
project.ext["secretReleaseKeyAlias"] = "CoMaps Release"
project.ext["secretReleaseKeyPassword"] = ""

val comapsDebugKeystorePath = "comaps-debug.keystore"
val securePropertiesReleasePath = "${project.projectDir}/secure.properties.release"
val securePropertiesTestPath = "${project.projectDir}/secure.properties.test"

val secureReleasePropertiesFileExists = File(securePropertiesReleasePath).exists()
if (secureReleasePropertiesFileExists) {
    apply(securePropertiesReleasePath)
}

val secureTestPropertiesFileExists = File(securePropertiesTestPath).exists()
if (secureTestPropertiesFileExists) {
    apply(securePropertiesTestPath)
}

android {
    namespace = "app.organicmaps"

    // required for stripWebReleaseDebugSymbols
    ndkVersion = "28.2.13676358"

    dependenciesInfo {
        // Disables dependency metadata when building APKs for IzzyOnDroid, F-Droid, and Codeberg releases.
        includeInApk = false
        // Disables dependency metadata when building Android App Bundles (for Google Play)
        includeInBundle = false
    }

    buildFeatures {
        dataBinding = true
        buildConfig = true
        resValues = true
    }

    // Users are complaining that the app should be re-downloaded from the Play Store after changing the language.
    bundle {
        language {
            enableSplit = false
        }
    }

    compileSdk = providers.gradleProperty("propCompileSdkVersion").get().toInt()

    defaultConfig {
        versionCode = rootProject.ext.get("versionCode") as Int
        versionName = rootProject.ext.get("versionName") as String
        applicationId = appId
        minSdk = providers.gradleProperty("propMinSdkVersion").get().toInt()
        targetSdk = providers.gradleProperty("propTargetSdkVersion").get().toInt()
        base.archivesName = "${appName.replace(" ", "")}-${defaultConfig.versionCode!!}"
        ndk.debugSymbolLevel = "full"
        buildConfigField("String", "REVIEW_URL", "\"\"")
        buildConfigField("String", "SUPPORT_MAIL", "\"android@comaps.app\"") // Customized in flavors.
        // Non-release variants append this git identifier to the About page version.
        buildConfigField("String", "GIT_HASH", "\"\"")
        println("Version: ${versionName!!}")
        println("VersionCode: ${versionCode!!}")
    }

    flavorDimensions += "default"

    productFlavors {
        create("google") {
            dimension = "default"
            applicationIdSuffix = ".google"
            versionName = "${android.defaultConfig.versionName!!}-Google"
            buildConfigField("String", "SUPPORT_MAIL", "\"gplay@comaps.app\"")
            buildConfigField("String", "REVIEW_URL", "\"market://details?id=app.comaps.google\"")
        }

        // Distributed directly by the project, e.g. in repo releases, chats, etc.
        create("web") {
            dimension = "default"
            versionName = android.defaultConfig.versionName!!
            buildConfigField("String", "SUPPORT_MAIL", "\"apk@comaps.app\"")
        }

        create("fdroid") {
            dimension = "default"
            applicationIdSuffix = ".fdroid"
            versionName = "${android.defaultConfig.versionName!!}-FDroid"
            buildConfigField("String", "SUPPORT_MAIL", "\"fdroid@comaps.app\"")
        }

        create("huawei") {
            val huaweiVersionCodeBase = 1_00_00_00_00
            dimension = "default"
            applicationIdSuffix = ".huawei"
            versionName = "${android.defaultConfig.versionName!!}-Huawei"
            versionCode = huaweiVersionCodeBase + android.defaultConfig.versionCode!!
            buildConfigField("String", "SUPPORT_MAIL", "\"huawei@comaps.app\"")
            buildConfigField("String", "REVIEW_URL", "\"appmarket://details?id=app.comaps\"")
        }
    }

    playConfigs {
        create("googleRelease") {
            enabled = true
        }
    }

    splits.abi {
        isEnable = project.hasProperty("splitApk").also { println("Create separate apks: $it") }
        reset()
        include("x86", "armeabi-v7a", "arm64-v8a", "x86_64")
        isUniversalApk = true
    }

    // Only bundle wrap.sh when arm64-v8a is actually compiled.
    val hasArm64Property = project.run { hasProperty("arm64") || hasProperty("arm64-v8a") }
    val hasNonArm64Property = project.run {
        hasProperty("arm32") || hasProperty("armeabi-v7a") || hasProperty("x86") || hasProperty("x86_64") || hasProperty("x64")
    }
    if (hasArm64Property || !hasNonArm64Property) {
        sourceSets.getByName("debug") {
            resources.directories.add("src/debugArm64/resources")
        }
    }

    lint {
        disable += "MissingTranslation"
        // https://github.com/organicmaps/organicmaps/issues/3551
        disable += listOf("MissingQuantity", "UnusedQuantity")
        // https://github.com/organicmaps/organicmaps/issues/1077
        disable += "CustomSplashScreen"
        // https://github.com/organicmaps/organicmaps/issues/3610
        disable += "InsecureBaseConfiguration"
        abortOnError = true
    }

    signingConfigs {
        getByName("debug") {
            storeFile = project.projectDir.resolve(File(comapsDebugKeystorePath))
            storePassword = "12345678"
            keyAlias = "$appName Debug"
            keyPassword = "12345678"
        }
        create("test") {
            if (!secureTestPropertiesFileExists) {
                println("$securePropertiesTestPath doesn't exist.")
            } else {
                storeFile = project.projectDir.resolve(File(project.ext["secretTestStoreFile"] as String))
                storePassword = project.ext["secretTestStorePassword"] as String
                keyAlias = project.ext["secretTestKeyAlias"] as String
                keyPassword = project.ext["secretTestKeyPassword"] as String
            }
        }
        create("release") {
            if (!secureReleasePropertiesFileExists) {
                println("$securePropertiesReleasePath doesn't exist.")
            } else {
                storeFile = project.projectDir.resolve(File(project.ext["secretReleaseStoreFile"] as String))
                storePassword = project.ext["secretReleaseStorePassword"] as String
                keyAlias = project.ext["secretReleaseKeyAlias"] as String
                keyPassword = project.ext["secretReleaseKeyPassword"] as String
            }
        }
    }

    buildTypes {
        val taskName = getGradle().startParameter.taskRequests.toString().lowercase(Locale.getDefault())

        debug {
            applicationIdSuffix = ".debug" // Allows installing debug and release builds together.
            versionNameSuffix = "-debug"
            signingConfig = signingConfigs["debug"]
            resValue("string", "app_name", "$appName Debug")
            buildConfigField("String", "GIT_HASH", "\"${rootProject.ext["gitHash"]}\"")
            isPseudoLocalesEnabled = true
        }
        release {
            if (taskName.contains("release")) {
                if (secureReleasePropertiesFileExists) {
                    println("Using RELEASE signing keys from secure.properties.release")
                    signingConfig = signingConfigs["release"]
                } else {
                    println("NO RELEASE signing keys found")
                    println("Using DEBUG signing keys")
                    signingConfig = signingConfigs["debug"]
                }
            }

            isMinifyEnabled = true
            isShrinkResources = true
            proguardFiles(getDefaultProguardFile("proguard-android-optimize.txt"), "proguard-rules.pro")
            resValue("string", "app_name", appName)
        }

        create("beta") {
            applicationIdSuffix = ".test"
            versionNameSuffix = "-test"
            if (taskName.contains("beta")) {
                if (secureTestPropertiesFileExists) {
                    println("Using TEST signing keys from secure.properties.test")
                    signingConfig = signingConfigs["test"]
                } else {
                    println("NO TEST signing keys found")
                    println("Using DEBUG signing keys")
                    signingConfig = signingConfigs["debug"]
                }
            }
            isMinifyEnabled = true
            isShrinkResources = true
            proguardFiles(getDefaultProguardFile("proguard-android-optimize.txt"), "proguard-rules.pro")
            matchingFallbacks += "release" // Use dependencies of "release" build type.
            resValue("string", "app_name", "$appName Test")
            buildConfigField("String", "GIT_HASH", "\"${rootProject.ext["gitHash"]}\"")
            isPseudoLocalesEnabled = true
        }
    }

    // We don't compress these extensions in assets/ because our random FileReader can't read zip-compressed files from apk.
    // TODO: Load all minor files via separate call to ReadAsString which can correctly handle compressed files in zip containers.
    androidResources {
        ignoreAssetsPattern = "!.svn:!.git:!.DS_Store:!*.scc:.*:<dir>_*:!CVS:!thumbs.db:!picasa.ini:!*~"
        noCompress += listOf("txt", "bin", "html", "png", "json", "mwm", "ttf", "sdf", "ui", "config", "csv", "spv", "obj")
        // Some languages not supported by Android require to be specified here to be applied
        localeFilters += listOf(
            "en",
            "af",
            "ar",
            "az",
            "be",
            "bg",
            "bn",
            "ca",
            "cs",
            "da",
            "de",
            "el",
            "en-rAU",
            "en-rGB",
            "eo",
            "es",
            "es-rMX",
            "et",
            "eu",
            "fa",
            "fi",
            "fr",
            "fr-rCA",
            "gl",
            "gsw",
            "he",
            "hi",
            "hr",
            "hu",
            "id",
            "in",
            "is",
            "it",
            "iw",
            "ja",
            "kw",
            "ko",
            "lo",
            "lt",
            "lv",
            "mr",
            "mt",
            "nb",
            "nb-rNO",
            "nl",
            "pl",
            "pt",
            "pt-rBR",
            "ro",
            "ru",
            "sl",
            "sk",
            "sr",
            "b+sr+Latn",
            "sv",
            "sw",
            "ta",
            "th",
            "tr",
            "uk",
            "vi",
            "zh",
            "zh-rHK",
            "zh-rMO",
            "zh-rTW",
        )
    }

    compileOptions {
        isCoreLibraryDesugaringEnabled = true
        sourceCompatibility = JavaVersion.VERSION_21
        targetCompatibility = JavaVersion.VERSION_21
    }
}

androidComponents {
    onVariants(selector().withBuildType("debug")) { variant ->
        variant.packaging.jniLibs.useLegacyPackaging.set(true) // for HWAsan
        variant.packaging.jniLibs.keepDebugSymbols.add("**/liborganicmaps.so") // for debug syms
    }

    onVariants(selector().withBuildType("beta")) { variant ->
        variant.packaging.jniLibs.keepDebugSymbols.add("**/liborganicmaps.so") // for debug syms
    }

    onVariants { variant ->
        val applicationId = variant.applicationId.get()
        val authorityValue = "$applicationId.provider"
        variant.buildConfigFields?.put("FILE_PROVIDER_AUTHORITY", BuildConfigField("String", "\"$authorityValue\"", ""))
        variant.manifestPlaceholders.put("FILE_PROVIDER_PLACEHOLDER", authorityValue)
        variant.resValues.put(variant.makeResValueKey("string", "app_id"), ResValue(applicationId, "Application ID"))
        val taskName = variant.name.replaceFirstChar(transform = Char::uppercase)
        tasks.register<Exec>(name = "run$taskName") {
            description = "Installs and starts the app."
            dependsOn("install$taskName")
            commandLine(
                sdkComponents.adb.get().toString(),
                "shell",
                "am",
                "start",
                "-n",
                "${variant.applicationId.get()}/app.organicmaps.DownloadResourcesActivity",
                "-a",
                "android.intent.action.MAIN",
                "-c",
                "android.intent.category.LAUNCHER"
            )
        }
    }
}

dependencies {
    implementation(libs.androidx.compose.ui)
    implementation(libs.androidx.compose.ui.text)
    val composeBom = platform(libs.androidx.compose.bom)

    implementation(project(":sdk"))
    coreLibraryDesugaring(libs.android.tools.desugar)

    // Google Play Location Services
    // TODO(@pastk): enabled via microG in all flavors,
    // so move google/java/app/organicmaps/location/* into main/ and remove symlinks.
    //
    // Please add symlinks to google/java/app/organicmaps/location for each new gms-enabled flavor below:
    // ```
    // mkdir -p src/$flavor/java/app/organicmaps/
    // ln -sf ../../../../google/java/app/organicmaps/location src/$flavor/java/app/organicmaps/
    // ls -la src/$flavor/java/app/organicmaps/location/GoogleFusedLocationProvider.java
    // ```
    //
    // microG project's FOSS re-implementation of the proprietary libs.google.services.location
    implementation(libs.microg.services.location)
    implementation(composeBom)
    implementation(libs.androidx.core)
    implementation(libs.androidx.core.ktx)
    implementation(platform(libs.jetbrains.kotlin.bom))
    implementation(libs.androidx.annotation)
    implementation(libs.androidx.appcompat)
    implementation(libs.androidx.car.app)
    implementation(libs.androidx.car.app.projected)
    implementation(libs.androidx.constraintlayout)
    implementation(libs.androidx.fragment)
    implementation(libs.androidx.preference)
    implementation(libs.androidx.recyclerview)
    implementation(libs.androidx.work.runtime)
    implementation(libs.androidx.lifecycle.process)
    implementation(libs.androidx.compose.foundation)
    implementation(libs.androidx.compose.activity)
    implementation(libs.androidx.compose.material3)
    implementation(libs.androidx.documentfile)
    implementation(libs.android.material)
    // Fix for app/organicmaps/util/FileUploadWorker.java:14: error: cannot access ListenableFuture
    // https://github.com/organicmaps/organicmaps/issues/6106
    implementation(libs.google.guava)
    implementation(libs.appdevnext.androidchart)
    implementation(project(":jndcrash"))

    // Test Dependencies
    androidTestImplementation(libs.androidx.test.junit)
    androidTestImplementation(composeBom)
    testImplementation(libs.junit)
    testImplementation(libs.mockito.core)
}

play {
    enabled = false
    track = "production"
    defaultToAppBundles = true
    releaseStatus = ReleaseStatus.IN_PROGRESS
    userFraction = 0.2 // Rollout to 20% of users.
    serviceAccountCredentials = File("google-play.json")
}

huaweiPublish {
    instances {
        create("huaweiRelease") {
            credentialsPath = "$projectDir/huawei-appgallery.json"
            buildFormat = BuildFormat.AAB
            deployType = DeployType.DRAFT
            val releaseDescriptions = mutableListOf<ReleaseNote>()
            val localeOverride = mapOf(
                "am" to "am-ET",
                "gu" to "gu_IN",
                "iw-IL" to "he_IL",
                "kn-IN" to "kn_IN",
                "ml-IN" to "ml_IN",
                "mn-MN" to "mn_MN",
                "mr-IN" to "mr_IN",
                "ta-IN" to "ta_IN",
                "te-IN" to "te_IN",
            )
            fileTree(baseDir = "$projectDir/src/fdroid/play/listings")
                .matching { include("**/release-notes.txt") }
                .forEach { file ->
                    localeOverride[file.parentFile.name]?.let { name ->
                        releaseDescriptions += ReleaseNote(lang = name, filePath = file.path)
                    }
                }
            releaseNotes = ReleaseNotesExtension(descriptions = releaseDescriptions, removeHtmlTags = true)
        }
    }
}

tasks.withType<JavaCompile>().configureEach {
    options.compilerArgs.addAll(listOf("-Xlint:unchecked", "-Xlint:deprecation"))
}

tasks.named("preBuild") {
    dependsOn(":executeConfigureScript")
}

rootProject.subprojects {
    afterEvaluate {
        val extension = extensions.findByType(com.android.build.api.dsl.LibraryExtension::class.java)
        // Use, for example, -Parm32 Gradle parameter to build only for armeabi-v7a.
        extension?.defaultConfig?.ndk {
            abiFilters.clear()
            if (project.hasProperty("arm32") || project.hasProperty("armeabi-v7a")) {
                abiFilters.add("armeabi-v7a")
            }
            if (project.hasProperty("arm64") || project.hasProperty("arm64-v8a")) {
                abiFilters.add("arm64-v8a")
            }
            if (project.hasProperty("x86")) {
                abiFilters.add("x86")
            }
            if (project.hasProperty("x86_64") || project.hasProperty("x64")) {
                abiFilters.add("x86_64")
            }
            if (abiFilters.isEmpty()) {
                abiFilters.add("armeabi-v7a")
                abiFilters.add("arm64-v8a")
                // For the emulator, Chromebooks and some Intel Atom devices.
                abiFilters.add("x86_64")
            }
            println("Building ${this@subprojects} for $abiFilters architectures.")
        }
    }
}
