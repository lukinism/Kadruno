#pragma once
#include "ChannelPreview.hpp"
#include <QTranslator>
#include <QMap>
#include <QObject>
#include <QProcess>
#include <QJsonObject>
#include <QSqlDatabase>
#include <QTimer>
#include <QHash>
#include <QVariantList>

class MediaBackend final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList changelog READ changelog CONSTANT)
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY languageChanged)
    Q_PROPERTY(QString uiLanguage READ uiLanguage NOTIFY languageChanged)
    Q_PROPERTY(bool darkTheme READ darkTheme WRITE setDarkTheme NOTIFY darkThemeChanged)
    Q_PROPERTY(bool analyzing READ analyzing NOTIFY analyzingChanged)
    Q_PROPERTY(bool channelScanning READ channelScanning NOTIFY channelChanged)
    Q_PROPERTY(QString channelStatus READ channelStatus NOTIFY channelChanged)
    Q_PROPERTY(ChannelPreview *channelPreview READ channelPreview CONSTANT)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(QString browser READ browser WRITE setBrowser NOTIFY browserChanged)
    Q_PROPERTY(QStringList browsers READ browsers NOTIFY browsersChanged)
    Q_PROPERTY(QString browserUrl READ browserUrl NOTIFY errorChanged)
    Q_PROPERTY(QVariantMap video READ video NOTIFY videoChanged)
    Q_PROPERTY(QVariantList videoFormats READ videoFormats NOTIFY videoChanged)
    Q_PROPERTY(QVariantList audioFormats READ audioFormats NOTIFY videoChanged)
    Q_PROPERTY(QVariantList audioSources READ audioSources NOTIFY videoChanged)
    Q_PROPERTY(QVariantList tasks READ tasks NOTIFY tasksChanged)
    Q_PROPERTY(bool queuePaused READ queuePaused NOTIFY queuePausedChanged)
    Q_PROPERTY(QString downloadFolder READ downloadFolder WRITE setDownloadFolder NOTIFY settingsChanged)
    Q_PROPERTY(QString ytDlpPath READ ytDlpPath WRITE setYtDlpPath NOTIFY settingsChanged)
    Q_PROPERTY(QString ffmpegPath READ ffmpegPath WRITE setFfmpegPath NOTIFY settingsChanged)
    Q_PROPERTY(QString resolvedYtDlpPath READ resolvedYtDlpPath NOTIFY settingsChanged)
    Q_PROPERTY(QString resolvedFFmpegPath READ resolvedFFmpegPath NOTIFY settingsChanged)
public:
    explicit MediaBackend(QObject *parent=nullptr);
    ~MediaBackend() override;
    QString language() const { return m_language; }
    QString uiLanguage() const { return m_uiLanguage; }
    void setLanguage(const QString &language);
    bool darkTheme() const { return m_darkTheme; }
    void setDarkTheme(bool dark);
    bool analyzing() const { return m_analyzing; }
    bool channelScanning() const { return m_channelScanning; }
    QString channelStatus() const { return m_channelStatus; }
    ChannelPreview *channelPreview() { return &m_preview; }
    QString error() const { return m_error; }
    QVariantMap video() const { return m_video; }
    QVariantList videoFormats() const { return m_videos; }
    QVariantList audioSources() const;
    QVariantList audioFormats() const { return m_audios; }
    QVariantList tasks() const { return m_tasks; }
    bool queuePaused() const { return m_queuePaused; }
    QString downloadFolder() const { return m_folder; }
    QString ytDlpPath() const { return m_ytDlp; }
    QString ffmpegPath() const { return m_ffmpeg; }
    QString resolvedYtDlpPath() const;
    QString resolvedFFmpegPath() const;
    void setDownloadFolder(const QString &folder);
    void setYtDlpPath(const QString &path);
    void setFfmpegPath(const QString &path);
    QVariantList changelog() const;
    Q_INVOKABLE bool changelogPending() const;
    Q_INVOKABLE void markChangelogShown();
    Q_INVOKABLE void analyze(const QString &url);
    Q_INVOKABLE bool isCollectionUrl(const QString &url) const { return ChannelPlan::isYouTubeCollection(url); }
    Q_INVOKABLE void scanChannel(const QString &url,int targetHeight,const QString &fromDate=QString(),
                                 const QString &toDate=QString(),const QStringList &kinds=ChannelFilter().kinds,
                                 bool estimateSize=false);
    Q_INVOKABLE void enqueueChannel();
    Q_INVOKABLE void cancelChannel();
    Q_INVOKABLE bool firstToolCheck();
    Q_INVOKABLE QVariantMap clipRange(const QString &from,const QString &to) const;
    Q_INVOKABLE bool enqueue(const QString &videoId,const QString &audioId,bool videoOnly=false,
                             const QVariantMap &options=QVariantMap());
    Q_INVOKABLE void cancel(int index);
    Q_INVOKABLE void retry(int index);
    Q_INVOKABLE void pauseTask(const QString &id);
    Q_INVOKABLE void resumeTask(const QString &id);
    Q_INVOKABLE void removeTask(const QString &id);
    Q_INVOKABLE void stopAll();
    Q_INVOKABLE void resumeAll();
    Q_INVOKABLE QStringList historyFiles(bool includePaused) const;
    Q_INVOKABLE void clearHistory(bool includePaused=false,const QStringList &approvedFiles={});
    Q_INVOKABLE QString chooseFolder();
    Q_INVOKABLE void chooseYtDlp();
    Q_INVOKABLE QString downloadedX86Path() const;
    QString browser() const { return m_browser; }
    QStringList browsers() const { return m_browsers.keys(); }
    void setBrowser(const QString &id);
    Q_INVOKABLE void refreshBrowsers();
    Q_INVOKABLE bool openInBrowser(const QString &url);
    QString browserUrl() const { return m_browserUrl; }
    Q_INVOKABLE QString pasteUrl() const;
    Q_INVOKABLE QString importUrls();
    Q_INVOKABLE QString useExistingFFmpeg();
    Q_INVOKABLE void enqueueUrl(const QString &url);
signals:
    void languageChanged();
    void browsersChanged();
    void browserChanged();
    void darkThemeChanged();
    void analyzingChanged();
    void channelChanged();
    void errorChanged();
    void videoChanged();
    void tasksChanged();
    void queuePausedChanged();
    void settingsChanged();
private:
    QTranslator m_english;
    QString m_language, m_uiLanguage;
    bool validUrl(const QString &url) const;
    void setError(const QString &message,const QString &browserUrl={});
    QString m_browserUrl,m_browser;
    QMap<QString,QString> m_browsers;
    void startNext();
    bool saveTask(int index);
    bool appendTasks(const QVariantList &tasks);
    QVariantMap urlTask(const QString &url) const;
    int importStream(QIODevice &input);
    friend class MediaBackendTest;
    static QString changelogKey();
    void loadTasks();
    void updateTask(int index,const QVariantMap &changes);
    int taskIndex(const QString &id) const;
    void setChannelStatus(const QString &message);
    void readChannelOutput();
    void finishChannelScan(QString message);
    void showChannelPreview();
    void checkChannelDetails();
    QStringList channelFormatArguments(int height) const;
    QString executable(const QString &configured,const QString &name) const;
    QStringList ytRuntimeArguments() const;
    QProcess m_analysis;
    QProcess m_channel;
    QProcess m_download;
    QTimer m_analysisTimeout;
    QTimer m_channelTimeout;
    QTimer m_downloadTimeout;
    QByteArray m_analysisOutput;
    QByteArray m_channelOutput;
    QByteArray m_progressBuffer;
    qint64 m_clipDurationUs=0,m_clipBytes=0;
    void readClipProgress(const QString &line);
    QStringList m_reportedPaths;
    bool m_subtitleSaved=false,m_coverSaved=false;
    qint64 m_downloadStarted=0;
    void rememberFiles();
    QString m_channelError;
    QString m_downloadError;
    QJsonObject m_info;
    QVariantMap m_video;
    QVariantList m_videos,m_audios,m_tasks;
    QString m_error,m_folder,m_ytDlp,m_ffmpeg;
    QString m_channelStatus;
    bool m_darkTheme=true;
    bool m_analyzing=false;
    bool m_channelScanning=false;
    bool m_channelCancelled=false;
    bool m_queuePaused=false;
    bool m_ignoreDownloadResult=false;
    QString m_channelFolder;
    int m_channelTargetHeight=1080;
    ChannelFilter m_filter;
    ChannelPlanResult m_channelPlan;
    ChannelPreview m_preview;
    QHash<QString,int> m_pendingDetails;
    int m_detailCount=0;
    int m_active=-1;
    int m_nextIndex=0;
    QSqlDatabase m_db;
};
