<p align="center">
  <img src="qml/Kadruno.png" width="88" alt="Kadruno">
</p>
<h1 align="center">Kadruno</h1>
<p align="center"><strong>Video &amp; Audio Downloader</strong></p>
<p align="center"><a href="README.md">Русский</a> · <strong>English</strong> · <a href="https://github.com/lukinism/Kadruno/issues">Report an issue</a></p>

<p align="center">
  <strong><a href="https://github.com/lukinism/Kadruno/releases/download/v0.2.0/Kadruno-0.2.0-win-x64.zip">⬇ Download for Windows x64 · v0.2.0</a></strong><br>
  Windows 10 / 11 · ZIP · <a href="https://github.com/lukinism/Kadruno/releases/tag/v0.2.0">Release notes</a> · <a href="https://github.com/lukinism/Kadruno/releases/download/v0.2.0/Kadruno-0.2.0-win-x64.zip.sha256">SHA-256</a> · <a href="LICENSE">MIT</a>
</p>

**Kadruno** downloads individual videos and entire channels with [yt-dlp](https://github.com/yt-dlp/yt-dlp). Choose the resolution, frame rate, codec, audio track and bitrate before downloading. The estimated file size changes as you adjust your selection. When video and audio come as separate streams, [FFmpeg](https://ffmpeg.org/) merges them into one file.

<picture>
  <source media="(prefers-color-scheme: light)" srcset="docs/screenshots/light.png">
  <img src="docs/screenshots/dark.png" alt="Kadruno showing the URL field, format and audio selectors, destination folder and download queue">
</picture>

[Light theme](docs/screenshots/light.png) · [Dark theme](docs/screenshots/dark.png)

## What’s new in 0.2.0

- **Video and audio bitrates.** Analyze an individual video and choose from the available streams. **Авто** (Auto) selects the highest known bitrate for the chosen format and track. Embedded audio has a fixed bitrate for each video stream.
- **Size estimates.** The estimate next to the destination folder includes both streams. If metadata is incomplete, Kadruno shows **Размер неизвестен** (Size unknown).
- **Download progress.** The bar now fills in proportion to the displayed percentage.
- **Kadruno release notifications.** Click the notification in the lower right to open a new stable release on GitHub. You can also check manually in settings.

**Upgrading from 0.1.0.** Close Kadruno, extract the new archive into a separate folder and run `bin/Kadruno.exe`. Your queue and settings carry over. If you kept tools under `bin/tools`, copy that directory to the new installation or select the existing paths in settings.

## Getting started

The interface is currently in Russian. The labels below match the buttons in the app.

1. [Download the Windows build](https://github.com/lukinism/Kadruno/releases/download/v0.2.0/Kadruno-0.2.0-win-x64.zip), extract the entire ZIP and run `bin/Kadruno.exe`. Keep the `plugins`, `qml` and `translations` folders alongside `bin`.
2. Open settings with ⚙. Install **yt-dlp** and **FFmpeg**, or enter the paths to existing installations. Keep `ffprobe.exe` next to `ffmpeg.exe`.
3. Paste a URL and click **Анализировать** (Analyze). Select a resolution, FPS, format, audio track, bitrate and destination folder. Click **Скачать** (Download).

**If Windows reports a missing MSVCP140.dll or VCRUNTIME140.dll**, run `bin/vc_redist.x64.exe` from the archive and reopen Kadruno.

> Kadruno saves video with audio. Standalone MP3 export is currently unavailable. Only download content you have permission to save.

## Managing downloads

| Task | Instructions |
| --- | --- |
| Download a channel | Paste a channel URL, click **Выкачать канал** and choose a target resolution. Kadruno creates a channel folder and skips ongoing and scheduled live streams. |
| Import a list | Click **Импорт TXT**. Use a UTF-8 text file with one URL per line. Each import accepts up to 500 URLs. |
| Pause downloads | Use a task’s context menu or click **Остановить все** (Stop all). Resuming a partial file depends on the source and yt-dlp. |
| Clear history | **Удалить историю** clears completed, cancelled and failed entries. A separate checkbox includes paused tasks. |
| Remove files | In the history dialog, select **Удалить с диска** and review the list. Only listed files are eligible for the Recycle Bin. Files without a verified path stay on disk. |

Downloads run one at a time. Kadruno stores the queue and history locally in SQLite. The sun and moon switch changes the theme and remembers your preference.

## Tips and troubleshooting

- **Missing audio track.** The **Предпочитать русский оригинал** option requires a track marked as both Russian and original by the source. Uncheck it to select a track manually.
- **Format unavailable.** If the source changes a stream ID, analyze the URL again. File sizes shown before downloading are estimates.
- **Updates.** Kadruno checks GitHub for new versions of the app, yt-dlp and FFmpeg at startup and every six hours. Click a tool update notification to open settings and start the download. Kadruno verifies the SHA-256 checksum before installation. If an external build has no recognizable version, you can still update it manually.
- **Upgrading from MediaFlow.** Close the previous app. Kadruno opens the existing queue and settings if it has no profile of its own yet. Keep the existing tool directories in place.

## Building from source

Install Git, CMake 3.24+, Visual Studio 2022 with **Desktop development with C++**, and Qt 6.8+ for MSVC 2022 x64. Include Qt Quick, Quick Controls 2, Widgets, Network, SQL with the SQLite plugin, and Qt Test. WebP thumbnails require Qt Image Formats.

Open **Developer PowerShell for VS 2022** and set `$qt` to your Qt installation directory.

~~~powershell
git clone https://github.com/lukinism/Kadruno.git
cd Kadruno
$qt = 'C:\Qt\6.8.3\msvc2022_64'
$env:Path = "$qt\bin;$env:Path"

cmake -S . -B build -G "Visual Studio 17 2022" -A x64 "-DCMAKE_PREFIX_PATH=$qt" -DBUILD_TESTING=ON
cmake --build build --config Release --parallel 4
ctest --test-dir build -C Release --output-on-failure
cmake --install build --config Release --prefix dist
.\dist\bin\Kadruno.exe
~~~

Keep the `dist` directory structure intact when moving the app. If the QML scanner fails on a path containing non-ASCII characters, try a short path such as `C:\dev\Kadruno`.

By default, CTest runs five suites without downloading tools. Queue tests use a temporary profile and move their own test files to the Recycle Bin. Optional network tests require `KADRUNO_NETWORK_TEST=1` and may install tools in your user profile.

## License

Kadruno’s code is available under the [MIT License](LICENSE). [Qt](https://www.qt.io/licensing), [yt-dlp](https://github.com/yt-dlp/yt-dlp#license) and [FFmpeg](https://ffmpeg.org/legal.html) have their own licensing terms.
