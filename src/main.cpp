#include "MediaBackend.hpp"
#include "ToolInstaller.hpp"
#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include "Profile.hpp"
#include <QIcon>

int main(int argc,char *argv[]) {
    QApplication app(argc,argv);
    Profile::initialize();
    QApplication::setApplicationDisplayName("Kadruno — Video & Audio Downloader");
    QApplication::setApplicationVersion(KADRUNO_VERSION);
    QApplication::setWindowIcon(QIcon(":/qt/qml/Kadruno/qml/Kadruno.png"));
    QQuickStyle::setStyle("Basic");
    MediaBackend backend;
    ToolInstaller installer;
    QObject::connect(&installer,&ToolInstaller::installed,&backend,[&backend](const QString &tool,const QString &path){
        if (tool=="yt-dlp") backend.setYtDlpPath(path);
        else if (tool=="ffmpeg") backend.setFfmpegPath(path);
    });
    auto syncTools=[&]{
        installer.setToolPaths(backend.resolvedYtDlpPath(),backend.resolvedFFmpegPath());
    };
    QObject::connect(&backend,&MediaBackend::settingsChanged,&installer,syncTools);
    QTimer refresh;
    QObject::connect(&refresh,&QTimer::timeout,&installer,[&]{
        installer.checkUpdates();
        syncTools();
    });
    refresh.start(6*60*60*1000);
    installer.checkUpdates();
    syncTools();
    QQmlApplicationEngine engine;
    QObject::connect(&backend,&MediaBackend::languageChanged,&engine,&QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty("backend",&backend);
    engine.rootContext()->setContextProperty("installer",&installer);
    engine.loadFromModule("Kadruno","Main");
    return engine.rootObjects().isEmpty()?1:app.exec();
}
