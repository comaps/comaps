# Building

- [System requirements](#system-requirements)
- [Getting sources](#getting-sources)
- [Android](#android-app)
- [iOS](#ios-app)
- [Desktop](#desktop-app)
- [Map data and styles](#map-data-and-styles)

## System requirements

To build and run CoMaps you'll need a machine with at least 4Gb of RAM and 20-30Gb of disk space depending on your target platform. Expect to download 2-5Gb of files.

## Getting sources

First of all get the source code. The full CoMaps sources repository is ~3Gb in size, there are various [clone options](#special-cases-options) to reduce the download size to suit your needs.

Clone the repository including all submodules (see [Special cases options](#special-cases-options) below)

Follow the instructions for your OS, and afterwards the repository is prepared to build a CoMaps app!

### If you plan on contributing and proposing pull requests

Use the web interface at https://codeberg.org/comaps/comaps to fork the repository. Then clone the main repository (https://codeberg.org/comaps/comaps.git) first and add your fork's URL as remote. This is done to avoid you forking every git submodules as they are relative (git would expect to find submodules at your user account when cloning your fork).

Do this after cloning the main repository and remember to push to this remote.
```bash
cd comaps
git remote add my-origin ssh://git@codeberg.org/<yourusername>/comaps.git
```


## Setting up to your OS of development

<details>
  <summary><span style="font-size: 1.5em; font-weight: bold;">Linux</span></summary>

Clone the repository
```bash
git clone --recurse-submodules --shallow-submodules https://codeberg.org/comaps/comaps.git
```

### Install required packages for your specific Linux distro



<details>
  <summary><span style="font-size: 1em; font-weight: bold;">Ubuntu/Debian</span></summary>

```bash
sudo apt install build-essential cmake qt6-base-dev qt6-svg-dev qt6-positioning-dev libicu-dev libfreetype-dev libharfbuzz-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev optipng python3-venv ninja-build jq curl python3-pip python-is-python3
```
</details>

<details>
  <summary><span style="font-size: 1em; font-weight: bold;">Arch Linux</span></summary>

```bash
sudo pacman -S base-devel cmake qt6-base qt6-svg qt6-positioning icu freetype2 harfbuzz harfbuzz-utils libxrandr libxinerama libxcursor libxi ninja python-pip optipng jq
```

</details>

<details>
  <summary><span style="font-size: 1em; font-weight: bold;">Fedora</span></summary>

```bash
sudo dnf install @development-tools cmake qt6-qtbase-devel qt6-qtsvg-devel qt6-qtpositioning-devel libicu-devel harfbuzz-devel freetype-devel libXrandr-devel libXinerama-devel libXcursor-devel libXi-devel mesa-libGL-devel libglvnd-devel sqlite-devel optipng python3-pip ninja-build jq
```

</details>

<details>
  <summary><span style="font-size: 1em; font-weight: bold;">openSUSE Tumbleweed</span></summary>

```bash
sudo zypper in optipng clang qt6-network-devel qt6-widgets-devel qt6-xml-devel qt6-svg-devel qt6-opengl-devel qt6-openglwidgets-devel qt6-positioning-devel icu libicu-devel freetype2-devel harfbuzz-devel libXinerama-devel libXcursor-devel jq qt6-concurrent-devel
```

</details>

### Install Python protobuf and run ./configure.sh

The data generation tools require a specific Python `protobuf` version. You don't
need to install it manually: `./configure.sh` (run below) creates a local `.venv`
in the repository root and installs the correct version into it automatically.

If you prefer to manage `protobuf` via your system Python (e.g. a distro
`python3-protobuf` package), set `SKIP_PYTHON_VENV=1` before running `./configure.sh`
and the venv step will be skipped.

Go into the cloned repository and configure it for development:
```bash
cd comaps
./configure.sh
```

If you plan to publish the app privately in stores check [special options](#special-cases-options).

</details>

<details>
  <summary><span style="font-size: 1.5em; font-weight: bold;" id="windows">Windows 10/11</span></summary>

### WSL builds

Install [WSL](https://learn.microsoft.com/en-us/windows/wsl/install) if not already.

Run `wsl configure.sh` etc and follow appropriate Linux instructions/dependencies above. For example you'll at least need to install g++ and jq by running the following command in WSL: `sudo apt install g++ jq`

### Non-WSL Builds

Install the [Visual Studio Developer Command Prompt](https://docs.microsoft.com/en-us/visualstudio/ide/reference/command-prompt-powershell?view=vs-2022) (make sure to choose the latest MSVC x64/x86 build tool and Windows 10/11 SDK as individual components while installing Visual Studio).

Use Git Bash via [Git for Windows](https://git-scm.com/download/win) so that running `bash` results in that version and not some other Bash.

[optipng](http://optipng.sourceforge.net/) should be installed and available in the PATH (e.g. via [Chocolatey](https://chocolatey.org/): `choco install optipng`).

[uconv via ICU](https://github.com/unicode-org/icu/releases/latest) for `configure.sh` and generating Serbian Latin strings. Download `icu4c-<version>-Win64-MSVC2022.zip` from Github, extract it somewhere, and add its `bin64` folder to the top of your PATH. If you don't need to generate Serbian strings, you can also set `SKIP_GENERATE_SERBIAN_LATIN_STRINGS=1` before running `configure.sh`.

[`jq`](https://jqlang.org/) for `configure.sh` JSON strings. Install it via `winget install jqlang.jq` or [download the binary directly](https://jqlang.org/download/). Make sure it's in your PATH (able to run `jq` directly).

[`zlib` via vcpkg](https://vcpkg.io/). The Chocolatey `zlib` package has been delisted. vcpkg builds it from source with your MSVC toolchain:
```
git clone https://github.com/microsoft/vcpkg C:\vcpkg
C:\vcpkg\bootstrap-vcpkg.bat
C:\vcpkg\vcpkg install zlib:x64-windows
```

It may no longer be necessary to enable symlink support, so only do this if needed:
1. Activate _Windows Development Mode_ to enable symlinks globally:
  - Windows 10: _Settings_ -> _Update and Security_ -> _For Developers_ -> _Activate Developer Mode_
  - Windows 11: _Settings_ -> _Privacy and Security_ -> _For Developers_ -> _Activate Developer Mode_
  - Press Win + R, run `ms-settings:developers` and _Activate Developer Mode_
2. Enable [symlinks](https://git-scm.com/docs/git-config#Documentation/git-config.txt-coresymlinks) support in git. The easiest way is to reinstall the latest [Git for Windows](https://git-scm.com/download/win) with the "Enable Symlinks" checkbox checked. If you don't want to reinstall Git, then you can add `-c core.symlinks=true` parameter to the clone command below to enable symlinks for the repository.

```bash
git config --global core.symlinks true
```

Clone the repository
```bash
git clone --recurse-submodules --shallow-submodules https://codeberg.org/comaps/comaps.git
```

</details>

<details>
  <summary><span style="font-size: 1.5em; font-weight: bold;">macOS</span></summary>

Development is supported on macOS 15 and above, with the release build being compiled with Xcode 27 and the iOS 27 SDK.

Install required build dependencies and Xcode
1. Install [Xcode](https://apps.apple.com/app/xcode/id497799835?mt=12) from the App Store
2. Install [Homebrew](https://brew.sh)
3. Install Xcode Command Line Tools
4. Install required dependencies with Homebrew
5. Clone and configure the repository to be able to build the iOS app later

#### Xcode Command Line Tools
```bash
xcode-select --install
```

#### Homebrew packages
```bash
brew install wget optipng cmake ninja qt jq
```


#### Clone and configure the repository
```bash
git clone --recurse-submodules --shallow-submodules https://codeberg.org/comaps/comaps.git
cd comaps
./configure.sh
```
</details>

<details>
  <summary><span style="font-size: 1.5em; font-weight: bold;" id="special-cases-options">Special cases options</span></summary> 

If you're only doing a one-off build or your internet bandwidth or disk space is limited, add following options to the `git clone` command:

- a `--filter=blob:limit=128k` option to make a _partial clone_ (saves ~4Gb), i.e. blob files over 128k in size will be excluded from the history and downloaded on-demand - is suitable for generic development.

If you mistakenly did a `git clone` without checking out submodules, you can run `git submodule update --init --recursive --depth 1`.

To be able to publish the app in stores e.g. in Google Play its necessary to populate some configs with private keys, etc.

If you need Organic Maps and Maps.ME commits history (before the CoMaps fork) run:
```bash
git remote add om-historic https://codeberg.org/comaps/om-historic.git
git fetch --tags om-historic
git replace squashed-history historic-commits
```
It'll seamlessly replace the squashed first "Organic Maps sources as of 02.04.2025" commit with all prior commits which will work with all git commands as usual.
The `om-historic.git` repo is ~1Gb only as various historic blobs, bundled 3rd-party deps, etc. were removed from it.
If you really need them (e.g. to build a very old app version) then refer to full organicmaps.git repo please.

</details>

## Develop for:
<details>
  <summary><span style="font-size: 1.5em; font-weight: bold;">Android app</span></summary> 

### Preparing

Linux, MacOS, or Windows should work to build CoMaps for Android.

Ensure that you have at least 30GB of free space and Python 3 installed.

Install [Android Studio](https://developer.android.com/studio).

Run Android Studio and open the project in `android/` directory!
This is important, otherwise the following menus won't be visible.

Configure Android Studio:

- Open "SDK Manager" (under "More Actions" in a welcome screen or a three-dot menu in a list of recent projects screen or "Tools" top menu item in an open project).
- Switch to "SDK Tools" tab.
- Check "Show Package Details" checkbox.
- Select "CMake" version **3.30.3** or higher.
- Click "Apply" and wait for downloads and installation to finish.
- In the left pane menu select "Appearance & Behavior > System Settings > Memory Settings".
- Set "IDE max heap size" to 2048MB or more (otherwise the Studio might get stuck on "Updating indexes" when opening the project).

Configure the repository with Android SDK paths. You can do it either by [setting](https://developer.android.com/tools#environment-variables) a global environment variable pointing at your Android SDK:

```
ANDROID_HOME=<here is the absolute path to the root folder of your Android SDK installation>
```

or by running the following script, that creates `android/local.properties` file with the line `sdk.dir=<path to your Android SDK>` in it:

_Linux:_

```bash
./tools/android/set_up_android.py --sdk $HOME/Android/Sdk
```

_macOS:_

```bash
./tools/android/set_up_android.py --sdk $HOME/Library/Android/Sdk
```

_Windows 10:_ no action needed, should work out of the box.


### Set up the emulator

Set up a virtual device to use [emulator](https://developer.android.com/studio/run/emulator) ("Tools > Device Manager") or [use a hardware device for debugging](https://developer.android.com/studio/run/device).
For the emulator its recommended to choose the latest supported API Level system image. Use ABI _x86_64_ for Intel-based processors and _arm64-v8a_ for ARM-based processors (e.g. M1/M2 Macs).


### Building

There is a matrix of different build variants:

- _[Type](https://codeberg.org/comaps/comaps/src/commit/d02aefbf12a1a201090b40b395585e679b04c798/android/app/build.gradle#L278)_:
  - `Debug` is a debug version with all checks enabled.
  - `Beta` is a manual build for testing.
  - `Release` is a fully optimized version for app stores.

- _[Flavor](https://codeberg.org/comaps/comaps/src/commit/d02aefbf12a1a201090b40b395585e679b04c798/android/app/build.gradle#L179)_:
  - `Web` is a light APK without any bundled maps.
  - `Google` is a full Google Play store version including a low-zoom overview world map.
  - `Fdroid` is a version for publishing on the [F-Droid](https://f-droid.org/) open source apps store (no bundled maps;  FOSS microG services instead of Google's).
  - ...and other flavors like `Huawei`.

You can choose a build variant in Android Studio's "Build > Select Build Variant..." menu. There you can also choose a target architecture (Active ABI) like _x86_64_ (for e.g. emulator) or _arm64-v8a_ (many modern devices).
In order to build the Google variant, you need a special key which only the core developers have. For community members who want to contribute, the best selection is "fdroidBeta" or "fdroidDebug" depending on the use case.
The Active ABI can be set to "arm64-v8a".

To build and run the app in the emulator or on a hardware device use a "Run > Run (android)" menu item or press the Play / Debug button on the top right of the IDE.

To build a redistributable APK use a "Build > Build Bundle(s) / APK(s) > Build APK(s)" menu item. Generated APKs are stored in `build/outputs/apk/`.

If the build or run options do not appear in the top centre of Android Studio, force a Gradle Sync by clicking the icon in the top right (looks like an elephant and a down-left pointing arrow).

See also https://developer.android.com/studio/run.


### Debugging

To enable logging in case of crashes, after installing a debug version, run:

```bash
adb shell pm grant app.organicmaps.debug android.permission.READ_LOGS
```

### IDE setup for C++ code editing

Many IDEs for C++ development use the `clangd` Language Server Protocol (LSP) server.
In order to know how to build the source files to analyze them, it needs a `compile_commands.json` file.
To generate that file, add the `-j` parameter to `build_omim.sh` at compilation time.
This needs to be run again when C++ source files are removed or added.

```bash
tools/unix/build_omim.sh -j -r desktop
```

</details>

<details>
  <summary><span style="font-size: 1.5em; font-weight: bold;">Android Auto</span></summary>

Android Auto can be developed and tested without having a physical head unit by using [Desktop Head Unit (DHU)](https://developer.android.com/training/cars/testing/dhu). Go to Android Studio > Tools -> SDK Manager -> SDK Tools and enable "Android Auto Desktop Head Unit".

The DHU will be located at the following path: 

```
$ANDROID_HOME/extras/google/auto/desktop-head-unit`
```

Where `$ANDROID_HOME` is the path of the Android SDK on your system.
The default location is:
  - Windows: `%USERPROFILE%\Android\Sdk`
  - MacOS: `~/Library/Android/sdk`
  - Linux `~/Android/Sdk`

### With a physical phone

The [Android Auto app](https://play.google.com/store/apps/details?id=com.google.android.projection.gearhead) is required for Auto functionality. The app should be installed from Google Play before connecting a phone to the Desktop Head Unit or a real car. Android Auto doesn't work on phones without Google Play Services.

To run Android Auto, connect the phone using USB cable and run the Desktop Head Unit with the `--usb` flag:

```
$ANDROID_HOME/extras/google/auto/desktop-head-unit --usb
```

```
[REDACTED]
[I]: Found device 'SAMSUNG SAMSUNG_Android XXXXXXXXX' in accessory mode (vid=18d1, pid=2d01).
[I]: Found accessory: ifnum: 0, rd_ep: 129, wr_ep: 1
[I]: Attaching to USB device...
[I]: Attached!
```

The CoMaps icon will appear in the application list in DHU.

### With an emulated phone

The emulated device will need a recent version of Android and **must be using a
Google Play variant image**.

The Android Auto app will need to be installed inside the emulated device. You
can download it from [APKMirror](https://www.apkmirror.com/apk/google-inc/android-auto/).
Make sure the version you download matches the architecture you are emulating, 
and is the latest available version.

<details>
<summary>Sideloading from outside the emulator</summary>

This section assumes you've downloaded the archive to your computer.

Unpack the `.apkm`:

```
unzip com.google.android.projection.gearhead_17.2.662638-release-172662638_1arch_1dpi_24lang_e37912cf480ba711cd4bd3db5050e647_apkmirror.com.apkm
```

(This will unzip a lot of files into your current working directory. You may
want to consider moving to an empty directory before unpacking.)

Install all the necessary parts, for example:

```
adb install-multiple base.apk split_config.x86_64.apk split_config.en.apk split_config.xxhdpi.apk
```

Change the command to whatever architecture, languages, and DPI you need.
</details>

<details>

<summary>Installing from inside the emulator</summary>

This section assumes you've downloaded the archive inside the emulator and you
have an shell open (`adb shell`).

Unpack the `.apkm` and move all `.apk` files into `/data/local/tmp`:

```
cd /storage/emulated/0/Download
unzip com.google.android.projection.gearhead_17.2.662638-release-172662638_1arch_1dpi_24lang_e37912cf480ba711cd4bd3db5050e647_apkmirror.com.apkm
mv *.apk /data/local/tmp
cd /data/local/tmp
```

Start an install session and install all the necessary parts, for example:

```
pm install-create
pm install-write XX base base.apk
pm install-write XX config.x86_64 split_config.x86_64.apk
pm install-write XX config.en split_config.en.apk
pm install-write XX config.xxhdpi split_config.xxhdpi.apk
pm install-commit
```

Where `XX` is the session ID. Change the command to whatever architecture,
languages, and DPI you need.
</details>

Next, access Android Auto by going to Settings > Connected devices > Connection 
preferences > Android Auto. Scroll to the bottom and tap the version a bunch of
times to enable Developer Mode. Once enabled, tap the three dots in the top
right and tap "Start head unit server".

Finally, forward port `5277` from the emulator and start the DHU:

```
adb forward tcp:5277 tcp:5277
$ANDROID_HOME/extras/google/auto/desktop-head-unit
```

There will be a few screens which pop up to grant permissions and set up Android
Auto for first use. 

#### Troubleshooting

*I see a certificate error when trying to connect the DHU.* This means your
Android Auto version is out of date. Make sure you're on a later version of
both Android and Android Auto.

### More options

#### Building from the command line

First configure `PATH` to prefer `cmake` from the Android SDK instead of the default system install:

_Linux:_

```bash
export PATH=$HOME/Android/Sdk/cmake/3.22.1/bin:$PATH
```

_macOS:_

```bash
export PATH=$HOME/Library/Android/Sdk/cmake/3.22.1/bin:$PATH
```

Check if you have a system-wide Java Runtime Environment (JRE) installed:

```bash
java -version
```

If your system doesn't have a JRE installed or Java version is less than 21 (OpenJDK)
or you want command line builds to use a JRE version bundled with the Studio
then set the `JAVA_HOME` environment variable:

_Linux:_

```bash
export JAVA_HOME=<path-to-android-studio-installation>/android-studio/jre
```

_macOS:_

```bash
export JAVA_HOME=<path-to-android-studio-installation>/Contents/jre/Contents/Home
```

Run the builds from the android subdirectory of the repository:

```bash
cd android
```

To build, install and run e.g. a _Web Debug_ version on your device/emulator:

```bash
./gradlew runWebDebug
```

Or to compile a redistributable _Fdroid Beta_ APK for testing:

```bash
./gradlew assembleFdroidBeta
```

Or to build _Beta_ APKs for all _Flavors_:

```bash
./gradlew assembleBeta
```

Run `./gradlew tasks` to see all possible build variants.

Intermediate files for each build (_Type_ + _Flavor_ + target arch) take ~3-4.5Gb of space.
To remove all intermediate build files run `./gradlew clean`.

By default the build will run for all 3 target architectures: _arm64-v8a_, _armeabi-v7a_ and _x86_64_. To speed up your build include only the arch you need by adding e.g. a `-Parm64` option to the gradle build command (other options are `-Parm32` for _armeabi-v7a_, `-Px64` for _x86_64_ and `-Px86` for _x86_).

To create separate APKs for all target arches add a `-PsplitAPK` option (by default all arches are combined in one "fat" APK).

Adding a `-Ppch` (use precompiled headers) option makes builds ~15% faster.

If building makes your computer slow and laggy, then try lowering the priority of the build process by adding a `--priority=low` option and/or add a `-Pnjobs=<N>` option to limit the number of parallel processes.

See also https://developer.android.com/studio/build/building-cmdline.

To add any of those options to in-studio builds list them in "Command-line Options" in "File > Settings... > Build, Execution, Deployment > Compiler"

#### Reduce resource usage

If you are low on RAM, disk space or traffic there are ways to reduce system requirements:
- exclude the `cpp` folder from indexing - if you do not make any work on the C++ code, this will greatly improve the start-up performance and the ram usage of Android Studio; Click on the `Project` tab on the left, find the `cpp` folder (should be next to the `java` folder), right click on it and select `Mark Directory as` -> `Excluded` (red folder icon), then restart Android Studio;
- in Android Studio enable "File > Power Save Mode";
- disable the "Android NDK Support" plugin in "Settings -> Plugins" completely and use another IDE (Visual Studio Code, Qt Creator, etc.) for editing C++ code instead;
- don't install Android Studio, run builds and emulator from command line (download [command line tools](https://developer.android.com/studio#command-line-tools-only) first and then use the [`sdkmanager`](https://developer.android.com/tools/sdkmanager) tool to install all required packages: `platform-tools`, `build-tools`, a [right version](#preparing-1) of `cmake`, maybe `emulator`...; then [set env vars](https://developer.android.com/tools#environment-variables));
- build only for target arches you actually need, e.g. `arm64`;
- for debugging use an older emulated device with low RAM and screen resolution, e.g. "Nexus S";
- make sure the emulator uses [hardware acceleration](https://developer.android.com/studio/run/emulator-acceleration);
- don't use emulator, debug on a hardware device instead.

#### Alternatives for working with C++ code

Android Studio has issues in parsing the C++ part of the project, please let us know if you know how to resolve it. As a workaround, for working C++ suggestions, you may use:

- [Qt Creator](https://www.qt.io/product/development-tools), see [setup/usage instructions](QT_CREATOR.md)
- [Eclipse](https://eclipseide.org/), see [setup/usage instructions](ECLIPSE.md)
- [Xcode](https://developer.apple.com/xcode/)
- [CLion](https://www.jetbrains.com/clion/)

For Xcode it is required to run `cmake . -g Xcode` to generate project files, while CLion and QT Creator can import CMakeLists.txt.

#### Enable Vulkan Validation

1. Download Vulkan Validation Layers
```bash
./tools/android/download_vulkan_validation_layers.py
```

2. Set `enableVulkanDiagnostics=ON` in `gradle.properties`.

If you build the app from command line, the parameter can be passed via command line.

E.g.
```
./gradlew -Parm64 -PenableVulkanDiagnostics=ON runGoogleDebug
```

#### Enable tracing
1. Set `enableTrace=ON` in `gradle.properties`.
2. Follow the guide https://perfetto.dev/docs/quickstart/android-tracing to set-up Perfetto
Example of command line for running system tracing:
```
./record_android_trace -a app.organicmaps.debug -o trace_file.perfetto-trace -t 30s -b 64mb sched freq idle am wm gfx view binder_driver hal dalvik camera input res memory
```
</details>

<details>
  <summary><span style="font-size: 1.5em; font-weight: bold;">iOS app (incl. CarPlay)</span></summary>

### Preparing

Building CoMaps for iOS requires a Mac.

Ensure that you have at least 20 GB of free space.

Perform the steps in [getting all sources](#getting-sources), including configuring the repository before you try to build and run in the Simulator


### Building and running in the Simulator

Open `xcode/CoMaps.xcworkspace` in Xcode.

Select "CoMaps" product scheme.

Choose either "iPhone _" or "iPad _" to run in the Simulator.

Compile and run the project with the Play button or command+R ("Product" → "Run").

If prompted, install Metal.

### Building and running on a physical device or Mac
You need an Apple Developer account (free or paid) to build CoMaps for a physical device, or run the iPad app on your Mac

Set up your developer account and add certificates:

- Open Xcode and click "Xcode" → "Settings"
- Open "Apple Accounts" tab
- Add your account, click on it and select your team, e.g. "Personal Team"
- Click "Manage Certificates", then "+" and choose "Apple Development".

Find your Team ID, the 10 characters after `OU=`:

```bash
security find-certificate -c "Apple Development" -p | openssl x509 -noout -subject
```

Create `xcode/local.xcconfig` with your Team ID and a unique bundle identifier:

```
COMAPS_TEAM[sdk=iphoneos*] = YOURTEAMID
COMAPS_BUNDLE_ID[sdk=iphoneos*] = app.comaps.debug.yourname
COMAPS_ENTITLEMENTS[sdk=iphoneos*] =
```

Git ignores this file, and it does not affect the Simulator builds. Don't adjust these items in the "Signing & Capabilities" tab, as that modifies the Xcode workspace tracked by git

Open `xcode/CoMaps.xcworkspace`, select the "CoMaps" scheme and choose your device or "My Mac (Designed for iPad)". Run the project, and let Xcode register the device if it asks

On an iPhone or iPad, you may also need to turn on Developer Mode in "Settings" → "Privacy & Security", and trust your certificate in "Settings" → "General" → "VPN & Device Management"

Limitations:
- The empty `COMAPS_ENTITLEMENTS` line turns off CarPlay, iCloud sync and other features that need special permissions you likely don't have on your Developer account
- The app stops opening after about 7 days if you have a free account, build it again to renew
- Testing CarPlay on a real device requires [requesting entitlements from Apple](https://developer.apple.com/documentation/carplay/requesting_carplay_entitlements)

### CarPlay

To test CarPlay:
- Xcode 16: Simply select "I/O" → "External Displays" → "CarPlay" in the Simulator
- Xcode 26: The latest Xcode 26 has the broken CarPlay display in the regular simulator, OM has made a [shim](https://github.com/organicmaps/organicmaps/pull/13507) that repairs it
- Xcode 27: There is no longer an External Display option, the only option is the dedicated CarPlay Simulator part of "Additional Tools for Xcode" available at the [developer downloads](https://developer.apple.com/download/all/). However, that requires compiling and signing the app, which is only possible if you are part of the internal development team as your developer account needs to be blessed with a CarPlay entitlement from Apple

### Spoofing GPS
It is handy to be able to simulate a different location in your simulator instance, or on your device

To select an Apple predetermined track or specific custom location, choose "Device" → "Location" in the active Simulator in Device Hub

To simulate a custom GPX track use `python3 tools/python/ios_simulator_load_gpx.py <path to your gpx>` which is a wrapper for `xcrun simctl location` for the simulator or `xcrun devicectl device simulate location` for physical devices. Default values are 60 km/h and 0.1s update intervals, but can be customized

</details>

<details>
  <summary><span style="font-size: 1.5em; font-weight: bold;">Desktop developer app</span></summary> 

See [install_desktop](INSTALL_DESKTOP.md) to install and build Desktop app for Linux and Mac OS

</details>


## Map data and styles
See readme for the [map generator](MAPS.md) and [styles](STYLES.md) if you need to customize the map files and styles.
