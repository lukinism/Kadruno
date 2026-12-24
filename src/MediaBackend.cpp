#include "Platform.hpp"
#include "Profile.hpp"
#include "MediaBackend.hpp"
#include "ExportPlan.hpp"
#include "FormatSelector.hpp"
#include "ThumbnailSelector.hpp"
#include "ChannelPlan.hpp"
#include <QGuiApplication>
#include <QClipboard>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QCryptographicHash>
#include <QDir>
#include <QDateTime>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QRegularExpression>
#include <QSettings>
#include <QSet>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QUrl>
#include <QUuid>
#include <utility>

namespace {
const QJsonDocument &releaseNotes() {
    static const auto notes=[] {
        QFile file(":/translations/changelog.json");
        if (!file.open(QIODevice::ReadOnly)) return QJsonDocument{};
        return QJsonDocument::fromJson(file.readAll());
    }();
    return notes;
}
QString defaultFolder() { return QStandardPaths::writableLocation(QStandardPaths::DownloadLocation); }
QString stateFolder() {
    const QString path=QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(path);
    return path;
}
bool needsLogin(const QString &message) {
    return message.contains("sign in",Qt::CaseInsensitive)
        || message.contains("login required",Qt::CaseInsensitive)
        || message.contains("requires authentication",Qt::CaseInsensitive)
        || message.contains("log in",Qt::CaseInsensitive);
}
QString loginMessage() {
    return QCoreApplication::translate("UI","Сайт требует входа или подтверждения. Проверьте доступ к ссылке в браузере.");
}
QString taskId(const QVariantMap &t) { return t.value("id").toString(); }
QSet<QString> existingChannelUrls(const QVariantList &tasks,const QString &folder) {
    QSet<QString> urls;
    for (const auto &entry:tasks) {
        const auto task=entry.toMap();
        if (task.value("state")=="Ошибка" || task.value("state")=="Отменено") continue;
        const auto options=task.value("exportOptions").toMap();
        if (options.value("extrasOnly").toBool() || options.value("clip").toBool() ||
            task.value("audioOnly").toBool() || task.value("videoOnly").toBool()) continue;
        if (QDir::cleanPath(task.value("folder").toString()).compare(folder,Qt::CaseInsensitive)==0)
            urls.insert(ChannelPlan::videoKey(task.value("url").toString()));
    }
    return urls;
}

bool historyEntry(const QVariantMap &task,bool includePaused) {
    const QString state=task.value("state").toString();
    return state=="Готово" || state=="Ошибка" || state=="Отменено" ||
           (includePaused && state=="Приостановлено");
}

QString reportedPath(const QString &json) {
    const auto value=QJsonDocument::fromJson(("["+json+"]").toUtf8()).array();
    if (value.size()!=1) return {};
    return QDir::fromNativeSeparators(value.first().toString());
}

// Only direct, regular media files in the original destination are eligible.
QVariantMap fileRecord(const QString &folder,const QString &path) {
    const QFileInfo file(path);
    if (folder.isEmpty() || !file.isAbsolute() || !file.isFile() || file.isSymLink()
        || !file.birthTime().isValid() || file.canonicalFilePath().isEmpty()) return {};
    const auto root=QDir(folder).canonicalPath();
    if (root.isEmpty() || root.startsWith("//") || root!=file.canonicalPath()) return {};
    static const QRegularExpression media(
        R"(\.(mp4|m4v|mkv|mov|avi|webm|flv|ts|m2ts|3gp|mpg|mpeg|ogv|m4a|aac|mp3|wav|ogg|opus|flac|mka|weba|srt|vtt|ass|ttml|jpg|jpeg|png|webp)(\.part)?$)",
        QRegularExpression::CaseInsensitiveOption);
    if (!media.match(file.fileName()).hasMatch()) return {};
    return {{"path",file.canonicalFilePath()},{"size",QString::number(file.size())},
            {"created",QString::number(file.birthTime().toMSecsSinceEpoch())},
            {"modified",QString::number(file.lastModified().toMSecsSinceEpoch())}};
}
}

MediaBackend::MediaBackend(QObject *parent):QObject(parent),m_db(QSqlDatabase::addDatabase("QSQLITE")) {
    QSettings s;
    if (!m_english.load(":/i18n/kadruno_en.qm")) qWarning("English translation missing");
    setLanguage(s.value("language","auto").toString());
    m_browser=s.value("browser","system").toString();
    refreshBrowsers();
    m_darkTheme=s.value("darkTheme",true).toBool();
    m_folder=s.value("downloadFolder",defaultFolder()).toString();
    m_ytDlp=s.value("ytDlpPath").toString();
    m_ffmpeg=s.value("ffmpegPath").toString();
    m_queuePaused=s.value("queuePaused",false).toBool();
    m_db.setDatabaseName(stateFolder()+"/"+Profile::databaseName());
    if (m_db.open()) {
        QSqlQuery q(m_db);
        if (q.exec("CREATE TABLE IF NOT EXISTS tasks (id TEXT PRIMARY KEY, data TEXT NOT NULL)"))
            loadTasks();
        else setError(QCoreApplication::translate("UI","Не удалось создать таблицу задач. ")+q.lastError().text());
    } else setError(QCoreApplication::translate("UI","Не удалось открыть базу истории: ")+m_db.lastError().text());

    m_analysisTimeout.setSingleShot(true);
    m_analysisTimeout.setInterval(120000);
    connect(&m_analysisTimeout,&QTimer::timeout,this,[this]{
        setError(QCoreApplication::translate("UI","Анализ занимает слишком много времени.")); m_analysis.kill();
    });
    connect(&m_analysis,&QProcess::readyReadStandardOutput,this,[this]{
        m_analysisOutput+=m_analysis.readAllStandardOutput();
        if (m_analysisOutput.size()>32*1024*1024) {setError(QCoreApplication::translate("UI","Ответ слишком большой."));m_analysis.kill();}
    });
    connect(&m_analysis,&QProcess::finished,this,[this](int code,QProcess::ExitStatus status){
        m_analysisTimeout.stop(); m_analyzing=false; emit analyzingChanged();
        if (m_analysis.program()!=resolvedYtDlpPath()) {
            setError(QCoreApplication::translate("UI","Выбран другой yt-dlp. Повторите анализ ссылки."));
            return;
        }
        if (status!=QProcess::NormalExit || code!=0) {
            const auto details=QString::fromUtf8(m_analysis.readAllStandardError());
            if (m_error.isEmpty()) {
                if (needsLogin(details)) setError(loginMessage(),m_analysis.arguments().last());
                else setError(QCoreApplication::translate("UI","Не удалось получить данные видео: ")+details.right(500));
            }
            return;
        }
        QJsonParseError parseError;
        const auto doc=QJsonDocument::fromJson(m_analysisOutput,&parseError);
        if (!doc.isObject()) {setError(QCoreApplication::translate("UI","Некорректный ответ yt-dlp: ")+parseError.errorString());return;}
        m_info=doc.object();
        m_videos=FormatSelector::videos(m_info);
        m_audios=FormatSelector::audios(m_info);
        const auto live=m_info.value("live_status").toString();
        const bool recording=!m_info.value("is_live").toBool() && live!="is_live" && live!="is_upcoming";
        const double seconds=m_info.value("duration").toDouble();
        const int duration=seconds>0 && seconds<=9999999 ? int(seconds) : 0;
        m_video={{"sourceUrl",m_analysis.arguments().last()},{"title",m_info.value("title").toString()},
            {"uploader",m_info.value("uploader").toString()},
            {"duration",FormatSelector::describeDuration(duration)},
            {"clipLimit",recording?duration:0},{"subtitles",ExportPlan::tracks(m_info)},
            {"extractor",m_info.value("extractor_key").toString()},
            {"thumbnail",ThumbnailSelector::best(m_info)},
            {"url",m_info.value("webpage_url").toString().isEmpty()?m_analysis.arguments().last():m_info.value("webpage_url").toString()}};
        if (m_videos.isEmpty() && m_audios.isEmpty()) setError(QCoreApplication::translate("UI","Доступных видеоформатов не найдено."));
        emit videoChanged();
    });
    connect(&m_analysis,&QProcess::errorOccurred,this,[this](QProcess::ProcessError e){
        if (e==QProcess::FailedToStart) {
            m_analysisTimeout.stop();m_analyzing=false;emit analyzingChanged();
            setError(QCoreApplication::translate("UI","Не удалось запустить yt-dlp: ")+m_analysis.errorString());
        }
    });

    m_channelTimeout.setSingleShot(true);
    m_channelTimeout.setInterval(15*60*1000);
    connect(&m_channelTimeout,&QTimer::timeout,this,[this]{
        m_channelError=QCoreApplication::translate("UI","Нет ответа от yt-dlp в течение 15 минут.");
        m_channel.kill();
    });
    connect(&m_channel,&QProcess::readyReadStandardOutput,this,&MediaBackend::readChannelOutput);
    connect(&m_channel,&QProcess::readyReadStandardError,this,[this]{
        if (m_detailCount) m_channelTimeout.start();
        m_channelError+=QString::fromUtf8(m_channel.readAllStandardError());
        if (m_channelError.size()>2000) m_channelError=m_channelError.right(2000);
    });
    connect(&m_channel,&QProcess::finished,this,[this](int code,QProcess::ExitStatus status){
        readChannelOutput();
        m_channelError+=QString::fromUtf8(m_channel.readAllStandardError());
        m_channelTimeout.stop();
        if (m_channelCancelled) {finishChannelScan(QCoreApplication::translate("UI","Получение списка отменено."));return;}
        // A batch with unavailable videos exits with 1. Keep usable entries.
        const bool partial=m_detailCount && code==1 && (!m_filter.needsDate() ||
            m_pendingDetails.size()<m_detailCount || m_channelPlan.videos.size()>m_detailCount);
        if (status!=QProcess::NormalExit || (code!=0 && !partial)) {
            finishChannelScan(needsLogin(m_channelError) ? loginMessage() : QCoreApplication::translate("UI","Не удалось получить список видео: ")+m_channelError.trimmed().right(500));
            return;
        }
        if (m_detailCount) {showChannelPreview();return;}
        const auto doc=QJsonDocument::fromJson(m_channelOutput);
        m_channelOutput.clear();
        if (!doc.isObject()) {finishChannelScan(QCoreApplication::translate("UI","yt-dlp вернул некорректный список видео."));return;}
        const auto path=QUrl(m_channel.arguments().last()).path();
        m_channelPlan=ChannelPlan::build(doc.object(),path=="/playlist" || path.startsWith("/playlist/"));
        if (!m_channelPlan.error.isEmpty()) {finishChannelScan(m_channelPlan.error);return;}
        m_channelFolder=QDir::cleanPath(QDir(m_channelFolder).filePath(m_channelPlan.folderName));
        checkChannelDetails();
    });
    connect(&m_channel,&QProcess::errorOccurred,this,[this](QProcess::ProcessError e){
        if (e==QProcess::FailedToStart)
            finishChannelScan(QCoreApplication::translate("UI","Не удалось запустить yt-dlp: ")+m_channel.errorString());
    });

    m_downloadTimeout.setSingleShot(true);
    m_downloadTimeout.setInterval(180000);
    connect(&m_downloadTimeout,&QTimer::timeout,this,[this]{
        m_downloadError=QCoreApplication::translate("UI","Превышено время ожидания yt-dlp или FFmpeg.");m_download.kill();
    });
    connect(&m_download,&QProcess::readyReadStandardOutput,this,[this]{
        m_downloadTimeout.start();
        m_progressBuffer+=m_download.readAllStandardOutput();
        if (m_progressBuffer.size()>65536) m_progressBuffer=m_progressBuffer.right(32768);
        while (true) {
            const int end=m_progressBuffer.indexOf('\n');
            if (end<0) break;
            const QString line=QString::fromUtf8(m_progressBuffer.left(end)).trimmed();
            m_progressBuffer.remove(0,end+1);
            if (m_clipDurationUs && !line.startsWith("KD_")) {
                if (m_active>=0 && !m_ignoreDownloadResult) readClipProgress(line);
                continue;
            }
            if (m_active>=0 && (line.startsWith("KD_SUB:") || line.startsWith("KD_COVER:"))) {
                const bool subtitle=line.startsWith("KD_SUB:");
                const auto paths=QJsonDocument::fromJson(line.mid(subtitle?7:9).toUtf8()).array();
                const auto task=m_tasks.at(m_active).toMap();
                const auto opts=task.value("exportOptions").toMap();
                const auto requested=opts.value(subtitle?"subFormat":"cover").toString();
                const auto root=QDir(task.value("folder").toString()).canonicalPath();
                for (const auto &entry:paths) {
                    const QFileInfo file(entry.toString());
                    if (requested.isEmpty() || root.isEmpty() || !file.isAbsolute() || file.isSymLink() ||
                        file.canonicalPath()!=root || !file.isFile() || file.size()<=0) continue;
                    if (requested!="original" && file.suffix().toLower()!=requested) continue;
                    if (subtitle) m_subtitleSaved=true;
                    else m_coverSaved=true;
                    if (!m_reportedPaths.contains(file.absoluteFilePath())) m_reportedPaths.append(file.absoluteFilePath());
                }
                continue;
            }
            if (m_active>=0 && !m_ignoreDownloadResult && line.startsWith("KD_PROCESS:")) {
                // Long encodes may produce no progress messages until FFmpeg exits.
                m_downloadTimeout.start(2*60*60*1000);
                updateTask(m_active,{{"processing",true},{"speed",""},{"eta",""}});
                continue;
            }
            if (m_active>=0 && line.startsWith("KD_FILE:")) {
                const auto path=reportedPath(line.mid(8));
                if (!path.isEmpty() && !m_reportedPaths.contains(path)) m_reportedPaths.append(path);
                continue;
            }
            if (m_active>=0 && !m_ignoreDownloadResult && line.startsWith("KD_SELECTED:")) {
                const auto selected=line.mid(12).split('|');
                if (selected.size()>=3) {
                    QVariantMap changes;
                    bool heightOk=false;
                    const int height=selected.at(0).section('x',-1).toInt(&heightOk);
                    if (heightOk && height>0) changes.insert("quality",QString::number(height)+"p");
                    if (!selected.at(1).isEmpty()) changes.insert("ext",selected.at(1).toUpper());
                    bool fpsOk=false;
                    const double fps=selected.at(2).toDouble(&fpsOk);
                    if (fpsOk && fps>0) changes.insert("fps",qRound(fps));
                    if (!changes.isEmpty()) updateTask(m_active,changes);
                }
                continue;
            }
            if (m_active<0 || !line.startsWith("KD_PROGRESS:")) continue;
            const auto parts=line.mid(12).split('|');
            if (parts.size()==5) {
                for (int i=3;i<5;++i) {
                    const auto path=reportedPath(parts.at(i));
                    if (!path.isEmpty() && !m_reportedPaths.contains(path)) m_reportedPaths.append(path);
                }
            }
            // A subtitle may reach 100% before the first frame of the clip.
            if (m_clipDurationUs || m_ignoreDownloadResult || parts.size()<3) continue;
            QString percent=parts.at(0); percent.remove('%'); percent=percent.trimmed();
            bool ok=false; const double value=percent.toDouble(&ok);
            QVariantMap changes{{"speed",parts.at(1).trimmed()},{"eta",parts.at(2).trimmed()}};
            if (ok) changes.insert("progress",qBound(0.0,value,100.0));
            updateTask(m_active,changes);
        }
    });
    connect(&m_download,&QProcess::readyReadStandardError,this,[this]{
        m_downloadTimeout.start();
        m_downloadError+=QString::fromUtf8(m_download.readAllStandardError());
        if (m_downloadError.size()>8192) m_downloadError=m_downloadError.right(8192);
    });
    connect(&m_download,&QProcess::finished,this,[this](int code,QProcess::ExitStatus status){
        m_downloadTimeout.stop();
        rememberFiles();
        m_downloadError+=QString::fromUtf8(m_download.readAllStandardError());
        if (needsLogin(m_downloadError)) m_downloadError=loginMessage();
        if (m_active>=0 && m_active<m_tasks.size() && !m_ignoreDownloadResult) {
            const bool cancelled=m_tasks.at(m_active).toMap().value("state")=="Отменено";
            const auto opts=m_tasks.at(m_active).toMap().value("exportOptions").toMap();
            bool success=status==QProcess::NormalExit && code==0;
            if (success) {
                QStringList missing;
                if (!opts.value("subtitle").toString().isEmpty() && !m_subtitleSaved)
                    missing << QCoreApplication::translate("UI","Не удалось сохранить субтитры.");
                if (!opts.value("cover").toString().isEmpty() && !m_coverSaved)
                    missing << QCoreApplication::translate("UI","Не удалось сохранить обложку.");
                success=missing.isEmpty();
                if (!success) m_downloadError=missing.join(" ");
            }
            if (!cancelled) updateTask(m_active,{{"state",success?"Готово":"Ошибка"},
                {"progress",success?100.0:m_tasks.at(m_active).toMap().value("progress")},
                {"error",success?QString():m_downloadError.right(500)}});
        }
        m_active=-1;m_ignoreDownloadResult=false;startNext();
    });
    connect(&m_download,&QProcess::errorOccurred,this,[this](QProcess::ProcessError e){
        if (e==QProcess::FailedToStart) {
            m_downloadTimeout.stop();
            if (m_active>=0) updateTask(m_active,{{"state","Ошибка"},{"error",QCoreApplication::translate("UI","Не удалось запустить yt-dlp: ")+m_download.errorString()}});
            m_active=-1;
            QTimer::singleShot(0,this,[this]{startNext();});
        }
    });
    startNext();
}

void MediaBackend::readClipProgress(const QString &line) {
    bool ok=false;
    if (line.startsWith("total_size=")) {
        const auto bytes=line.mid(11).toLongLong(&ok);
        if (ok && bytes>m_clipBytes) m_clipBytes=bytes;
        return;
    }
    if (!line.startsWith("out_time_us=")) return;
    const auto elapsed=line.mid(12).toLongLong(&ok);
    if (!ok || elapsed<=0) return;
    // FFmpeg timestamps start at zero for the selected range. Only a successful
    // process exit may finish the task, even if the last packet overshoots.
    const auto position=qMin(elapsed,m_clipDurationUs);
    const double percent=qMin(99.0,100.0*position/m_clipDurationUs);
    const auto task=m_tasks.at(m_active).toMap();
    if (task.value("processing").toBool() || percent<task.value("progress").toDouble()) return;
    updateTask(m_active,{{"progress",percent},{"clipBytes",m_clipBytes},
        {"clipElapsed",FormatSelector::describeDuration(int(position/1000000))}});
}

QVariantList MediaBackend::changelog() const {
    return releaseNotes().array().toVariantList();
}

QString MediaBackend::changelogKey() {
    // Repackaging under the same version can introduce another set of changes.
    const auto id=QCryptographicHash::hash(releaseNotes().toJson(QJsonDocument::Compact),
                                          QCryptographicHash::Sha256).toHex();
    return "changelog/"+QCoreApplication::applicationVersion()+"/"+QString::fromLatin1(id);
}

bool MediaBackend::firstToolCheck() {
    QSettings settings;
    if (settings.value("initialToolCheck",false).toBool()) return false;
    settings.setValue("initialToolCheck",true);
    return true;
}

bool MediaBackend::changelogPending() const {
    return !releaseNotes().array().isEmpty() && !QSettings().value(changelogKey(),false).toBool();
}

void MediaBackend::markChangelogShown() {
    QSettings().setValue(changelogKey(),true);
}

void MediaBackend::setLanguage(const QString &language) {
    const QString choice=(language=="en" || language=="ru") ? language : QStringLiteral("auto");
    if (choice==m_language) return;
    const QString resolved=choice=="auto"
        ? (FormatSelector::systemLanguage().startsWith("ru",Qt::CaseInsensitive) ? "ru" : "en")
        : choice;
    m_language=choice;
    if (resolved!=m_uiLanguage) {
        m_uiLanguage=resolved;
        if (resolved=="en") QCoreApplication::installTranslator(&m_english);
        else QCoreApplication::removeTranslator(&m_english);
    }
    QSettings().setValue("language",choice);
    emit languageChanged();
}

MediaBackend::~MediaBackend() {
    QCoreApplication::removeTranslator(&m_english);
    // waitForFinished can synchronously emit finished and advance the queue.
    for (auto *process : {&m_analysis,&m_channel,&m_download})
        process->disconnect(this);
    if (m_active>=0 && !m_ignoreDownloadResult)
        updateTask(m_active,{{"state","В очереди"},{"speed",""},{"eta",""}});
    for (auto *process : {&m_analysis,&m_channel,&m_download}) {
        if (process->state()==QProcess::NotRunning) continue;
        process->kill();
        process->waitForFinished(3000);
    }
    const auto connection=m_db.connectionName();
    m_db.close();
    m_db=QSqlDatabase();
    QSqlDatabase::removeDatabase(connection);
}

void MediaBackend::setError(const QString &message,const QString &browserUrl) {
    m_error=message;
    m_browserUrl=browserUrl;
    emit errorChanged();
}
void MediaBackend::refreshBrowsers() {
#ifdef Q_OS_MACOS
    QMap<QString,QString> found;
    const QMap<QString,QString> applications{
        {"chrome","Google Chrome.app/Contents/MacOS/Google Chrome"},
        {"firefox","Firefox.app/Contents/MacOS/firefox"},
        {"edge","Microsoft Edge.app/Contents/MacOS/Microsoft Edge"},
        {"opera","Opera.app/Contents/MacOS/Opera"},
        {"brave","Brave Browser.app/Contents/MacOS/Brave Browser"},
        {"yandex","Yandex.app/Contents/MacOS/Yandex"},
        {"vivaldi","Vivaldi.app/Contents/MacOS/Vivaldi"}};
    for (auto it=applications.cbegin();it!=applications.cend();++it) {
        for (const auto &root : QStringList{QDir::homePath()+"/Applications","/Applications"}) {
            const auto path=QDir(root).filePath(it.value());
            if (Platform::runnable(path)) {found.insert(it.key(),path);break;}
        }
    }
#else
    struct Browser {
        QString id;
        QString relativePath;
    };
    static const Browser supported[]={
        {"chrome","Google/Chrome/Application/chrome.exe"},
        {"firefox","Mozilla Firefox/firefox.exe"},
        {"edge","Microsoft/Edge/Application/msedge.exe"},
        {"opera","Opera/opera.exe"},
        {"opera","Programs/Opera/opera.exe"},
        {"opera","Opera/launcher.exe"},
        {"opera","Programs/Opera/launcher.exe"},
        {"brave","BraveSoftware/Brave-Browser/Application/brave.exe"},
        {"yandex","Yandex/YandexBrowser/Application/browser.exe"},
        {"vivaldi","Vivaldi/Application/vivaldi.exe"}
    };
    QStringList registered;
#ifdef Q_OS_WIN
    for (const auto hive : {"HKEY_CURRENT_USER","HKEY_LOCAL_MACHINE"}) {
        QSettings registry(QString::fromLatin1(hive)+"\\Software",QSettings::NativeFormat);
        registry.beginGroup("Clients/StartMenuInternet");
        for (const auto &client : registry.childGroups()) {
            const QString command=registry.value(client+"/shell/open/command/.").toString();
            // Only consider the executable, never the registered command-line arguments.
            registered << QProcess::splitCommand(command).value(0);
        }
        registry.endGroup();
        for (const auto &browser : supported) {
            const auto key="Microsoft/Windows/CurrentVersion/App Paths/"+QFileInfo(browser.relativePath).fileName()+"/.";
            registered << registry.value(key).toString().remove('"');
        }
    }
#endif
    QMap<QString,QString> found;
    for (const auto &browser : supported) {
        if (found.contains(browser.id)) continue;
        QStringList paths=registered;
        for (const auto key : {"ProgramFiles","ProgramFiles(x86)","LOCALAPPDATA"}) {
            const auto base=qEnvironmentVariable(key);
            if (!base.isEmpty()) paths << QDir(base).filePath(browser.relativePath);
        }
        const auto exe=QFileInfo(browser.relativePath).fileName();
        for (const auto &path : paths) {
            if (path.isEmpty()) continue;
            const QFileInfo file(QDir::fromNativeSeparators(path));
            if (!file.isAbsolute() || file.fileName().compare(exe,Qt::CaseInsensitive)!=0) continue;
            if (browser.id=="yandex" && !file.filePath().contains("Yandex",Qt::CaseInsensitive)) continue;
            if (exe=="launcher.exe" && !file.dir().dirName().startsWith("Opera",Qt::CaseInsensitive)) continue;
            if (!file.isFile()) continue;
            found.insert(browser.id,file.absoluteFilePath());
            break;
        }
    }
#endif
    if (m_browsers!=found) {
        m_browsers=found;
        emit browsersChanged();
    }
    if (!m_browsers.contains(m_browser)) setBrowser("system");
}

void MediaBackend::setBrowser(const QString &id) {
    const auto selected=m_browsers.contains(id) ? id : QStringLiteral("system");
    if (selected==m_browser) return;
    m_browser=selected;
    QSettings().setValue("browser",selected);
    emit browserChanged();
}

bool MediaBackend::openInBrowser(const QString &url) {
    if (!validUrl(url)) return false;
    const QUrl target(url);
    if (m_browser!="system") {
        const auto path=m_browsers.value(m_browser);
        if (!QFileInfo(path).isFile()) setBrowser("system");
        else if (QProcess::startDetached(path,{target.toString(QUrl::FullyEncoded)})) return true;
    }
    return QDesktopServices::openUrl(target);
}
void MediaBackend::setChannelStatus(const QString &message) {m_channelStatus=message;emit channelChanged();}
bool MediaBackend::validUrl(const QString &url) const {
    const QUrl u(url);
    return u.isValid() && (u.scheme()=="http" || u.scheme()=="https") && !u.host().isEmpty() && !u.userInfo().length();
}
QString MediaBackend::executable(const QString &configured,const QString &name) const {
    if (!configured.isEmpty() && Platform::runnable(configured)) return configured;
    QStringList directories;
    for (const auto subdir : {"/tools/", "/bin/tools/", "/../Resources/tools/"})
        directories << QCoreApplication::applicationDirPath()+subdir;
    for (const auto &dir : directories) {
        const auto local=QDir(dir).filePath(name);
        if (Platform::runnable(local)) return local;
    }
    const auto system=QStandardPaths::findExecutable(name);
    if (!system.isEmpty()) return system;
    return QStandardPaths::findExecutable(name,Platform::toolDirectories());
}
QString MediaBackend::resolvedYtDlpPath() const {
    if (!m_ytDlp.isEmpty())
        return Platform::runnable(m_ytDlp) ? QFileInfo(m_ytDlp).absoluteFilePath() : QString();
    const auto normal=executable({},Platform::executableName("yt-dlp"));
#ifdef Q_OS_WIN
    return normal.isEmpty() ? executable({},"yt-dlp_x86.exe") : normal;
#else
    return normal;
#endif
}
QStringList MediaBackend::ytRuntimeArguments() const {
    // yt-dlp needs an external JS runtime for YouTube. Pass an absolute path:
    // Finder's PATH does not normally contain Homebrew or ~/.deno/bin.
    for (const auto runtime : {"deno","node"}) {
        const auto name=Platform::executableName(runtime);
        QString path=executable({},name);
        if (path.isEmpty()) {
            for (const auto &directory : QStringList{
                     QFileInfo(resolvedYtDlpPath()).absolutePath(),QDir::homePath()+"/.deno/bin"}) {
                const auto candidate=QDir(directory).filePath(name);
                if (Platform::runnable(candidate)) {path=candidate;break;}
            }
        }
        if (!path.isEmpty()) return {"--js-runtimes",QString::fromLatin1(runtime)+":"+path};
    }
    return {};
}
QString MediaBackend::resolvedFFmpegPath() const {
    const auto path=executable(m_ffmpeg,Platform::executableName("ffmpeg"));
    return !path.isEmpty() && Platform::runnable(QFileInfo(path).absolutePath()+"/"+
        Platform::executableName("ffprobe")) ? path : QString();
}
QString MediaBackend::useExistingFFmpeg() {
    const auto name=Platform::executableName("ffmpeg");
    QStringList candidates{m_ffmpeg};
    for (const auto subdir : {"/tools/", "/bin/tools/", "/../Resources/tools/"})
        candidates << QCoreApplication::applicationDirPath()+subdir+name;
    candidates << QStandardPaths::findExecutable(name);
    for (const auto &directory : Platform::toolDirectories())
        candidates << QDir(directory).filePath(name);
#ifdef Q_OS_WIN
    candidates << "C:/ffmpeg/bin/ffmpeg.exe" << "C:/Program Files/ffmpeg/bin/ffmpeg.exe";
#endif
    for (const auto &candidate : candidates) {
        if (!Platform::runnable(candidate)) continue;
        if (!Platform::runnable(QFileInfo(candidate).absolutePath()+"/"+Platform::executableName("ffprobe"))) continue;
        setFfmpegPath(QFileInfo(candidate).absoluteFilePath());
        return m_ffmpeg;
    }
    setError(QCoreApplication::translate("UI","Установленный FFmpeg и ffprobe не найдены."));
    return {};
}
void MediaBackend::analyze(const QString &url) {
    if (m_analyzing) return;
    const QString trimmed=url.trimmed();
    if (!validUrl(trimmed)) {setError(QCoreApplication::translate("UI","Введите корректную ссылку http или https."));return;}
    const QString tool=resolvedYtDlpPath();
    if (tool.isEmpty()) {setError(QCoreApplication::translate("UI","yt-dlp не найден. Укажите путь в настройках."));return;}
    m_info={};m_video={};m_videos={};m_audios={};emit videoChanged();setError({});
    m_analysisOutput.clear();m_analyzing=true;emit analyzingChanged();
    m_analysis.setProgram(tool);
    m_analysis.setArguments(ytRuntimeArguments()+QStringList{
        "--dump-single-json","--no-download","--no-playlist",trimmed});
    m_analysis.start();m_analysisTimeout.start();
}

void MediaBackend::scanChannel(const QString &url,int targetHeight,const QString &fromDate,
                               const QString &toDate,const QStringList &kinds,bool estimateSize) {
    if (m_channelScanning || m_channel.state()!=QProcess::NotRunning) return;
    m_preview.load();
    const QString channelUrl=ChannelPlan::normalizedUrl(url);
    if (channelUrl.isEmpty()) {setChannelStatus(QCoreApplication::translate("UI","Введите ссылку на канал или плейлист."));return;}
    static const QSet<int> heights{0,360,480,720,1080,1440,2160};
    if (!heights.contains(targetHeight)) {setChannelStatus(QCoreApplication::translate("UI","Выберите качество из списка."));return;}
    m_filter={QDate::fromString(fromDate.trimmed(),"dd.MM.yyyy"),
              QDate::fromString(toDate.trimmed(),"dd.MM.yyyy"),kinds,estimateSize};
    if (!kinds.contains("video") && !kinds.contains("short") && !kinds.contains("stream")) {
        setChannelStatus(QCoreApplication::translate("UI","Выберите хотя бы один тип видео."));return;
    }
    if ((!fromDate.trimmed().isEmpty() && !m_filter.from.isValid()) ||
        (!toDate.trimmed().isEmpty() && !m_filter.to.isValid())) {
        setChannelStatus(QCoreApplication::translate("UI","Введите дату в формате ДД.ММ.ГГГГ."));return;
    }
    if (m_filter.from>QDate::currentDate() || m_filter.to>QDate::currentDate()) {
        setChannelStatus(QCoreApplication::translate("UI","Дата не может быть позже сегодняшней."));return;
    }
    if (m_filter.to.isValid() && m_filter.from>m_filter.to) {
        setChannelStatus(QCoreApplication::translate("UI","Начальная дата позже конечной."));return;
    }
    if (!QFileInfo(m_folder).isDir() || !QFileInfo(m_folder).isWritable()) {
        setChannelStatus(QCoreApplication::translate("UI","Папка сохранения недоступна для записи."));return;
    }
    const QString tool=resolvedYtDlpPath();
    if (tool.isEmpty()) {setChannelStatus(QCoreApplication::translate("UI","yt-dlp не найден. Укажите путь в настройках."));return;}
    m_channelFolder=m_folder;
    m_channelTargetHeight=targetHeight;
    m_channelCancelled=false;
    m_channelOutput.clear();m_channelError.clear();
    m_channelScanning=true;setChannelStatus(QCoreApplication::translate("UI","Получаем список видео…"));
    m_channel.setProgram(tool);
    m_channel.setArguments(ytRuntimeArguments()+QStringList{"--ignore-config","--flat-playlist","--dump-single-json",
                            "--no-download","--yes-playlist",channelUrl});
    m_channelTimeout.start();
    m_channel.start();
}

void MediaBackend::finishChannelScan(QString message) {
    m_channelTimeout.stop();
    m_channelOutput.clear();
    m_channelPlan={};
    m_pendingDetails.clear();
    m_detailCount=0;
    m_channelScanning=false;
    setChannelStatus(message);
}

QStringList MediaBackend::channelFormatArguments(int height) const {
    const auto ffmpeg=executable(m_ffmpeg,Platform::executableName("ffmpeg"));
    QStringList args{"--format",ffmpeg.isEmpty()?"b":"bv+ba/b","--format-sort",ChannelPlan::sortForHeight(height)};
    if (!ffmpeg.isEmpty()) args << "--ffmpeg-location" << QFileInfo(ffmpeg).absolutePath();
    return args;
}

void MediaBackend::checkChannelDetails() {
    // Discard known mismatches and duplicates before requesting individual metadata.
    m_channelPlan.filter(m_filter,false);
    const auto existing=existingChannelUrls(m_tasks,m_channelFolder);
    m_channelPlan.skipped+=m_channelPlan.videos.removeIf([&](const QVariant &entry) {
        return existing.contains(ChannelPlan::videoKey(entry.toMap().value("url").toString()));
    });
    if (!m_filter.needsDate() && !m_filter.estimateSize) {showChannelPreview();return;}
    QByteArray input;
    for (int i=0;i<m_channelPlan.videos.size();++i) {
        const auto item=m_channelPlan.videos.at(i).toMap();
        if (!m_filter.estimateSize && item.contains("published")) continue;
        const auto url=item.value("url").toString();
        m_pendingDetails.insert(ChannelPlan::videoKey(url),i);
        input+=QUrl(url).toEncoded()+'\n';
    }
    m_detailCount=m_pendingDetails.size();
    if (!m_detailCount) {showChannelPreview();return;}
    m_channelError.clear();
    auto args=ytRuntimeArguments();
    if (m_filter.estimateSize) args << channelFormatArguments(m_channelTargetHeight);
    m_channel.setArguments(args+QStringList{"--ignore-config","--simulate","--no-playlist","--ignore-errors",
        "--print","%(.{original_url,webpage_url,upload_date,release_date,timestamp,release_timestamp,live_status,availability,duration,filesize,filesize_approx,tbr})j",
        "--batch-file","-"});
    setChannelStatus(QCoreApplication::translate("UI","Проверяем видео… %1 из %2").arg(0).arg(m_detailCount));
    m_channelTimeout.start();
    m_channel.start();
    m_channel.write(input);
    m_channel.closeWriteChannel();
}

void MediaBackend::readChannelOutput() {
    m_channelOutput+=m_channel.readAllStandardOutput();
    if (m_channelOutput.size()>128*1024*1024) {
        m_channelError=QCoreApplication::translate("UI","Список видео слишком велик для обработки.");
        m_channel.kill();
        return;
    }
    if (!m_detailCount) return;
    m_channelTimeout.start();
    const auto previous=m_pendingDetails.size();
    while (!m_channelOutput.isEmpty()) {
        auto end=m_channelOutput.indexOf('\n');
        if (end<0 && m_channel.state()!=QProcess::NotRunning) break;
        if (end<0) end=m_channelOutput.size();
        const auto video=QJsonDocument::fromJson(m_channelOutput.left(end)).object();
        m_channelOutput.remove(0,end+1);
        auto url=video.value("original_url").toString();
        if (url.isEmpty()) url=video.value("webpage_url").toString();
        // A failed probe can leave a gap in the output. Never match by position.
        const auto it=m_pendingDetails.find(ChannelPlan::videoKey(url));
        if (it==m_pendingDetails.end()) continue;
        auto &entry=m_channelPlan.videos[it.value()];
        auto item=entry.toMap();
        ChannelPlan::applyDetails(item,video,m_filter.estimateSize);
        entry=item;
        m_pendingDetails.erase(it);
    }
    if (previous!=m_pendingDetails.size())
        setChannelStatus(QCoreApplication::translate("UI","Проверяем видео… %1 из %2")
            .arg(m_detailCount-m_pendingDetails.size()).arg(m_detailCount));
}

void MediaBackend::showChannelPreview() {
    auto &plan=m_channelPlan;
    plan.filter(m_filter,true);
    QStringList status;
    if (plan.videos.isEmpty()) status << QCoreApplication::translate("UI","Нет новых видео по выбранным условиям.");
    if (plan.skipped) status << QCoreApplication::translate("UI","Пропущено %1").arg(plan.skipped);
    if (plan.undated) status << QCoreApplication::translate("UI","Без даты %1").arg(plan.undated);
    if (!plan.videos.isEmpty()) m_preview.load(std::move(plan),m_channelFolder);
    finishChannelScan(status.join(" · "));
}

void MediaBackend::enqueueChannel() {
    if (m_channelScanning || !m_preview.selectedCount()) return;
    const auto &plan=m_preview.plan();
    const auto folder=m_preview.folder();
    if (!QDir().mkpath(folder) || !QFileInfo(folder).isWritable()) {
        setChannelStatus(QCoreApplication::translate("UI","Не удалось создать папку: ")+folder);return;
    }
    // The queue can change while dates are being checked.
    const auto existing=existingChannelUrls(m_tasks,folder);
    QVariantList pending;
    int duplicates=0;
    for (int i=0;i<plan.videos.size();++i) {
        if (!m_preview.chosen(i)) continue;
        QVariantMap t=plan.videos.at(i).toMap();
        if (existing.contains(ChannelPlan::videoKey(t.value("url").toString()))) {++duplicates;continue;}
        t.insert("id",QUuid::createUuid().toString(QUuid::WithoutBraces));
        t.insert("folder",folder);
        t.insert("channel",plan.channelName);
        t.insert("channelId",plan.channelId);
        t.insert("targetHeight",m_channelTargetHeight);
        t.insert("quality",m_channelTargetHeight>0?QStringLiteral("≈%1p").arg(m_channelTargetHeight):QStringLiteral("Максимум"));
        t.insert("videoId",QString());t.insert("audioId",QString());
        t.insert("state",QStringLiteral("В очереди"));t.insert("progress",0.0);
        t.insert("speed",QString());t.insert("eta",QString());t.insert("error",QString());
        pending.append(t);
    }
    const int added=pending.size();
    if (!appendTasks(pending)) {setChannelStatus(m_error);return;}
    const auto message=QCoreApplication::translate("UI","%1: добавлено %2 видео в %3%4")
        .arg(plan.channelName).arg(added).arg(folder)
        .arg(duplicates ? QCoreApplication::translate("UI"," · пропущено %1").arg(duplicates) : QString());
    m_preview.load();
    setChannelStatus(message);
}

void MediaBackend::cancelChannel() {
    if (!m_channelScanning) {
        m_preview.load();
        setChannelStatus({});
        return;
    }
    m_channelCancelled=true;
    m_channel.kill();
}

void MediaBackend::setDarkTheme(bool dark) {
    if (m_darkTheme==dark) return;
    m_darkTheme=dark;
    QSettings().setValue("darkTheme",dark);
    emit darkThemeChanged();
}

void MediaBackend::setDownloadFolder(const QString &folder) {
    const QFileInfo info(folder);
    if (!info.isDir() || !info.isWritable()) {setError(QCoreApplication::translate("UI","Папка недоступна для записи."));return;}
    m_folder=info.absoluteFilePath();QSettings().setValue("downloadFolder",m_folder);emit settingsChanged();
}
QString MediaBackend::downloadedX86Path() const {
#ifndef Q_OS_WIN
    return {};
#else
    const auto downloads=QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if (downloads.isEmpty()) return {};
    const QFileInfo file(QDir(downloads),"yt-dlp_x86.exe");
    return file.isFile() ? file.absoluteFilePath() : QString();
#endif
}
void MediaBackend::chooseYtDlp() {
    const auto file=QFileDialog::getOpenFileName(nullptr,QCoreApplication::translate("UI","Выбрать yt-dlp"),
        resolvedYtDlpPath(),
#ifdef Q_OS_WIN
        QStringLiteral("yt-dlp (yt-dlp.exe yt-dlp_x86.exe)")
#else
        QStringLiteral("yt-dlp (yt-dlp yt-dlp_macos);;All files (*)")
#endif
    );
    if (!file.isEmpty()) setYtDlpPath(file);
}
void MediaBackend::setYtDlpPath(const QString &path) {
    auto selected=path.trimmed();
    if (selected.size()>1 && selected.front()=='"' && selected.back()=='"')
        selected=selected.mid(1,selected.size()-2);
    selected=QDir::fromNativeSeparators(selected);
    if (selected==m_ytDlp) return;
    m_ytDlp=selected;
    QSettings().setValue("ytDlpPath",selected);
    emit settingsChanged();
    if (!m_video.isEmpty()) {
        m_info={};m_video={};m_videos={};m_audios={};
        emit videoChanged();
    }
    startNext();
}
void MediaBackend::setFfmpegPath(const QString &path) {m_ffmpeg=path;QSettings().setValue("ffmpegPath",path);emit settingsChanged();}
QString MediaBackend::chooseFolder() {
    const QString folder=QFileDialog::getExistingDirectory(nullptr,QCoreApplication::translate("UI","Папка загрузок"),m_folder);
    if (!folder.isEmpty()) setDownloadFolder(folder);
    return m_folder;
}
QString MediaBackend::pasteUrl() const {return QGuiApplication::clipboard()->text().trimmed();}
QString MediaBackend::importUrls() {
    const QString file=QFileDialog::getOpenFileName(nullptr,QCoreApplication::translate("UI","Импорт ссылок"),{},QStringLiteral("Text files (*.txt)"));
    if (file.isEmpty()) return {};
    QFile input(file);
    if (!input.open(QIODevice::ReadOnly|QIODevice::Text)) {setError(QCoreApplication::translate("UI","Не удалось прочитать файл."));return {};}
    const int count=importStream(input);
    return count<0 ? m_error : QCoreApplication::translate("UI","Добавлено ссылок: %1").arg(count);
}
int MediaBackend::importStream(QIODevice &input) {
    QVariantList pending;
    while (!input.atEnd() && pending.size()<500) {
        const auto line=input.readLine();
        if (line.isNull()) {setError(input.errorString());return -1;}
        const QString url=QString::fromUtf8(line).trimmed();
        if (validUrl(url)) pending.append(urlTask(url));
    }
    return appendTasks(pending) ? int(pending.size()) : -1;
}
void MediaBackend::enqueueUrl(const QString &url) {
    if (!validUrl(url)) {setError(QCoreApplication::translate("UI","Некорректная ссылка."));return;}
    appendTasks({urlTask(url)});
}
QVariantMap MediaBackend::urlTask(const QString &url) const {
    QVariantMap t{{"id",QUuid::createUuid().toString(QUuid::WithoutBraces)},
        {"folder",m_folder},{"url",url.trimmed()},{"title",url.trimmed()},
        {"thumbnail",ThumbnailSelector::fromVideoUrl(url.trimmed())},{"videoId",QString()},
        {"audioId",QString()},{"state",QStringLiteral("В очереди")},
        {"progress",0.0},{"speed",QString()},{"eta",QString()},{"error",QString()}};
    return t;
}
QVariantList MediaBackend::audioSources() const {
    // Muxed formats are only candidates for extraction, never for a video+audio merge.
    return m_audios.isEmpty() ? FormatSelector::audios(m_info,FormatSelector::systemLanguage(),true) : m_audios;
}

QVariantMap MediaBackend::clipRange(const QString &from,const QString &to) const {
    return ExportPlan::range(from,to,m_video.value("clipLimit").toInt());
}

bool MediaBackend::enqueue(const QString &videoId,const QString &audioId,bool videoOnly,const QVariantMap &options) {
    const bool audioOnly=videoId.isEmpty() && !audioId.isEmpty();
    const bool extract=audioOnly && m_audios.isEmpty();
    const int limit=m_video.value("clipLimit").toInt();
    const auto plan=ExportPlan::parse(options,audioOnly,limit);
    const auto error=plan.checkSource(m_video);
    if (!error.isEmpty()) {setError(error);return false;}
    if (plan.needsFFmpeg() && resolvedFFmpegPath().isEmpty()) {
        setError(QCoreApplication::translate("UI","Для этих параметров установите FFmpeg и ffprobe в настройках."));
        return false;
    }
    if (!validUrl(m_video.value("url").toString())) {setError(QCoreApplication::translate("UI","Не удалось определить адрес видео."));return false;}
    if (!QFileInfo(m_folder).isDir() || !QFileInfo(m_folder).isWritable()) {setError(QCoreApplication::translate("UI","Папка недоступна для записи."));return false;}
    setError({});
    if (plan.extrasOnly) {
        auto task=urlTask(m_video.value("url").toString());
        task.insert("title",m_video.value("title"));
        task.insert("thumbnail",m_video.value("thumbnail"));
        task.insert("exportOptions",options);
        return appendTasks({task});
    }
    Selection selection;
    QVariantMap track;
    if (videoOnly) {
        for (const auto &source:m_videos) {
            if (source.toMap().value("id").toString()==videoId) {track=source.toMap();break;}
        }
        if (track.isEmpty() || !audioId.isEmpty()) {
            setError(QCoreApplication::translate("UI","Выбранный видеоформат недоступен."));
            return false;
        }
        selection.videoId=videoId;
        selection.estimatedBytes=track.value("bytes").toLongLong();
    } else if (audioOnly) {
        for (const auto &source:audioSources()) {
            if (source.toMap().value("id").toString()==audioId) {track=source.toMap();break;}
        }
        if (track.isEmpty()) {
            setError(QCoreApplication::translate("UI","Выбранная аудиодорожка недоступна. Загрузка остановлена без замены дорожки."));
            return false;
        }
        selection.audioId=audioId;
        selection.estimatedBytes=track.value("bytes").toLongLong();
    } else selection=FormatSelector::select(m_info,videoId,audioId);
    if (!selection.error.isEmpty()) {setError(selection.error);return false;}
    const QStorageInfo storage(m_folder);
    const double portion=plan.end>0 ? double(plan.end-plan.start)/limit : 1.0;
    if (selection.estimatedBytes>0 && storage.isValid() && storage.bytesAvailable()<selection.estimatedBytes*portion*1.1) {
        setError(QCoreApplication::translate("UI","Недостаточно свободного места для выбранного формата."));return false;
    }
    QVariantMap t{{"id",QUuid::createUuid().toString(QUuid::WithoutBraces)},
        {"folder",m_folder},{"url",m_video.value("url")},{"title",m_video.value("title")},
        {"thumbnail",m_video.value("thumbnail")},{"duration",m_video.value("duration")},
        {"videoId",selection.videoId},{"audioId",selection.audioId},
        {"state",QStringLiteral("В очереди")},{"progress",0.0},
        {"speed",QString()},{"eta",QString()},{"error",QString()}};
    if (audioOnly) {
        t.insert("audioOnly",true);
        t.insert("extractAudio",extract);
        t.insert("audioRate",track.value("bitrate"));
        t.insert("ext",extract ? track.value("codec") : track.value("container"));
    } else for (const auto &format:m_videos) {
        const auto f=format.toMap();
        if (f.value("id").toString()==selection.videoId) {
            if (f.value("height").toInt()>0) t.insert("quality",QString::number(f.value("height").toInt())+"p");
            t.insert("fps",f.value("fps"));
            auto ext=f.value("ext").toString().toUpper();
            if (videoOnly) {
                t.insert("videoOnly",true);
                const bool strip=f.value("hasAudio").toBool();
                t.insert("stripAudio",strip);
                if (strip) ext=ext=="MKV" ? "MP4" : "MKV";
            }
            t.insert("ext",ext);
            break;
        }
    }
    if (plan.enabled()) {
        t.insert("exportOptions",options);
        if (plan.end>0) {
            t.insert("clipLimit",limit);
            t.insert("duration",FormatSelector::describeDuration(plan.end-plan.start));
        }
        if (!plan.format.isEmpty()) {
            t.insert("ext",plan.format.toUpper());
            if (audioOnly) t.insert("audioRate",plan.rate);
        }
    }
    return appendTasks({t});
}
void MediaBackend::updateTask(int index,const QVariantMap &changes) {
    if (index<0 || index>=m_tasks.size()) return;
    QVariantMap t=m_tasks[index].toMap();
    if (changes.contains("state")) {
        t.remove("processing");
        t.remove("clipElapsed");
        t.remove("clipBytes");
    }
    for (auto it=changes.cbegin();it!=changes.cend();++it) t.insert(it.key(),it.value());
    m_tasks[index]=t;
    if (changes.contains("state") || changes.contains("error")) saveTask(index);
    emit tasksChanged();
}
bool MediaBackend::appendTasks(const QVariantList &tasks) {
    if (tasks.isEmpty()) return true;
    if (!m_db.isOpen() || !m_db.transaction()) {
        setError(QCoreApplication::translate("UI","Не удалось открыть транзакцию очереди. ")+m_db.lastError().text());
        return false;
    }
    const auto first=m_tasks.size();
    m_tasks.append(tasks);
    for (int i=first;i<m_tasks.size();++i) {
        if (!saveTask(i)) {
            m_db.rollback();
            m_tasks.resize(first);
            return false;
        }
    }
    if (!m_db.commit()) {
        const auto error=m_db.lastError().text();
        m_db.rollback();
        m_tasks.resize(first);
        setError(QCoreApplication::translate("UI","Не удалось сохранить очередь. ")+error);
        return false;
    }
    emit tasksChanged();
    startNext();
    return true;
}
bool MediaBackend::saveTask(int index) {
    const auto t=m_tasks.at(index).toMap();
    QSqlQuery q(m_db);
    q.prepare("INSERT INTO tasks (id,data) VALUES (?,?) "
              "ON CONFLICT(id) DO UPDATE SET data=excluded.data");
    q.addBindValue(taskId(t));
    q.addBindValue(QString::fromUtf8(QJsonDocument::fromVariant(t).toJson(QJsonDocument::Compact)));
    if (q.exec()) return true;
    setError(QCoreApplication::translate("UI","Не удалось сохранить задачу. ")+q.lastError().text());
    return false;
}
void MediaBackend::loadTasks() {
    QSqlQuery q("SELECT data FROM tasks ORDER BY rowid",m_db);
    if (!q.isActive()) {setError(QCoreApplication::translate("UI","Не удалось прочитать очередь. ")+q.lastError().text());return;}
    while (q.next()) {
        auto t=QJsonDocument::fromJson(q.value(0).toByteArray()).toVariant().toMap();
        if (t.value("folder").toString().isEmpty()) t.insert("folder",m_folder);
        const QString existing=t.value("thumbnail").toString();
        if (existing.isEmpty() || QUrl(existing).path().endsWith(".webp",Qt::CaseInsensitive)) {
            const QString jpeg=ThumbnailSelector::fromVideoUrl(t.value("url").toString());
            if (!jpeg.isEmpty()) t.insert("thumbnail",jpeg);
        }
        if (t.value("state")=="Загрузка" || t.value("state")=="В очереди") t.insert("state",QStringLiteral("В очереди"));
        m_tasks.append(t);
    }
}
void MediaBackend::startNext() {
    if (m_queuePaused || m_active>=0 || m_download.state()!=QProcess::NotRunning) return;
    const QString tool=resolvedYtDlpPath();
    if (tool.isEmpty()) {if (!m_tasks.isEmpty()) setError(QCoreApplication::translate("UI","yt-dlp не найден. Укажите путь в настройках."));return;}
    const int count=m_tasks.size();
    for (int step=0;step<count;++step) {
        const int i=(m_nextIndex+step)%count;
        const auto t=m_tasks.at(i).toMap();
        if (t.value("state")!="В очереди") continue;
        const QString folder=t.value("folder").toString().isEmpty()?m_folder:t.value("folder").toString();
        if (!QDir().mkpath(folder) || !QFileInfo(folder).isWritable()) {
            updateTask(i,{{"state","Ошибка"},{"error",QCoreApplication::translate("UI","Папка недоступна для записи: ")+folder}});
            continue;
        }
        const bool audioOnly=t.value("audioOnly").toBool();
        const bool videoOnly=t.value("videoOnly").toBool();
        const auto plan=ExportPlan::parse(t.value("exportOptions").toMap(),audioOnly,t.value("clipLimit").toInt());
        if (!plan.error.isEmpty() || (plan.needsFFmpeg() && resolvedFFmpegPath().isEmpty())) {
            updateTask(i,{{"state","Ошибка"},{"error",plan.error.isEmpty() ?
                QCoreApplication::translate("UI","Для этих параметров установите FFmpeg и ffprobe в настройках.") : plan.error}});
            continue;
        }
        const QString output=plan.enabled() ? plan.outputTemplate(audioOnly,videoOnly)
            : videoOnly ? "%(title).170B [%(id)s] [silent-%(format_id)s].%(ext)s"
            : audioOnly ? "%(title).170B [%(id)s] [audio-%(format_id)s].%(ext)s"
            : t.contains("targetHeight") ? "%(title).120B [%(id)s].%(ext)s" : "%(title).200B [%(id)s].%(ext)s";
        QStringList args={"--newline","--progress","--no-playlist","--continue","--no-overwrites",
            "--print","after_move:KD_FILE:%(filepath)j",
            "--progress-template","download:KD_PROGRESS:%(progress._percent_str)s|%(progress._speed_str)s|%(progress._eta_str)s|%(progress.tmpfilename)j|%(progress.filename)j",
            "--paths",folder,"--output",output};
        const QString v=t.value("videoId").toString(),a=t.value("audioId").toString();
        if (plan.extrasOnly) {
            // --skip-download does not need a video or audio format selection.
            args << "--ignore-config";
        } else if (videoOnly) {
            const bool strip=t.value("stripAudio").toBool();
            const auto ffmpeg=resolvedFFmpegPath();
            if (strip && ffmpeg.isEmpty()) {
                updateTask(i,{{"state","Ошибка"},{"error",QCoreApplication::translate("UI","Чтобы убрать звук, установите FFmpeg и ffprobe в настройках.")}});
                continue;
            }
            args << "--ignore-config" << "--format" << (strip ? v : v+"[acodec=none]");
            if (strip && plan.format.isEmpty()) {
                // A different container forces VideoRemuxer to run even for MKV input.
                args << "--ffmpeg-location" << QFileInfo(ffmpeg).absolutePath()
                     << "--remux-video" << "mkv>mp4/mkv"
                     << "--postprocessor-args" << "VideoRemuxer+ffmpeg_o:-an";
            }
        } else if (audioOnly) {
            const bool extract=t.value("extractAudio").toBool();
            const QString ffmpeg=executable(m_ffmpeg,Platform::executableName("ffmpeg"));
            if (extract && ffmpeg.isEmpty()) {
                updateTask(i,{{"state","Ошибка"},{"error",QCoreApplication::translate("UI","Для извлечения звука установите FFmpeg и ffprobe в настройках.")}});
                continue;
            }
            // Never fall back to video if the selected stream disappears.
            args << "--ignore-config" << "--format" << (extract ? a : a+"[vcodec=none]");
            if (extract && plan.format.isEmpty()) args << "--extract-audio" << "--audio-format" << "best";
            if (!ffmpeg.isEmpty()) args << "--ffmpeg-location" << QFileInfo(ffmpeg).absolutePath();
        } else if (!v.isEmpty()) {
            args << "--format" << (a.isEmpty()?v:v+"+"+a);
            if (!a.isEmpty()) {
                const QString ffmpeg=executable(m_ffmpeg,Platform::executableName("ffmpeg"));
                if (ffmpeg.isEmpty()) {updateTask(i,{{"state","Ошибка"},{"error",QCoreApplication::translate("UI","FFmpeg нужен для объединения видео и аудио.")}});continue;}
                args << "--ffmpeg-location" << QFileInfo(ffmpeg).absolutePath();
            }
        } else if (t.contains("targetHeight")) {
            args << "--ignore-config" << channelFormatArguments(t.value("targetHeight").toInt())
                 << "--print" << "before_dl:KD_SELECTED:%(resolution)s|%(ext)s|%(fps)s";
        } else {
            const QString ffmpeg=executable(m_ffmpeg,Platform::executableName("ffmpeg"));
            args << "--format" << (ffmpeg.isEmpty()?"b":"bv*+ba/b");
            if (!ffmpeg.isEmpty()) args << "--ffmpeg-location" << QFileInfo(ffmpeg).absolutePath();
        }
        if (plan.enabled()) {
            if (!args.contains("--ignore-config")) args << "--ignore-config";
            if (plan.needsFFmpeg() && !args.contains("--ffmpeg-location"))
                args << "--ffmpeg-location" << QFileInfo(resolvedFFmpegPath()).absolutePath();
            args << plan.arguments(audioOnly,t.value("stripAudio").toBool());
            if (!plan.format.isEmpty())
                args << "--print" << "post_process:KD_PROCESS:%(id)j";
        }
        args << ytRuntimeArguments() << t.value("url").toString();
        m_active=i;m_nextIndex=(i+1)%count;m_ignoreDownloadResult=false;
        m_downloadError.clear();m_progressBuffer.clear();
        m_reportedPaths.clear();
        m_coverSaved=m_subtitleSaved=false;
        m_downloadStarted=QDateTime::currentMSecsSinceEpoch();
        m_clipDurationUs=qint64(plan.end-plan.start)*1000000;
        m_clipBytes=0;
        QVariantMap starting{{"state","Загрузка"},{"error",QString()}};
        if (m_clipDurationUs) starting.insert("progress",0.0);
        updateTask(i,starting);
        m_download.setProgram(tool);m_download.setArguments(args);m_download.start();
        m_downloadTimeout.start(plan.end>0 ? 2*60*60*1000 : 180000);
        return;
    }
}
void MediaBackend::cancel(int index) {
    if (index<0 || index>=m_tasks.size()) return;
    const auto state=m_tasks.at(index).toMap().value("state").toString();
    if (state!="В очереди" && state!="Загрузка") return;
    updateTask(index,{{"state","Отменено"}});
    if (index==m_active) {m_ignoreDownloadResult=true;m_download.kill();} else startNext();
}
void MediaBackend::retry(int index) {
    if (index<0 || index>=m_tasks.size()) return;
    const auto state=m_tasks.at(index).toMap().value("state").toString();
    if (state=="Загрузка" || state=="В очереди") return;
    QVariantMap changes{{"state","В очереди"},{"error",QString()}};
    if (state!="Приостановлено") changes.insert("progress",0.0);
    updateTask(index,changes);startNext();
}
int MediaBackend::taskIndex(const QString &id) const {
    if (id.isEmpty()) return -1;
    for (int i=0;i<m_tasks.size();++i)
        if (taskId(m_tasks.at(i).toMap())==id) return i;
    return -1;
}
void MediaBackend::pauseTask(const QString &id) {
    const int index=taskIndex(id);
    if (index<0) return;
    const QString state=m_tasks.at(index).toMap().value("state").toString();
    if (state!="Загрузка" && state!="В очереди") return;
    updateTask(index,{{"state",QStringLiteral("Приостановлено")},
                      {"speed",QString()},{"eta",QString()}});
    if (index==m_active) {
        m_ignoreDownloadResult=true;
        if (m_download.state()!=QProcess::NotRunning) m_download.kill();
    }
}
void MediaBackend::resumeTask(const QString &id) {
    const int index=taskIndex(id);
    if (index<0) return;
    const QString state=m_tasks.at(index).toMap().value("state").toString();
    if (state!="Приостановлено" && state!="Отменено" && state!="Ошибка") return;
    if (m_queuePaused) {
        m_queuePaused=false;
        QSettings().setValue("queuePaused",false);
        emit queuePausedChanged();
    }
    QVariantMap changes{{"state",QStringLiteral("В очереди")},
                        {"speed",QString()},{"eta",QString()},{"error",QString()}};
    if (state=="Ошибка") changes.insert("progress",0.0);
    updateTask(index,changes);
    startNext();
}
void MediaBackend::removeTask(const QString &id) {
    const int index=taskIndex(id);
    if (index<0) return;
    if (m_db.isOpen()) {
        QSqlQuery q(m_db);
        q.prepare("DELETE FROM tasks WHERE id = ?");
        q.addBindValue(id);
        if (!q.exec()) {
            setError(QCoreApplication::translate("UI","Не удалось удалить задачу: ")+q.lastError().text());
            return;
        }
    }
    const bool active=index==m_active;
    if (active) {m_ignoreDownloadResult=true;m_active=-1;}
    else if (index<m_active) --m_active;
    m_tasks.removeAt(index);
    if (index<m_nextIndex) --m_nextIndex;
    if (m_tasks.isEmpty() || m_nextIndex>=m_tasks.size()) m_nextIndex=0;
    emit tasksChanged();
    if (active && m_download.state()!=QProcess::NotRunning) m_download.kill();
    else startNext();
}
void MediaBackend::stopAll() {
    if (!m_queuePaused) {
        m_queuePaused=true;
        QSettings().setValue("queuePaused",true);
        emit queuePausedChanged();
    }
    bool changed=false;
    for (int i=0;i<m_tasks.size();++i) {
        QVariantMap t=m_tasks.at(i).toMap();
        if (t.value("state")!="В очереди" && t.value("state")!="Загрузка") continue;
        t.insert("state",QStringLiteral("Приостановлено"));
        t.remove("processing");
        t.remove("clipElapsed");
        t.remove("clipBytes");
        t.insert("speed",QString());
        t.insert("eta",QString());
        m_tasks[i]=t;
        saveTask(i);
        changed=true;
    }
    if (changed) emit tasksChanged();
    if (m_active>=0 && m_download.state()!=QProcess::NotRunning) {
        m_ignoreDownloadResult=true;
        m_download.kill();
    }
}
void MediaBackend::resumeAll() {
    if (m_queuePaused) {
        m_queuePaused=false;
        QSettings().setValue("queuePaused",false);
        emit queuePausedChanged();
    }
    bool changed=false;
    for (int i=0;i<m_tasks.size();++i) {
        QVariantMap t=m_tasks.at(i).toMap();
        if (t.value("state")!="Приостановлено" && t.value("state")!="Отменено" &&
            t.value("state")!="Ошибка") continue;
        t.insert("state",QStringLiteral("В очереди"));
        t.insert("speed",QString());
        t.insert("eta",QString());
        t.insert("error",QString());
        m_tasks[i]=t;
        saveTask(i);
        changed=true;
    }
    if (changed) emit tasksChanged();
    startNext();
}
void MediaBackend::rememberFiles() {
    if (m_active<0 || m_active>=m_tasks.size() || m_reportedPaths.isEmpty()) return;
    auto task=m_tasks.at(m_active).toMap();
    const auto folder=task.value("folder").toString();
    QVariantList files;
    const auto previous=task.value("downloadFiles").toList();
    for (const auto &path:m_reportedPaths) {
        const auto record=fileRecord(folder,path);
        if (record.isEmpty() || files.contains(record)) continue;
        // yt-dlp also prints paths for files skipped because they already exist.
        if (record.value("created").toLongLong()<m_downloadStarted) {
            bool resumed=false;
            for (const auto &old:previous) {
                const auto prev=old.toMap();
                const auto original=prev.value("path").toString();
                if (prev.value("created")==record.value("created") &&
                    (original==path || original==path+".part")) resumed=true;
            }
            if (!resumed) continue;
        }
        files.append(record);
    }
    if (files.isEmpty()) return;
    task.insert("downloadFiles",files);
    m_tasks[m_active]=task;
    if (m_ignoreDownloadResult) {saveTask(m_active);emit tasksChanged();}
}

QStringList MediaBackend::historyFiles(bool includePaused) const {
    QSet<QString> protectedPaths;
    QStringList paths;
    for (const auto &entry:m_tasks) {
        const auto task=entry.toMap();
        const auto folder=task.value("folder").toString();
        for (const auto &value:task.value("downloadFiles").toList()) {
            const auto record=value.toMap();
            const auto path=record.value("path").toString();
            if (path.isEmpty()) continue;
            if (!historyEntry(task,includePaused)) protectedPaths.insert(path.toCaseFolded());
            else if (fileRecord(folder,path)==record) paths.append(path);
        }
    }
    if (m_active>=0)
        for (const auto &path:m_reportedPaths) protectedPaths.insert(path.toCaseFolded());
    paths.removeIf([&](const QString &path){return protectedPaths.contains(path.toCaseFolded());});
    paths.removeDuplicates();
    return paths;
}

void MediaBackend::clearHistory(bool includePaused,const QStringList &approvedFiles) {
    QSet<QString> failed;
    if (!approvedFiles.isEmpty()) {
        const auto eligible=historyFiles(includePaused);
        const QSet<QString> approved(approvedFiles.begin(),approvedFiles.end());
        for (const auto &path:eligible) {
            if (approved.contains(path) && !QFile::moveToTrash(path)) failed.insert(path);
        }
        if (!failed.isEmpty())
            setError(QCoreApplication::translate("UI","Не удалось переместить в корзину файлов: %1. Их записи сохранены.").arg(failed.size()));
    }
    auto shouldRemove=[&](const QVariantMap &task) {
        if (!historyEntry(task,includePaused)) return false;
        for (const auto &item:task.value("downloadFiles").toList())
            if (failed.contains(item.toMap().value("path").toString())) return false;
        return true;
    };
    QVariantList remaining;
    int newActive=-1;
    for (int i=0;i<m_tasks.size();++i) {
        const QVariantMap t=m_tasks.at(i).toMap();
        if (shouldRemove(t)) continue;
        if (i==m_active) newActive=remaining.size();
        remaining.append(t);
    }
    if (remaining.size()==m_tasks.size()) return;
    if (m_db.isOpen()) {
        if (!m_db.transaction()) {setError(QCoreApplication::translate("UI","Не удалось открыть базу истории."));return;}
        QSqlQuery q(m_db);
        q.prepare("DELETE FROM tasks WHERE id = ?");
        bool ok=true;
        for (const QVariant &entry:m_tasks) {
            const QVariantMap t=entry.toMap();
            if (!shouldRemove(t)) continue;
            q.bindValue(0,taskId(t));
            if (!q.exec()) {ok=false;break;}
        }
        if (!ok || !m_db.commit()) {
            m_db.rollback();
            setError(QCoreApplication::translate("UI","Не удалось удалить историю загрузок: ")+m_db.lastError().text());
            return;
        }
    }
    m_tasks=remaining;
    m_active=newActive;
    m_nextIndex=0;
    emit tasksChanged();
}
