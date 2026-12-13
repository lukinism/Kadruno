# Конфиденциальность · Privacy policy

## Какие данные использует Kadruno

- **На компьютере.** Kadruno сохраняет настройки в профиле Windows или macOS через QSettings. В локальной базе SQLite хранятся очередь и история, включая ссылки, названия, адреса миниатюр, параметры загрузки, пути и сообщения об ошибках. Импорт TXT читает указанный файл локально. Вставка ссылки читает буфер обмена по вашей команде.
- **Автоматические запросы.** При запуске и затем раз в шесть часов приложение обращается к API GitHub за версиями Kadruno и настроенных инструментов. В запросах видны IP-адрес и версия Kadruno. При отображении миниатюр приложение может запрашивать изображения с серверов источника, включая сохранённые в очереди ссылки.
- **По вашей команде.** При анализе и загрузке yt-dlp обращается к указанным сайтам и их поставщикам контента. При возобновлении очереди запросы могут продолжиться автоматически. Установка инструментов загружает файлы и контрольные суммы с GitHub. Ссылки на релизы и кнопка «Открыть в браузере» используют выбранный браузер или системный по умолчанию. Kadruno передаёт ему ссылку и не читает данные профиля браузера.
- **Удаление.** «Удалить историю» очищает выбранные записи. Удаление файлов с диска запрашивается отдельно. Для полного удаления локальных данных закройте программу и удалите её профиль, сохранённые настройки и нужные файлы. У пользователей MediaFlow может использоваться прежний профиль.
- У Kadruno нет собственного сервера аналитики или учётных записей. Не публикуйте приватные ссылки, пути и содержимое журналов в открытых задачах GitHub.

## How Kadruno handles data

- **Local storage.** Windows and macOS settings are stored through QSettings. A local SQLite database retains the queue and history, including URLs, titles, thumbnail locations, download options, file paths and errors. TXT imports read the selected file locally. Paste reads the clipboard on request.
- **Background requests.** At startup and every six hours Kadruno checks GitHub for app and configured tool updates. GitHub receives the IP address and Kadruno version. Displaying thumbnails can contact media hosts, including those referenced by saved tasks.
- **Downloads.** Analysis and downloads use yt-dlp to contact the sites you select and their content providers. Queued work can resume automatically. Tool installation retrieves binaries and checksums from GitHub. Release links and the Open in browser button use the selected browser or the system default. Kadruno passes the URL to the browser without reading browser profile data.
- **Removal.** Clear history removes selected records. File deletion requires a separate choice. To remove all local data, close the app and remove its profile, settings and desired files. Existing MediaFlow profiles may still be in use.
- Kadruno has no developer-operated analytics service or user accounts. Avoid posting private URLs, local paths or logs in public issues.

## Внешние сервисы · Third parties

[GitHub privacy statement](https://docs.github.com/en/site-policy/privacy-policies/github-general-privacy-statement) · [Google / YouTube privacy policy](https://policies.google.com/privacy) · [yt-dlp](https://github.com/yt-dlp/yt-dlp) · [FFmpeg](https://ffmpeg.org/) · [Qt](https://www.qt.io/privacy-policy)

На остальных сайтах действуют их собственные политики. Другие инструменты и настройки yt-dlp могут влиять на сетевые запросы. Other sites apply their own policies. External tools and yt-dlp configuration can affect network requests.

[Вопросы без персональных данных · General questions](https://github.com/lukinism/Kadruno/issues)
