# macOS

Kadruno uses the same C++/Qt Quick sources on Windows and macOS. The macOS
workflow builds separate Apple Silicon (`arm64`) and Intel (`x86_64`) apps
with Qt 6.8.3 and a macOS 14 deployment target. The managed FFmpeg build
requires macOS 14 or newer. Newer locally installed Qt
versions may require a newer macOS; a deployment target cannot lower the
requirements of the Qt frameworks themselves.

macOS uses the system window title bar and native close, minimize, and
fullscreen buttons. Window dragging and resizing are handled by macOS.
Windows keeps the existing custom frame and window buttons.

## Build and run

Install Xcode Command Line Tools, CMake 3.24+, and Qt 6.8+ with Qt Quick,
Quick Controls 2, Widgets, Network, SQL/SQLite, Test, Linguist Tools, and
Image Formats. The official Qt installer provides a universal macOS SDK.
Alternatively install the required Homebrew modules:

```sh
brew install cmake ninja qtbase qtdeclarative qttools qtimageformats
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="$(brew --prefix)" -DBUILD_TESTING=ON
cmake --build build --parallel 4
QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software \
  ctest --test-dir build --output-on-failure
cmake --install build --prefix "$PWD/dist"
bash tools/package-macos.sh dist output
open build/Kadruno.app
```

For an official Qt SDK use its installation directory as `CMAKE_PREFIX_PATH`.
For example `~/Qt/6.8.3/macos`. Set `CMAKE_OSX_ARCHITECTURES=arm64` or
`x86_64` when configuring to select one architecture. Use a separate build
directory for each architecture. The package script produces a DMG and
SHA-256 file, and verifies that the installed app can load QML and SQLite.
The DMG includes Qt frameworks and plugins; end users do not need Qt installed.
Drag Kadruno to Applications to run the packaged app.
Signing is performed in a temporary staging directory to avoid metadata
added by synced folders. The installed `dist` tree is the unsigned input.

## YouTube JavaScript runtime

The macOS package bundles the official Deno 2.9.9 executable for its architecture.
Packaging downloads it from the pinned upstream release, verifies its pinned
SHA-256, and includes the MIT license. No separate Deno installation is required.
Kadruno passes the absolute runtime path via `--js-runtimes` for analysis,
channel scanning, and downloads. This works with Finder's limited PATH and
with download modes that ignore yt-dlp configuration files.

For source builds, `brew install deno` is an alternative. The app also searches
beside yt-dlp, `~/.deno/bin`, and the usual tool directories; Node is a fallback.
Official yt-dlp executables already bundle EJS scripts, so no remote script
provider is enabled by the application.

An HTTP 403 can have additional causes (expired format URLs, source restrictions,
or network problems). Re-analyze the link after updating the app/tools rather
than reusing a previously selected format. The presence of Deno alone does not
guarantee access to every video.

## yt-dlp and FFmpeg

The first-run installer downloads the universal `yt-dlp_macos` executable
from the official yt-dlp release and the matching static FFmpeg/ffprobe
archive from [binmgr/ffmpeg](https://github.com/binmgr/ffmpeg). Windows keeps
its existing yt-dlp and FFmpeg-Builds downloads. Each payload is verified
against its publisher's SHA-256 manifest before installation. macOS files
are checked for Mach-O headers and given executable permissions. FFmpeg
archives are extracted using `/usr/bin/tar` with only the expected root
`ffmpeg` and `ffprobe` entries allowed. Tools are stored in the user's
Application Support directory outside the app bundle, so updates do not
modify the signed application.

Alternatively install tools yourself:

```sh
brew install yt-dlp ffmpeg
```

Kadruno searches PATH, `/opt/homebrew/bin`, `/usr/local/bin`, and bundled
`Contents/Resources/tools`. This also works when Finder supplies a limited
PATH. Custom tool paths in Settings take precedence. `ffprobe` must be
executable and located beside `ffmpeg`. System/Homebrew tools are never
updated through Homebrew by the app; choosing an in-app update installs a
separate managed copy. Unknown external version formats are reported as
unknown rather than treated as current.

Optional live installer tests download and execute real tools in a separate
Qt test profile; they are not part of the default test run:

```sh
KADRUNO_NETWORK_TEST=1 build/tool_installer_test networkYtDlp networkFFmpeg
```

## Distribution

The package script applies an ad-hoc signature for local testing. Tagged releases publish both DMGs and the Windows ZIP together.
Ad-hoc signing does not establish a trusted publisher identity or satisfy
Gatekeeper for public downloads.

For a notarized release, sign the deployed frameworks, plugins and application
with your Developer ID certificate, configure the hardened runtime and
entitlements appropriate to Qt/QML, submit the signed archive with
`xcrun notarytool`, and staple the accepted ticket to the app with
`xcrun stapler`. Recreate the DMG and SHA-256 after stapling. Do not run
`package-macos.sh` after Developer ID signing because it replaces signatures
with ad-hoc ones. Apple credentials and certificates are intentionally not
stored in the repository. Validate the notarized package on a clean Mac.

Before publishing, test analysis, video/audio merging, audio extraction,
channel downloads, cancellation/resume, queue persistence, tool updates,
browser opening, and moving recorded downloads to Trash on each architecture.
