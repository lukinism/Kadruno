#pragma once
#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QProcess>
#include <QCryptographicHash>
#include <QTemporaryDir>
#include <QFile>
#include <QTimer>
#include <memory>

class ToolInstaller final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(int progress READ progress NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(QString appState READ appState NOTIFY updatesChanged)
    Q_PROPERTY(QString appRelease READ appRelease NOTIFY updatesChanged)
    Q_PROPERTY(QString ytVersion READ ytVersion NOTIFY updatesChanged)
    Q_PROPERTY(QString ytRelease READ ytRelease NOTIFY updatesChanged)
    Q_PROPERTY(QString ffRelease READ ffRelease NOTIFY updatesChanged)
    Q_PROPERTY(QString ytState READ ytState NOTIFY updatesChanged)
    Q_PROPERTY(QString ffState READ ffState NOTIFY updatesChanged)
public:
    QString appState() const { return m_app.state; }
    QString appRelease() const { return m_app.release; }
    QString ytVersion() const { return m_ytVersion; }
    QString ytRelease() const { return m_yt.release; }
    QString ffRelease() const { return m_ff.release; }
    QString ytState() const { return m_yt.state; }
    QString ffState() const { return m_ff.state; }
    void setToolPaths(const QString &yt,const QString &ff);
    Q_INVOKABLE void checkUpdates();
    explicit ToolInstaller(QObject *parent=nullptr);
    ~ToolInstaller() override;
    bool busy() const { return m_tool!=Tool::None; }
    int progress() const { return m_progress; }
    QString status() const { return m_status; }
    Q_INVOKABLE void installMissing(bool yt,bool ff);
    Q_INVOKABLE void installYtDlp();
    Q_INVOKABLE void installFFmpeg();
    Q_INVOKABLE void cancel();
    static QByteArray checksumFor(const QByteArray &manifest,const QByteArray &filename);
    static QStringList archiveEntries(const QByteArray &listing);
    static QString archiveEntry(const QStringList &entries,const QString &executable);
    static QStringList archiveRuntimeEntries(const QStringList &entries,const QString &ffmpegEntry);
signals:
    void changed();
    void updatesChanged();
    void installed(const QString &tool,const QString &executablePath);
private:
    enum class Tool { None,YtDlp,FFmpeg };
    friend class ToolInstallerTest;
    friend class MediaBackendTest;
    struct Update {
        QString path,state,release;
        int generation=0;
    };
    Update m_yt,m_ff,m_app;
    QString m_ytVersion,m_ytLatest,m_ytAsset;
    bool m_ytProbing=false;
    static QString ytAsset(const QString &path);
    void probeYtVersion();
    void check(Update &item);
    QString managedHash(const Update &item) const;
    bool compareManifest(Update &item,const QByteArray &data);
    void checkManifest(Update &item);
    void checkApi(Update &item);
    void checkReleasePage(Update &item);
    void compareExternal(Update &item,const QString &version);
    void compareAppTag(const QString &tag);
    void publish(Update &item,const QString &state);
    void compareRelease(Update &item,const QByteArray &json);
    static QString compareVersion(bool yt,const QString &output,const QString &latest);
    enum class Phase { Idle,Checksum,Payload,Listing,Extracting };
    void begin(Tool tool);
    void request(const QUrl &url,Phase phase);
    void replyFinished();
    void processFinished(int exitCode,QProcess::ExitStatus exitStatus);
    void installPayload();
    void complete(const QString &path);
    void fail(const QString &message);
    void setStatus(const QString &status);
    QString toolRoot() const;
    bool trustedUrl(const QUrl &url) const;
    QNetworkAccessManager m_network;
    QNetworkReply *m_reply=nullptr;
    QProcess m_process;
    QTimer m_idleTimer;
    std::unique_ptr<QTemporaryDir> m_temp;
    std::unique_ptr<QFile> m_file;
    QCryptographicHash m_hash{QCryptographicHash::Sha256};
    QByteArray m_checksumData,m_expectedHash,m_listing;
    QString m_archivePath,m_ffmpegEntry,m_ffprobeEntry,m_status;
    QStringList m_runtimeEntries;
    bool m_installFfNext=false;
    Tool m_tool=Tool::None;
    Phase m_phase=Phase::Idle;
    int m_progress=0;
};
