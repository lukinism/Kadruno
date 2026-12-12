<p align="center">
  <img src="qml/Kadruno.png" width="88" alt="Kadruno">
</p>
<h1 align="center">Kadruno</h1>
<p align="center"><strong>Video &amp; Audio Downloader</strong></p>
<p align="center"><a href="README.md">Русский</a> · <strong>English</strong> · <a href="https://github.com/lukinism/Kadruno/issues">Report an issue</a></p>

<p align="center">
  <strong><a href="https://github.com/lukinism/Kadruno/releases/download/v0.3.0/Kadruno-0.3.0-win-x64.zip">⬇ Download for Windows x64 · v0.3.0</a></strong><br>
  Windows 10 / 11 · ZIP · <a href="https://github.com/lukinism/Kadruno/releases/tag/v0.3.0">Release notes</a> · <a href="LICENSE">MIT</a>
</p>

**Kadruno** downloads individual videos and entire channels with [yt-dlp](https://github.com/yt-dlp/yt-dlp). Choose the resolution, frame rate, codec, audio track and bitrate before downloading. The estimated file size changes as you adjust your selection. When video and audio come as separate streams, [FFmpeg](https://ffmpeg.org/) merges them into one file.

[Code signing policy](docs/CODE_SIGNING.md) · [Privacy policy](docs/PRIVACY.md) · [Release guide](docs/RELEASING.md)

<picture>
  <source media="(prefers-color-scheme: light)" srcset="docs/screenshots/light-en.png">
  <img src="docs/screenshots/dark-en.png" alt="Kadruno showing the URL field, format and audio selectors, destination folder and download queue">
</picture>

[Light theme](docs/screenshots/light-en.png) · [Dark theme](docs/screenshots/dark-en.png)

## What’s new in 0.3.0

If you already have 0.3.0, download the ZIP again. The version number is unchanged, so the app will not show an update notification.

- **What’s new.** The changelog opens once on the first launch of this build. You can reopen it offline from **Settings → What’s new**.
- **Browser for links.** Choose an installed browser or use the system default. This setting does not sign yt-dlp into a website.
- **Choose a yt-dlp build.** You can see the file name and version in Settings. Select `yt-dlp_x86.exe` from Downloads to use it for analysis, channels and downloads.
- **Launch from the top level.** The refreshed ZIP places `Kadruno.exe` in the root and keeps DLLs in `bin`.
- **English and Russian.** Choose **Settings → Interface language**. The system default selects Russian on Russian-language systems and English elsewhere. You can switch without restarting or losing your bitrate selections.
- **Audio tracks.** When you analyze a video, tracks matching your system language appear first regardless of the interface language. You can select another track manually.
- **Readable formats.** See labels such as 1080p · Full HD, H.264 and AAC. “Separate audio” means FFmpeg merges the selected track into the video.
- **Resizable window.** Drag any edge or corner. Double-click the title bar to maximize or restore the window.

**Upgrading from earlier versions.** Close Kadruno, extract the new archive into a separate folder and run `Kadruno.exe`. Your queue and settings carry over. If you kept tools under `bin/tools`, copy that directory to the new installation or select the existing paths in settings.

## Getting started

1. [Download the Windows build](https://github.com/lukinism/Kadruno/releases/download/v0.3.0/Kadruno-0.3.0-win-x64.zip), extract the entire ZIP and run `Kadruno.exe`. The executable is at the top level. Keep `qt.conf` and the `bin`, `plugins`, `qml` and `translations` folders beside it.
2. Open settings with ⚙. Install **yt-dlp** and **FFmpeg**, or enter the paths to existing installations. Keep `ffprobe.exe` next to `ffmpeg.exe`.
3. Paste a URL and click **Analyze**. Select a resolution, FPS, format, audio track, bitrate and destination folder. Click **Download**.

The ZIP includes the Visual C++ runtime. The [release notes](https://github.com/lukinism/Kadruno/releases/tag/v0.3.0) include its SHA-256 checksum. This release is unsigned.

> Kadruno saves video with audio. Standalone MP3 export is currently unavailable. Only download content you have permission to save.

## Managing downloads

| Task | Instructions |
| --- | --- |
| Download a channel | Paste a channel URL, click **Download channel** and choose a target resolution. Kadruno creates a channel folder and skips ongoing and scheduled live streams. |
| Import a list | Click **Import TXT**. Use a UTF-8 text file with one URL per line. Each import accepts up to 500 URLs. |
| Pause downloads | Use a task’s context menu or click **Pause all**. Resuming a partial file depends on the source and yt-dlp. |
| Clear history | **Clear history** clears completed, cancelled and failed entries. A separate checkbox includes paused tasks. |
| Remove files | In the history dialog, select **Delete from disk** and review the list. Only listed files are eligible for the Recycle Bin. Files without a verified path stay on disk. |

Downloads run one at a time. Kadruno stores the queue and history locally in SQLite. The sun and moon switch changes the theme and remembers your preference.

## Tips and troubleshooting

**Settings → Browser** controls where Kadruno opens release links and videos that require sign-in. The list includes the system default and detected installations of Chrome, Firefox, Edge, Opera, Brave, Yandex Browser and Vivaldi. If the selected browser is removed, Kadruno uses the system default. This setting does not sign yt-dlp into a website.

- **Missing audio track.** The **Prefer original Russian audio** option requires a track marked as both Russian and original by the source. Uncheck it to select a track manually.
- **Format unavailable.** If the source changes a stream ID, analyze the URL again. File sizes shown before downloading are estimates.
- **Updates.** Kadruno checks GitHub for new versions of the app, yt-dlp and FFmpeg at startup and every six hours. Click a tool update notification to open settings and start the download. Kadruno verifies the SHA-256 checksum before installation. If an external build has no recognizable version, you can still update it manually.
- **Upgrading from MediaFlow.** Close the previous app. Kadruno opens the existing queue and settings if it has no profile of its own yet. Keep the existing tool directories in place.

## Building from source

Install Git, CMake 3.24+, Visual Studio 2022 with **Desktop development with C++**, and Qt 6.8+ for MSVC 2022 x64. Include Qt Quick, Quick Controls 2, Widgets, Network, SQL with the SQLite plugin, Qt Test and Qt Linguist Tools. WebP thumbnails require Qt Image Formats.

Open **Developer PowerShell for VS 2022** and set `$qt` to your Qt installation directory.

~~~powershell
git clone https://github.com/lukinism/Kadruno.git
cd Kadruno
$qt = 'C:\Qt\6.8.3\msvc2022_64'
$env:Path = "$qt\bin;$env:Path"

cmake -S . -B build -G "Visual Studio 17 2022" -A x64 "-DCMAKE_PREFIX_PATH=$qt" -DBUILD_TESTING=ON
cmake --build build --config Release --parallel 4
ctest --test-dir build -C Release --output-on-failure
cmake --install build --config Release --prefix "$PWD/dist"
.\dist\Kadruno.exe
~~~

Keep the `dist` directory structure intact when moving the app. If the QML scanner fails on a path containing non-ASCII characters, try a short path such as `C:\dev\Kadruno`.

By default, CTest runs five suites without downloading tools. Queue tests use a temporary profile and move their own test files to the Recycle Bin. Optional network tests require `KADRUNO_NETWORK_TEST=1` and may install tools in your user profile.

## Windows release signing

After installing to `dist` and before creating the ZIP and SHA-256 checksum, publishers can run `.\tools\sign-release.ps1 -Thumbprint $thumbprint -TimestampUrl $timestampUrl` in Developer PowerShell with Windows SDK SignTool. Supply the thumbprint of a trusted code signing certificate in the current user's store and the RFC 3161 timestamp service URL. The script verifies the resulting signature. [SmartScreen](https://learn.microsoft.com/windows/apps/package-and-deploy/smartscreen-reputation) may still warn about a new signed build.

## License

Kadruno’s code is available under the [MIT License](LICENSE). [Qt](https://www.qt.io/licensing), [yt-dlp](https://github.com/yt-dlp/yt-dlp#license) and [FFmpeg](https://ffmpeg.org/legal.html) have their own licensing terms.
