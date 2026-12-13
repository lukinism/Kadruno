# Как выпускать Kadruno

## Заявка в SignPath Foundation

1. Проверьте [условия фонда](https://signpath.org/terms), включите многофакторную аутентификацию для участников GitHub и SignPath и сверьте роли в [Code signing policy](CODE_SIGNING.md).
2. Откройте [форму фонда](https://signpath.org/apply). Укажите контакты владельца в самой форме. Данные проекта для заявки приведены ниже.
3. После одобрения подключите интеграцию GitHub Actions для этого репозитория. В SignPath настройте проверку происхождения сборки и разрешите только релизный процесс Windows из этого репозитория. Требуйте ручного подтверждения владельцем для каждой подписи.
4. Конфигурация артефакта должна принимать ZIP от actions/upload-artifact с одним файлом Kadruno.exe в корне. Разрешите Authenticode только для этого файла. Ограничьте ProductName значением Kadruno и проверяйте ProductVersion по версии выпуска. Включите метку времени. Не отправляйте сторонние библиотеки на подпись.
5. В GitHub → Settings → Secrets and variables → Actions добавьте секрет `SIGNPATH_API_TOKEN` для учётной записи подачи заявок без права их утверждать. В Variables укажите `SIGNPATH_ORGANIZATION_ID`, `SIGNPATH_PROJECT_SLUG`, `SIGNPATH_POLICY_SLUG` и `SIGNPATH_ARTIFACT_SLUG` из конфигурации SignPath.
6. Ограничьте создание и изменение тегов `v*` ответственными за выпуск. После проверки настроек укажите переменную `SIGNPATH_ENABLED` со значением `true`. Обновите атрибуцию в политике и статус подписи в описании нового релиза. Не помещайте ключи или токены в исходники.

### Данные для анкеты

| Поле | Значение |
| --- | --- |
| Project | Kadruno |
| Description | Open-source Windows desktop application for selecting and downloading video and audio streams using yt-dlp and FFmpeg. |
| Repository | https://github.com/lukinism/Kadruno |
| License | [MIT](../LICENSE) |
| Downloads | https://github.com/lukinism/Kadruno/releases |
| CI | [Windows · GitHub Actions](https://github.com/lukinism/Kadruno/actions/workflows/windows.yml) |
| Policies | [Code signing policy](CODE_SIGNING.md) · [Privacy policy](PRIVACY.md) |

## Следующая версия

1. Обновите русские и английские пункты в `translations/changelog.json`. Kadruno запоминает показ по версии и содержимому списка. При замене ZIP с той же версией новый текст будет показан один раз. Для следующей версии измените номер в CMakeLists.txt, обновите обе версии README и добавьте двуязычное описание в `docs/releases/vX.Y.Z.md`. Укажите фактический статус подписи и ссылку на Code signing policy.
2. Проверьте изменения и дождитесь успешной сборки main. Убедитесь, что для выпуска выбран тот же коммит.
3. Создайте аннотированный тег вида `vX.Y.Z` и отправьте его в origin. GitHub Actions проверит версию, выполнит тесты и подготовит архив. Публикация запускается только при отправке тега. Ручной запуск и сборки веток ничего не публикуют.
4. Если подпись включена, подтвердите запрос в SignPath в течение часа после проверки коммита и сборки. При ошибке процесс остановится. Без включённой интеграции сборки выпускаются без подписи.
5. Сверьте SHA-256 скачанного ZIP с описанием релиза. Для подписанной версии проверьте `Get-AuthenticodeSignature .\Kadruno.exe` после распаковки.

Процесс release.yml ждёт обе сборки macOS и Windows, затем публикует два DMG, ZIP для Windows и SHA256SUMS.txt. Проверьте каждый файл. В корне ZIP находятся `Kadruno.exe` и `qt.conf`. Библиотеки остаются в `bin` рядом с автоматически созданным файлом `bin.manifest`. Перед упаковкой выполняется `Kadruno.exe --check-install` без доступа к профилю пользователя. Проверка загружает интерфейс и открывает базу SQLite в памяти. GitHub автоматически создаёт отдельные ссылки на исходники тега.
