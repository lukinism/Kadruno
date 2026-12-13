<p align="center">
  <img src="qml/Kadruno.png" width="88" alt="Kadruno">
</p>
<h1 align="center">Kadruno</h1>
<p align="center"><strong>Video &amp; Audio Downloader</strong></p>
<p align="center"><strong>Русский</strong> · <a href="README.en.md">English</a> · <a href="https://github.com/lukinism/Kadruno/issues">Сообщить об ошибке</a></p>

<p align="center">
  <strong>Скачать Kadruno 0.6.0</strong><br>
  <a href="https://github.com/lukinism/Kadruno/releases/download/v0.6.0/Kadruno-0.6.0-win-x64.zip">Windows x64 · ZIP</a> · <a href="https://github.com/lukinism/Kadruno/releases/download/v0.6.0/Kadruno-0.6.0-macos-arm64.dmg">Mac Apple Silicon · DMG</a> · <a href="https://github.com/lukinism/Kadruno/releases/download/v0.6.0/Kadruno-0.6.0-macos-x86_64.dmg">Mac Intel · DMG</a>
</p>

**Kadruno** скачивает видео со звуком, видео без звука и отдельные аудиодорожки в Windows и macOS. Можно выбрать разрешение, частоту кадров, язык, кодек и битрейт. Kadruno использует [yt-dlp](https://github.com/yt-dlp/yt-dlp) для загрузки отдельных файлов и целых каналов, а [FFmpeg](https://ffmpeg.org/) для обработки видео и звука.

[Code signing policy](docs/CODE_SIGNING.md) · [Конфиденциальность](docs/PRIVACY.md) · [Выпуск и SignPath](docs/RELEASING.md)

**Windows**

<picture>
  <source media="(prefers-color-scheme: light)" srcset="docs/screenshots/light.png">
  <img src="docs/screenshots/dark.png" alt="Kadruno — поле ссылки, выбор качества, аудиодорожки и папки, очередь загрузок">
</picture>

<details><summary>macOS</summary>

![Kadruno · macOS](docs/screenshots/macos.png)

</details>

[Светлая тема](docs/screenshots/light.png) · [Тёмная тема](docs/screenshots/dark.png)

## Что нового в 0.6.0

Kadruno теперь работает на Windows 10/11 x64 и macOS 14+. На Mac доступны системные кнопки окна, встроенный Deno для YouTube и поиск инструментов Homebrew. На Windows приложение распознаёт установленный Deno или Node.js.

[Изменения и SHA-256](https://github.com/lukinism/Kadruno/releases/tag/v0.6.0)

**На Mac** откройте DMG для своего процессора и перетащите приложение в «Программы». Сборка подписана локально без Developer ID и нотариализации Apple. macOS может заблокировать запуск.

## Начало работы

1. [Скачайте архив для Windows](https://github.com/lukinism/Kadruno/releases/download/v0.6.0/Kadruno-0.6.0-win-x64.zip), распакуйте его целиком и запустите `Kadruno.exe`. Программа запускается из корня распакованной папки. Оставьте рядом с ней `qt.conf` и папки `bin`, `plugins`, `qml` и `translations`.
2. При первом запуске нажмите **Обновить** в [окне установки](docs/screenshots/setup.png), если нужны инструменты. Если они уже установлены, выберите **Позже** и укажите пути в настройках. Рядом с `ffmpeg.exe` должен находиться `ffprobe.exe`.
3. Вставьте ссылку и нажмите **Анализировать**. Для видео со звуком оставьте обе галочки снятыми. Выберите параметры, папку и нажмите **Скачать**.

Библиотеки Visual C++ входят в архив. Контрольная сумма SHA-256 указана в [описании выпуска](https://github.com/lukinism/Kadruno/releases/tag/v0.6.0).

## Как скачать видео без звука

Для отдельной ссылки включите **Видео без звука**, выберите качество и нажмите **Скачать видео**. Если звук встроен, понадобится FFmpeg. В этом случае Kadruno покажет под кнопкой итоговый формат файла (MKV или MP4).

![Видео без звука в Kadruno](docs/screenshots/silent.png)

## Как скачать только звук

Для отдельной ссылки включите «Только аудио», выберите дорожку, кодек и битрейт, затем нажмите «Скачать аудио». Отдельный поток сохраняется в исходном формате без перекодирования. Если звук встроен в видео, Kadruno временно загрузит видео и извлечёт звук с помощью FFmpeg и ffprobe. Оба режима действуют только для отдельных ссылок. Загрузка каналов и импорт TXT работают как прежде.

![Только аудио — выбор дорожки и битрейта](docs/screenshots/audio.png)

> Автоматической конвертации в MP3 нет. Загружайте только материалы, которые вам разрешено сохранять.

## Работа с очередью

| Задача | Как это сделать |
| --- | --- |
| Скачать канал | Вставьте ссылку на канал, нажмите **Выкачать канал** и выберите целевое разрешение. Kadruno создаст отдельную папку и пропустит текущие и запланированные трансляции. |
| Добавить ссылки из файла | Нажмите **Импорт TXT**. В файле UTF-8 укажите по одной ссылке на строку. За раз можно добавить до 500 ссылок. |
| Приостановить загрузку | Откройте контекстное меню задачи или нажмите **Остановить все**. Продолжение с места остановки зависит от источника и yt-dlp. |
| Удалить историю | По умолчанию удаляются записи завершённых, отменённых и неудачных загрузок. Для приостановленных задач есть отдельный флажок. |
| Удалить файлы | В диалоге очистки отметьте **Удалить с диска** и проверьте список. Только перечисленные файлы могут попасть в корзину. Файлы без подтверждённого пути останутся на диске. |

Загрузки выполняются по одной. Очередь и история сохраняются локально в SQLite. Переключатель с солнцем и луной меняет тему и запоминает выбор.

## Полезно знать

В разделе **Настройки → Браузер** можно выбрать, где открывать страницы релизов и видео, для которых сайт требует входа. В списке доступны системный браузер и установленные Chrome, Firefox, Edge, Opera, Brave, Яндекс Браузер и Vivaldi. Если выбранный браузер удалён, Kadruno использует системный. Настройка не передаёт авторизацию браузера в yt-dlp.

- **Нет нужной дорожки.** Флажок «Предпочитать русский оригинал» требует, чтобы источник указал русский язык и пометил дорожку как оригинальную. Снимите флажок, чтобы выбрать дорожку вручную.
- **Формат стал недоступен.** Если источник изменил идентификатор потока, проанализируйте ссылку повторно. Размер файла до загрузки может быть приблизительным.
- **Обновления.** При запуске и каждые шесть часов Kadruno проверяет на GitHub версии приложения, yt-dlp и FFmpeg. Уведомление об обновлении инструментов открывает настройки. Загрузка начинается по нажатию кнопки, перед установкой проверяется SHA-256. Для сторонних сборок с неизвестной версией доступно ручное обновление.
- **Переход с MediaFlow.** Закройте старое приложение. Если отдельного профиля Kadruno ещё нет, оно откроет прежнюю очередь и настройки. Сохраните папки установленных инструментов.

## Сборка из исходников

Понадобятся Git, CMake 3.24+, Visual Studio 2022 с компонентом «Разработка классических приложений на C++» и Qt 6.8+ для MSVC 2022 x64. Установите Qt Quick, Quick Controls 2, Widgets, Network, SQL с плагином SQLite, Qt Test и Qt Linguist Tools. Для превью WebP нужен Qt Image Formats.

Откройте **Developer PowerShell for VS 2022** и подставьте свой путь к Qt в переменную `$qt`.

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

Сохраняйте структуру каталога `dist` при переносе приложения. Если сканер QML не находит файлы в пути с кириллицей, используйте короткий путь, например `C:\dev\Kadruno`.

Обычный запуск CTest выполняет пять наборов тестов без скачивания инструментов. Тесты очереди используют временный профиль и перемещают созданные ими тестовые файлы в корзину. Сетевые тесты включаются отдельно через `KADRUNO_NETWORK_TEST=1`; тесты установщика загружают инструменты в отдельный тестовый профиль Qt.

## macOS

[Сборка и упаковка для Mac](docs/MACOS.md)

## Подпись сборки Windows

После установки в папку `dist` и до создания ZIP и SHA-256 издатель может запустить `.\tools\sign-release.ps1 -Thumbprint $thumbprint -TimestampUrl $timestampUrl` в Developer PowerShell с SignTool из Windows SDK. Укажите отпечаток доверенного сертификата подписи кода текущего пользователя и адрес службы меток времени RFC 3161. Скрипт проверяет подпись после подписания. [SmartScreen](https://learn.microsoft.com/windows/apps/package-and-deploy/smartscreen-reputation) может показать предупреждение даже для новой подписанной сборки.

## Лицензия

Код Kadruno распространяется по [лицензии MIT](LICENSE). У [Qt](https://www.qt.io/licensing), [yt-dlp](https://github.com/yt-dlp/yt-dlp#license) и [FFmpeg](https://ffmpeg.org/legal.html) собственные лицензии.

Иконки интерфейса взяты из [Lucide](https://lucide.dev/icons/). [Условия лицензий Lucide и Feather](packaging/licenses/Lucide.txt).
