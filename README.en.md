<p align="center">
  <img src="qml/Kadruno.png" width="88" alt="Kadruno">
</p>
<h1 align="center">Kadruno</h1>
<p align="center"><strong>Video &amp; Audio Downloader</strong></p>
<p align="center"><a href="README.md">Русский</a> · <strong>English</strong> · <a href="https://github.com/lukinism/Kadruno/issues">Report an issue</a></p>

<p align="center">
  <strong>Download Kadruno 0.8.0</strong><br>
  <a href="https://github.com/lukinism/Kadruno/releases/download/v0.8.0/Kadruno-0.8.0-win-x64.zip">Windows x64 · ZIP</a> ·
  <a href="https://github.com/lukinism/Kadruno/releases/download/v0.8.0/Kadruno-0.8.0-macos-arm64.dmg">Mac Apple Silicon · DMG</a> ·
  <a href="https://github.com/lukinism/Kadruno/releases/download/v0.8.0/Kadruno-0.8.0-macos-x86_64.dmg">Mac Intel · DMG</a><br>
  <a href="https://github.com/lukinism/Kadruno/releases/tag/v0.8.0">Release notes</a> ·
  <a href="https://github.com/lukinism/Kadruno/releases/download/v0.8.0/SHA256SUMS.txt">SHA-256 checksums</a>
</p>

**Kadruno** is a Windows and macOS app for saving videos with or without sound and downloading individual audio tracks. Choose the resolution, frame rate, language, codec and bitrate. Kadruno uses [yt-dlp](https://github.com/yt-dlp/yt-dlp) to download individual files and entire channels and [FFmpeg](https://ffmpeg.org/) to process video and audio.

## What’s new in 0.8.0

After analyzing a single URL, open [Download options](#download-options-in-080) to convert video or audio, save subtitles and covers, or download a clip. The queue and status bar show the clip’s progress, processed time and current file size.

**Windows**

<picture>
  <source media="(prefers-color-scheme: light)" srcset="docs/screenshots/light-en.png">
  <img src="docs/screenshots/dark-en.png" alt="Kadruno showing the URL field, format and audio selectors, destination folder and download queue">
</picture>

<details><summary>macOS</summary>

![Kadruno · macOS](docs/screenshots/macos-en.png)

</details>

[Light theme](docs/screenshots/light-en.png) · [Dark theme](docs/screenshots/dark-en.png)

## Installation

- **Windows 10/11 x64.** Extract the entire ZIP into a new folder and run `Kadruno.exe`. Keep `qt.conf` and the `bin`, `plugins`, `qml` and `translations` folders beside it. The ZIP includes the Visual C++ runtime. Kadruno detects installed Deno or Node.js for YouTube.
- **macOS 14 or later.** Check Apple menu → About This Mac. Choose Apple Silicon for an Apple M-series chip or Intel for an Intel processor. Open the DMG and drag Kadruno to Applications. Both builds include Deno. They are ad hoc signed without Developer ID or Apple notarization, so macOS may block launch.

[Code signing policy](docs/CODE_SIGNING.md) · [Privacy policy](docs/PRIVACY.md) · [Release guide](docs/RELEASING.md)

## Getting started

1. Click **Update** in the [first launch prompt](docs/screenshots/setup-en.png) to install yt-dlp and FFmpeg with ffprobe. If you already have them, click **Later** and set their paths in Settings if needed. Keep ffmpeg and ffprobe in the same folder.
2. For a single video, paste a URL and click **Analyze**. To keep both video and audio, leave both mode checkboxes unchecked. Choose your settings and folder, then click **Download**.

## How to save video without sound

For a single URL, enable **Video only**, select the quality and click **Download video**. If the audio is embedded, Kadruno needs FFmpeg and shows the output format (MKV or MP4) below the download controls.

![Video only in Kadruno](docs/screenshots/silent-en.png)

## How to save audio only

For a single link, enable **Audio only**, choose the track, codec and bitrate, then click **Download audio**. Separate audio streams keep their original format by default. For embedded audio, Kadruno temporarily downloads the video and extracts the sound using FFmpeg and ffprobe.

![Audio only with track and bitrate selection](docs/screenshots/audio-en.png)

> Only download content you have permission to save.

## Download options in 0.8.0

1. Paste a single URL, click **Analyze** and choose your streams. For MP3, select **Audio only** first.
2. Open **Download options** next to the destination folder. Conversion and clipping require FFmpeg and ffprobe.
3. Click **Apply**, then download. To get just subtitles or a cover, select them and click the corresponding button at the bottom left of the options dialog.

| Option | Choices |
| --- | --- |
| Format | Keep the original format by default. Choose MP4, MKV or WebM for video, or MP3 (128, 192, 256 or 320 kbps), M4A, Opus, WAV or FLAC for audio. |
| Subtitles | Save a track as a separate file in the original format, SRT or VTT. Automatic captions are marked “auto”. |
| Cover | Keep the original image or convert it to JPG or PNG. |
| Clip | For a recording with a known duration, drag the handles or enter seconds, `MM:SS` or `HH:MM:SS`. For example, `01:05` to `01:40` gives a 35-second clip. Subtitle files retain the full recording’s timestamps and text. |

Each queued task keeps its own options. Analyzing a new link resets the selection. Track availability and cut accuracy depend on the source and codecs.

![Audio conversion and clip selection](docs/screenshots/export-en.png)

## Channels and playlists

1. Choose a destination, paste the URL and click **Channel or playlist**. For a video URL with a `list` parameter, this button opens the playlist. **Analyze** opens the single video.
2. Choose a quality and video types. To download everything since March 1, 2024, enter `01.03.2024` under **From date** and leave **To date** blank. For March alone, also enter `31.03.2024` under **To date**. Both dates are inclusive. Leave both blank to include all dates.
3. Optionally enable **Estimate download size**. Click **Preview videos**. Checking dates and sizes can take time.
4. Uncheck individual videos or click **Deselect all** and pick the ones you want. Click **Download** to queue the selected videos. Kadruno saves them in a subfolder named after the channel or playlist.

Kadruno skips ongoing and scheduled live streams and duplicate links in the same folder. It identifies video types from source metadata and tab URLs. Unmarked Shorts or archived streams may appear as regular videos. A date filter excludes videos with unknown dates. The summary counts missing size estimates separately from the total.

## Managing downloads

| Task | Instructions |
| --- | --- |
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

For macOS, see [Build and package for Mac](docs/MACOS.md). The commands below are for Windows.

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

By default, CTest runs five suites without downloading tools. Queue tests use a temporary profile and move their own test files to the Recycle Bin. Optional network tests require `KADRUNO_NETWORK_TEST=1`; installer tests download tools into a separate Qt test profile.

To test media export, put yt-dlp, ffmpeg and ffprobe on `PATH` and set `KADRUNO_MEDIA_TEST=1` before running CTest. The test creates a short recording and serves it over a local HTTP server.

## Windows release signing

After installing to `dist` and before creating the ZIP and SHA-256 checksum, publishers can run `.\tools\sign-release.ps1 -Thumbprint $thumbprint -TimestampUrl $timestampUrl` in Developer PowerShell with Windows SDK SignTool. Supply the thumbprint of a trusted code signing certificate in the current user's store and the RFC 3161 timestamp service URL. The script verifies the resulting signature. [SmartScreen](https://learn.microsoft.com/windows/apps/package-and-deploy/smartscreen-reputation) may still warn about a new signed build.

## License

Kadruno’s code is available under the [MIT License](LICENSE). [Qt](https://www.qt.io/licensing), [yt-dlp](https://github.com/yt-dlp/yt-dlp#license) and [FFmpeg](https://ffmpeg.org/legal.html) have their own licensing terms.

Interface icons come from [Lucide](https://lucide.dev/icons/). See the [Lucide and Feather licenses](packaging/licenses/Lucide.txt).
