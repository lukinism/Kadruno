#include "Platform.hpp"
#include "ToolInstaller.hpp"
#include <QCoreApplication>
#include <QDir>
#include <QDate>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QFileInfo>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>
#include <QVersionNumber>

namespace {
constexpr auto ytChecksumUrl="https://github.com/yt-dlp/yt-dlp/releases/latest/download/SHA2-256SUMS";
constexpr auto ytBinaryBase="https://github.com/yt-dlp/yt-dlp/releases/latest/download/";
#ifdef Q_OS_MACOS
constexpr auto ffChecksumUrl="https://github.com/binmgr/ffmpeg/releases/latest/download/SHA256SUMS.txt";
#if defined(Q_PROCESSOR_ARM_64)
constexpr auto ffArchiveName="ffmpeg-darwin-arm64.tar.gz";
#else
constexpr auto ffArchiveName="ffmpeg-darwin-amd64.tar.gz";
#endif
const QString ffArchiveUrl=QStringLiteral("https://github.com/binmgr/ffmpeg/releases/latest/download/")+ffArchiveName;
constexpr auto ffApiUrl="https://api.github.com/repos/binmgr/ffmpeg/releases/latest";
#else
constexpr auto ffChecksumUrl="https://github.com/FFmpeg-Builds/FFmpeg-Builds/releases/download/latest/checksums.sha256";
constexpr auto ffArchiveUrl="https://github.com/FFmpeg-Builds/FFmpeg-Builds/releases/download/latest/ffmpeg-master-latest-win64-lgpl-shared.zip";
constexpr auto ffArchiveName="ffmpeg-master-latest-win64-lgpl-shared.zip";
constexpr auto ffApiUrl="https://api.github.com/repos/FFmpeg-Builds/FFmpeg-Builds/releases/tags/latest";
#endif
}

ToolInstaller::ToolInstaller(QObject *parent):QObject(parent) {
    m_idleTimer.setSingleShot(true);
    m_idleTimer.setInterval(180000);
    connect(&m_idleTimer,&QTimer::timeout,this,[this]{fail(QCoreApplication::translate("UI","Сервер долго не передаёт данные. Повторите попытку позже."));});
    connect(&m_process,&QProcess::readyReadStandardOutput,this,[this]{
        if (m_phase==Phase::Listing) {
            m_listing+=m_process.readAllStandardOutput();
            if (m_listing.size()>2*1024*1024) fail(QCoreApplication::translate("UI","Список файлов архива слишком большой."));
        }
    });
    connect(&m_process,&QProcess::finished,this,&ToolInstaller::processFinished);
    connect(&m_process,&QProcess::errorOccurred,this,[this](QProcess::ProcessError error){
        if (error==QProcess::FailedToStart) fail(QCoreApplication::translate("UI","Не удалось запустить tar для распаковки."));
    });
}
ToolInstaller::~ToolInstaller() {
    cancel();
    if (m_process.state()!=QProcess::NotRunning) m_process.waitForFinished(3000);
}

QString ToolInstaller::toolRoot() const {
    return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)+"/tools";
}
void ToolInstaller::setStatus(const QString &status) {m_status=status;emit changed();}
bool ToolInstaller::trustedUrl(const QUrl &url) const {
    if (!url.isValid() || url.scheme()!="https" || !url.userInfo().isEmpty()) return false;
    const auto host=url.host().toLower();
    return host=="github.com" || host.endsWith(".githubusercontent.com");
}
QString ToolInstaller::ytAsset(const QString &path) {
#ifdef Q_OS_MACOS
    Q_UNUSED(path);
    return QStringLiteral("yt-dlp_macos");
#else
    return QFileInfo(path).fileName().compare("yt-dlp_x86.exe",Qt::CaseInsensitive)==0
        ? QStringLiteral("yt-dlp_x86.exe") : QStringLiteral("yt-dlp.exe");
#endif
}
void ToolInstaller::installMissing(bool yt,bool ff) {
    if (busy() || (!yt && !ff)) return;
    begin(yt ? Tool::YtDlp : Tool::FFmpeg);
    m_installFfNext=yt && ff && busy();
}
void ToolInstaller::installYtDlp() {begin(Tool::YtDlp);}
void ToolInstaller::installFFmpeg() {begin(Tool::FFmpeg);}
void ToolInstaller::begin(Tool tool) {
    if (busy()) return;
    if (!QDir().mkpath(toolRoot())) {setStatus(QCoreApplication::translate("UI","Не удалось создать папку инструментов."));return;}
    m_temp=std::make_unique<QTemporaryDir>(toolRoot()+"/incoming-XXXXXX");
    if (!m_temp->isValid()) {m_temp.reset();setStatus(QCoreApplication::translate("UI","Не удалось создать временную папку."));return;}
    m_ytAsset=ytAsset(m_yt.path);
    m_tool=tool;m_progress=0;m_expectedHash.clear();m_checksumData.clear();m_listing.clear();
    setStatus(QCoreApplication::translate("UI","Получение контрольной суммы…"));
    request(QUrl(tool==Tool::YtDlp?ytChecksumUrl:ffChecksumUrl),Phase::Checksum);
}
void ToolInstaller::request(const QUrl &url,Phase phase) {
    m_phase=phase;
    QNetworkRequest request(url);
    request.setTransferTimeout(45000);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setAttribute(QNetworkRequest::Http2AllowedAttribute,false);
    request.setRawHeader("User-Agent","Kadruno/"+QCoreApplication::applicationVersion().toLatin1());
    request.setRawHeader("Accept","application/octet-stream, text/plain, */*");
    m_reply=m_network.get(request);
    m_idleTimer.start();
    QNetworkReply *const reply=m_reply;
    if (phase==Phase::Payload) {
        m_archivePath=m_temp->path()+"/"+(m_tool==Tool::YtDlp?m_ytAsset:QString::fromLatin1(ffArchiveName));
        m_file=std::make_unique<QFile>(m_archivePath);
        if (!m_file->open(QIODevice::WriteOnly)) {fail(QCoreApplication::translate("UI","Не удалось записать загружаемый файл."));return;}
        m_hash.reset();
    }
    connect(reply,&QNetworkReply::readyRead,this,[this,reply]{
        if (m_reply!=reply || m_tool==Tool::None) return;
        const QByteArray chunk=reply->readAll();
        if (!chunk.isEmpty()) m_idleTimer.start();
        if (m_phase==Phase::Checksum) {
            m_checksumData+=chunk;
            if (m_checksumData.size()>1024*1024) fail(QCoreApplication::translate("UI","Файл контрольных сумм слишком большой."));
        } else if (m_phase==Phase::Payload && m_file) {
            if (m_file->write(chunk)!=chunk.size()) {fail(QCoreApplication::translate("UI","Ошибка записи загружаемого файла."));return;}
            m_hash.addData(chunk);
            if (m_file->size()>(m_tool==Tool::YtDlp?100LL:400LL)*1024*1024) fail(QCoreApplication::translate("UI","Загружаемый файл превышает допустимый размер."));
        }
    });
    connect(reply,&QNetworkReply::downloadProgress,this,[this,reply](qint64 received,qint64 total){
        if (m_reply!=reply) return;
        if (m_phase==Phase::Payload && total>0) {
            m_progress=qBound(0,int(received*100/total),100);
            emit changed();
        }
    });
    connect(reply,&QNetworkReply::finished,this,&ToolInstaller::replyFinished);
}

QByteArray ToolInstaller::checksumFor(const QByteArray &manifest,const QByteArray &filename) {
    const auto lines=manifest.split('\n');
    for (const auto &raw:lines) {
        const auto line=raw.trimmed();
        if (line.size()==64 && filename==ffArchiveName) {
            if (QRegularExpression("^[0-9a-fA-F]{64}$").match(QString::fromLatin1(line)).hasMatch()) return line.toLower();
        }
        const auto space=line.indexOf(' ');
        if (space!=64) continue;
        QByteArray name=line.mid(space).trimmed();
        if (name.startsWith('*')) name.remove(0,1);
        if (name==filename) {
            const auto hash=line.left(64);
            if (QRegularExpression("^[0-9a-fA-F]{64}$").match(QString::fromLatin1(hash)).hasMatch()) return hash.toLower();
        }
    }
    return {};
}

QStringList ToolInstaller::archiveEntries(const QByteArray &listing) {
    // Windows tar writes CRLF. Preserve the actual file names, including spaces.
    return QString::fromUtf8(listing).replace("\r\n","\n").split('\n',Qt::SkipEmptyParts);
}

QString ToolInstaller::archiveEntry(const QStringList &entries,const QString &executable) {
#ifdef Q_OS_MACOS
    if (executable=="ffmpeg" || executable=="ffprobe")
        return entries.count(executable)==1 ? executable : QString();
#endif
    if (executable!="ffmpeg.exe" && executable!="ffprobe.exe") return {};
    const QRegularExpression pattern(QStringLiteral("^[A-Za-z0-9._-]+/bin/%1$").arg(QRegularExpression::escape(executable)));
    for (const auto &entry:entries) if (pattern.match(entry).hasMatch() && !entry.startsWith("../")) return entry;
    return {};
}
QStringList ToolInstaller::archiveRuntimeEntries(const QStringList &entries,const QString &ffmpegEntry) {
#ifdef Q_OS_MACOS
    if (ffmpegEntry=="ffmpeg" && entries.count("ffmpeg")==1 && entries.count("ffprobe")==1)
        return {"ffmpeg","ffprobe"};
#endif
    const int marker=ffmpegEntry.indexOf("/bin/");
    if (marker<=0 || !ffmpegEntry.endsWith("/bin/ffmpeg.exe")) return {};
    const QString prefix=ffmpegEntry.left(marker)+"/bin/";
    QStringList result;
    const QRegularExpression dllName("^[A-Za-z0-9_.-]+\\.dll$",QRegularExpression::CaseInsensitiveOption);
    for (const QString &entry:entries) {
        if (!entry.startsWith(prefix)) continue;
        const QString name=entry.mid(prefix.size());
        if (name=="ffmpeg.exe" || name=="ffprobe.exe" || dllName.match(name).hasMatch()) result.append(entry);
    }
    result.removeDuplicates();
    return result;
}

void ToolInstaller::replyFinished() {
    if (!m_reply || m_tool==Tool::None || sender()!=m_reply) return;
    m_idleTimer.stop();
    const auto reply=m_reply;
    m_reply=nullptr;
    const auto error=reply->error();
    const auto status=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const auto finalUrl=reply->url();
    const auto errorText=reply->errorString();
    const auto tail=reply->readAll();
    reply->deleteLater();
    if (error!=QNetworkReply::NoError || status<200 || status>=300 || !trustedUrl(finalUrl)) {
        fail(QCoreApplication::translate("UI","Не удалось загрузить файл из доверенного источника: ")+errorText);return;
    }
    if (m_phase==Phase::Checksum) {
        m_checksumData+=tail;
        if (m_checksumData.size()>1024*1024) {fail(QCoreApplication::translate("UI","Файл контрольных сумм слишком большой."));return;}
        m_expectedHash=checksumFor(m_checksumData,m_tool==Tool::YtDlp?m_ytAsset.toLatin1():QByteArray(ffArchiveName));
        if (m_expectedHash.isEmpty()) {fail(QCoreApplication::translate("UI","Контрольная сумма для нужного файла не найдена."));return;}
        m_progress=0;setStatus(QCoreApplication::translate("UI","Загрузка %1…").arg(m_tool==Tool::YtDlp?"yt-dlp":"FFmpeg"));
        request(QUrl(m_tool==Tool::YtDlp?QString::fromLatin1(ytBinaryBase)+m_ytAsset:QString(ffArchiveUrl)),Phase::Payload);
        return;
    }
    if (m_phase==Phase::Payload && m_file) {
        if (!tail.isEmpty()) {
            if (m_file->write(tail)!=tail.size()) {fail(QCoreApplication::translate("UI","Ошибка записи файла."));return;}
            m_hash.addData(tail);
        }
        m_file->close();m_file.reset();
        if (m_hash.result().toHex()!=m_expectedHash) {fail(QCoreApplication::translate("UI","SHA-256 не совпадает. Файл не установлен."));return;}
        m_progress=100;setStatus(QCoreApplication::translate("UI","Проверка пройдена. Установка…"));
        installPayload();
    }
}

void ToolInstaller::installPayload() {
    if (m_tool==Tool::YtDlp) {
        if (!Platform::prepareExecutable(m_archivePath)) {
            fail(QCoreApplication::translate("UI","Загруженный yt-dlp не является программой для этой платформы."));return;
        }
        complete(m_archivePath);
        return;
    }
#ifdef Q_OS_MACOS
    const QString tar=QStringLiteral("/usr/bin/tar");
#else
    const QString tar=QStandardPaths::findExecutable("tar.exe");
#endif
    if (tar.isEmpty()) {fail(QCoreApplication::translate("UI","tar не найден."));return;}
    m_phase=Phase::Listing;m_listing.clear();
    m_process.setProgram(tar);m_process.setArguments({"-tf",m_archivePath});m_process.start();
}

void ToolInstaller::processFinished(int exitCode,QProcess::ExitStatus exitStatus) {
    if (m_tool==Tool::None) return;
    if (exitStatus!=QProcess::NormalExit || exitCode!=0) {
        fail(QCoreApplication::translate("UI","Ошибка распаковки FFmpeg: ")+QString::fromUtf8(m_process.readAllStandardError()).left(300));return;
    }
    if (m_phase==Phase::Listing) {
        m_listing+=m_process.readAllStandardOutput();
        const auto entries=archiveEntries(m_listing);
        m_ffmpegEntry=archiveEntry(entries,Platform::executableName("ffmpeg"));
        m_ffprobeEntry=archiveEntry(entries,Platform::executableName("ffprobe"));
        if (m_ffmpegEntry.isEmpty() || m_ffprobeEntry.isEmpty()) {fail(QCoreApplication::translate("UI","В архиве нет ожидаемых FFmpeg и ffprobe."));return;}
        m_runtimeEntries=archiveRuntimeEntries(entries,m_ffmpegEntry);
        if (!m_runtimeEntries.contains(m_ffprobeEntry) || m_runtimeEntries.size()<
#ifdef Q_OS_MACOS
            2
#else
            3
#endif
        ) {
            fail(QCoreApplication::translate("UI","В архиве нет необходимых библиотек FFmpeg."));return;
        }
        if (!QDir().mkpath(m_temp->path()+"/bin")) {fail(QCoreApplication::translate("UI","Не удалось создать папку FFmpeg."));return;}
        m_phase=Phase::Extracting;
        QStringList args={"-xf",m_archivePath,"-C",m_temp->path()+"/bin"};
#ifndef Q_OS_MACOS
        args << "--strip-components=2";
#endif
        args+=m_runtimeEntries;
        m_process.setArguments(args);
        m_process.start();
        return;
    }
    if (m_phase==Phase::Extracting) {
        const QString ffmpeg=m_temp->path()+"/bin/"+Platform::executableName("ffmpeg");
        const QString ffprobe=m_temp->path()+"/bin/"+Platform::executableName("ffprobe");
        if (!Platform::prepareExecutable(ffmpeg) || !Platform::prepareExecutable(ffprobe)) {
            fail(QCoreApplication::translate("UI","В архиве найдены некорректные исполняемые файлы."));return;
        }
        QFile::remove(m_archivePath);
        complete(ffmpeg);
    }
}

void ToolInstaller::complete(const QString &path) {
    const QString hash=QString::fromLatin1(m_expectedHash.left(16));
    const QString dir=toolRoot()+"/"+(m_tool==Tool::YtDlp?"yt-dlp-":"ffmpeg-")+hash;
    const QString relative=m_tool==Tool::YtDlp?"/"+m_ytAsset:QStringLiteral("/bin/")+Platform::executableName("ffmpeg");
    const bool existingValid=QFileInfo::exists(dir+relative) &&
        (m_tool==Tool::YtDlp || QFileInfo::exists(dir+"/bin/"+Platform::executableName("ffprobe")));
    if (existingValid) {
        m_temp.reset();
    } else {
        const QString source=m_temp->path();
        m_temp->setAutoRemove(false);
        m_temp.reset();
        if (!QDir().rename(source,dir)) {
            QDir(source).removeRecursively();
            fail(QCoreApplication::translate("UI","Не удалось переместить проверенные файлы в папку инструментов."));return;
        }
    }
    const QString toolName=m_tool==Tool::YtDlp?"yt-dlp":"ffmpeg";
    m_tool=Tool::None;m_phase=Phase::Idle;m_progress=100;
    setStatus(QCoreApplication::translate("UI","%1 установлен и готов к работе.").arg(toolName));
    auto &item=toolName=="yt-dlp" ? m_yt : m_ff;
    ++item.generation;
    item.path=dir+relative;
    if (&item==&m_yt) probeYtVersion();
    publish(item,"current");
    emit installed(toolName,dir+relative);
    if (m_installFfNext) {
        m_installFfNext=false;
        installFFmpeg();
    }
}
void ToolInstaller::fail(const QString &message) {
    m_installFfNext=false;
    m_idleTimer.stop();
    if (m_reply) {
        auto *reply=m_reply;
        m_reply=nullptr;
        reply->abort();
        reply->deleteLater();
    }
    if (m_process.state()!=QProcess::NotRunning) m_process.kill();
    if (m_file) {m_file->close();m_file.reset();}
    m_temp.reset();m_tool=Tool::None;m_phase=Phase::Idle;m_progress=0;
    setStatus(message);
}
void ToolInstaller::cancel() {if (busy()) fail(QCoreApplication::translate("UI","Загрузка отменена."));}

void ToolInstaller::publish(Update &item,const QString &state) {
    if (item.state==state) return;
    item.state=state;
    emit updatesChanged();
}

void ToolInstaller::setToolPaths(const QString &yt,const QString &ff) {
    auto sync=[this](Update &item,const QString &path) {
        if (item.path==path) return;
        item.path=path;
        check(item);
    };
    sync(m_yt,yt);
    sync(m_ff,ff);
}

void ToolInstaller::checkUpdates() {
    if (m_app.state!="checking") check(m_app);
    if (busy()) return;
    for (auto *item:{&m_yt,&m_ff})
        if (item->state!="checking") check(*item);
}

void ToolInstaller::probeYtVersion() {
    m_ytLatest.clear();
    m_ytVersion.clear();
    m_ytProbing=false;
    emit updatesChanged();
    const auto name=QFileInfo(m_yt.path).fileName();
    if (name.compare(ytAsset(m_yt.path),Qt::CaseInsensitive)!=0
#ifdef Q_OS_MACOS
        && name!="yt-dlp"
#endif
    ) return;
    m_ytProbing=true;
    auto process=new QProcess(this);
    const int generation=m_yt.generation;
    auto finish=[this,process,generation](bool success) {
        process->deleteLater();
        if (m_yt.generation!=generation) return;
        m_ytProbing=false;
        const auto output=QString::fromUtf8(process->readAllStandardOutput()).trimmed();
        if (success && QRegularExpression("^[0-9][0-9A-Za-z._+-]{0,49}$").match(output).hasMatch())
            m_ytVersion=output;
        emit updatesChanged();
        if (!m_ytLatest.isEmpty()) publish(m_yt,compareVersion(true,m_ytVersion,m_ytLatest));
    };
    connect(process,&QProcess::finished,this,[finish](int code,QProcess::ExitStatus status){
        finish(code==0 && status==QProcess::NormalExit);
    });
    connect(process,&QProcess::errorOccurred,this,[finish](QProcess::ProcessError error){
        if (error==QProcess::FailedToStart) finish(false);
    });
    QTimer::singleShot(15000,process,&QProcess::kill);
    process->start(m_yt.path,{"--ignore-config","--version"});
}

void ToolInstaller::check(Update &item) {
    const int generation=++item.generation;
    if (&item==&m_yt) probeYtVersion();
    const bool app=&item==&m_app;
    if (!app && item.path.isEmpty()) {publish(item,{});return;}
    publish(item,"checking");
    if (!app && !managedHash(item).isEmpty()) checkManifest(item);
    else checkApi(item);
}

QString ToolInstaller::managedHash(const Update &item) const {
    const bool yt=&item==&m_yt;
    const QString prefix=toolRoot()+(yt ? "/yt-dlp-" : "/ffmpeg-");
    const QString suffix=yt ? "/"+ytAsset(item.path) : QStringLiteral("/bin/")+Platform::executableName("ffmpeg");
    const QString path=QDir::fromNativeSeparators(item.path);
    if (!path.startsWith(prefix,Qt::CaseInsensitive) || !path.endsWith(suffix,Qt::CaseInsensitive)
            || path.size()!=prefix.size()+16+suffix.size()) return {};
    static const QRegularExpression hex("^[a-f0-9]{16}$");
    const auto hash=path.mid(prefix.size(),16).toLower();
    return hex.match(hash).hasMatch() ? hash : QString();
}

// The installer already records the payload hash in the directory name.
// Public checksum files are available even when the REST API quota is exhausted.
void ToolInstaller::checkManifest(Update &item) {
    const bool yt=&item==&m_yt;
    QNetworkRequest request{QUrl(yt ? ytChecksumUrl : ffChecksumUrl)};
    request.setRawHeader("User-Agent","Kadruno/"+QCoreApplication::applicationVersion().toLatin1());
    request.setTransferTimeout(15000);
    request.setAttribute(QNetworkRequest::Http2AllowedAttribute,false);
    auto reply=m_network.get(request);
    connect(reply,&QNetworkReply::readyRead,reply,[reply]{
        if (reply->bytesAvailable()>1024*1024) reply->abort();
    });
    connect(reply,&QNetworkReply::finished,this,[this,&item,reply,generation=item.generation]{
        reply->deleteLater();
        if (item.generation!=generation) return;
        if (reply->error()!=QNetworkReply::NoError || !trustedUrl(reply->url())
                || reply->bytesAvailable()>1024*1024 || !compareManifest(item,reply->readAll()))
            checkApi(item);
    });
}

bool ToolInstaller::compareManifest(Update &item,const QByteArray &data) {
    const auto hash=checksumFor(data,&item==&m_yt ? ytAsset(item.path).toLatin1() : QByteArray(ffArchiveName));
    const auto local=managedHash(item);
    if (hash.isEmpty() || local.isEmpty()) return false;
    item.release="sha256:"+QString::fromLatin1(hash);
    publish(item,local==QString::fromLatin1(hash.left(16)) ? "current" : "update");
    return true;
}

void ToolInstaller::checkApi(Update &item) {
    const int generation=item.generation;
    const bool app=&item==&m_app;
    const bool yt=&item==&m_yt;
    const QString endpoint=app ? "https://api.github.com/repos/lukinism/Kadruno/releases/latest"
                               : yt ? "https://api.github.com/repos/yt-dlp/yt-dlp/releases/latest"
                              : ffApiUrl;
    QNetworkRequest request{QUrl(endpoint)};
    request.setRawHeader("User-Agent","Kadruno/"+QCoreApplication::applicationVersion().toLatin1());
    request.setTransferTimeout(15000);
    auto reply=m_network.get(request);
    connect(reply,&QNetworkReply::finished,this,[this,&item,reply,generation]{
        reply->deleteLater();
        if (item.generation!=generation) return;
        if (reply->error()!=QNetworkReply::NoError) {
            if (&item==&m_app || managedHash(item).isEmpty()) checkReleasePage(item);
            else publish(item,"unknown");
            return;
        }
        compareRelease(item,reply->readAll());
    });
}

void ToolInstaller::checkReleasePage(Update &item) {
#ifdef Q_OS_MACOS
    const bool ff=false;
    const QString repo=&item==&m_app ? "/lukinism/Kadruno" : &item==&m_ff ? "/binmgr/ffmpeg" : "/yt-dlp/yt-dlp";
#else
    const bool ff=&item==&m_ff;
    const QString repo=&item==&m_app ? "/lukinism/Kadruno" : "/yt-dlp/yt-dlp";
#endif
    QNetworkRequest request{QUrl(ff ? QString(ffArchiveUrl) : "https://github.com"+repo+"/releases/latest")};
    request.setRawHeader("User-Agent","Kadruno/"+QCoreApplication::applicationVersion().toLatin1());
    request.setTransferTimeout(15000);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,ff ? QNetworkRequest::NoLessSafeRedirectPolicy
                                                                   : QNetworkRequest::SameOriginRedirectPolicy);
    auto reply=m_network.head(request);
    connect(reply,&QNetworkReply::finished,this,[this,&item,reply,repo,ff,generation=item.generation]{
        reply->deleteLater();
        if (item.generation!=generation) return;
        const QString prefix=repo+"/releases/tag/";
        const auto path=reply->url().path();
        if (reply->error()!=QNetworkReply::NoError || !trustedUrl(reply->url())
                || (!ff && !path.startsWith(prefix,Qt::CaseInsensitive))) {
            publish(item,"unknown");
            return;
        }
        if (&item==&m_app) {compareAppTag(path.mid(prefix.size()));return;}
        const QString version=ff ? reply->header(QNetworkRequest::LastModifiedHeader).toDateTime().toUTC().date().toString(Qt::ISODate)
                                 : path.mid(prefix.size());
        item.release=version;
        compareExternal(item,version);
    });
}

void ToolInstaller::compareAppTag(const QString &tag) {
    static const QRegularExpression stable(R"(^[vV]?([0-9]+(?:\.[0-9]+){1,3})$)");
    const auto match=stable.match(tag);
    const auto local=QVersionNumber::fromString(QCoreApplication::applicationVersion());
    const auto remote=QVersionNumber::fromString(match.captured(1));
    if (!match.hasMatch() || local.isNull() || remote.isNull() ||
        remote.segmentCount()!=match.captured(1).count('.')+1) {
        publish(m_app,"unknown");
        return;
    }
    m_app.release=tag;
    publish(m_app,remote.normalized()>local.normalized() ? "update" : "current");
}

void ToolInstaller::compareRelease(Update &item,const QByteArray &json) {
    const bool yt=&item==&m_yt;
    const auto release=QJsonDocument::fromJson(json).object();
    if (&item==&m_app) {
        if (release.value("draft").toBool(true) || release.value("prerelease").toBool(true))
            publish(item,"unknown");
        else compareAppTag(release.value("tag_name").toString());
        return;
    }
    const QString assetName=yt ? ytAsset(item.path) : QString::fromLatin1(ffArchiveName);
    QString digest,version;
    for (const auto &entry:release.value("assets").toArray()) {
        const auto asset=entry.toObject();
        if (asset.value("name").toString()!=assetName) continue;
        digest=asset.value("digest").toString();
#ifdef Q_OS_MACOS
        version=release.value("tag_name").toString();
#else
        version=yt ? release.value("tag_name").toString() : asset.value("updated_at").toString().left(10);
#endif
        break;
    }
    static const QRegularExpression sha("^sha256:[a-f0-9]{64}$");
    if (!sha.match(digest).hasMatch()) {publish(item,"unknown");return;}
    item.release=digest;
    const auto local=managedHash(item);
    if (!local.isEmpty()) {
        publish(item,local==digest.mid(7,16) ? "current" : "update");
        return;
    }
    compareExternal(item,version);
}

void ToolInstaller::compareExternal(Update &item,const QString &version) {
    const QString path=QDir::fromNativeSeparators(item.path);
    if (&item==&m_yt) {
        m_ytLatest=version;
        if (version.isEmpty() || !m_ytProbing) publish(item,compareVersion(true,m_ytVersion,version));
        return;
    }
    // External builds have no installer receipt. Only query the known tool names.
    if (QFileInfo(path).fileName().compare(Platform::executableName("ffmpeg"),Qt::CaseInsensitive)!=0) {
        publish(item,"unknown");
        return;
    }
    auto process=new QProcess(this);
    const int generation=item.generation;
    auto finish=[this,&item,process,generation,version](bool success) {
        process->deleteLater();
        if (item.generation!=generation) return;
        publish(item,success ? compareVersion(false,QString::fromUtf8(process->readAllStandardOutput()),version)
                             : QStringLiteral("unknown"));
    };
    connect(process,&QProcess::finished,this,[finish](int code,QProcess::ExitStatus status){
        finish(code==0 && status==QProcess::NormalExit);
    });
    connect(process,&QProcess::errorOccurred,this,[finish](QProcess::ProcessError error){
        if (error==QProcess::FailedToStart) finish(false);
    });
    QTimer::singleShot(15000,process,&QProcess::kill);
    process->start(path,QStringList{"-version"});
}

QString ToolInstaller::compareVersion(bool yt,const QString &output,const QString &latest) {
#ifdef Q_OS_MACOS
    if (!yt && output.startsWith("ffmpeg version ")) {
        const auto token=output.section(' ',2,2);
        static const QRegularExpression stable("^v?([0-9]+(?:\\.[0-9]+){1,2})$");
        const auto localMatch=stable.match(token), remoteMatch=stable.match(latest);
        if (!localMatch.hasMatch() || !remoteMatch.hasMatch()) return "unknown";
        const auto local=QVersionNumber::fromString(localMatch.captured(1));
        const auto remote=QVersionNumber::fromString(remoteMatch.captured(1));
        return local.normalized()<remote.normalized() ? "update" : "current";
    }
#endif
    const QString format=yt?"yyyy.MM.dd":"yyyy-MM-dd";
    const QString local=yt ? output.trimmed() : output.section(' ',2,2).left(10);
    if (!yt && !output.startsWith("ffmpeg version ")) return "unknown";
    const auto installed=QDate::fromString(local,format);
    const auto remote=QDate::fromString(latest,format);
    if (!installed.isValid() || !remote.isValid()) return "unknown";
    return installed<remote ? "update" : "current";
}
