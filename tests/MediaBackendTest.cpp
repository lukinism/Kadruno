#include "MediaBackend.hpp"
#include "ToolInstaller.hpp"
#include <QtTest>
#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QFontDatabase>
#include <QSqlQuery>
#include <QSettings>
#include <QStandardPaths>

class MediaBackendTest : public QObject {
    Q_OBJECT
    QTemporaryDir temp;
    QString dbPath;
private slots:
    void initTestCase() {
        QVERIFY(temp.isValid());
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName("KadrunoTests");
        QCoreApplication::setApplicationName(QUuid::createUuid().toString(QUuid::WithoutBraces));
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,temp.path());
        dbPath=QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    }
    void init() {
        QSettings settings;
        settings.setValue("queuePaused",true);
        settings.setValue("downloadFolder",temp.path());
        settings.setValue("ytDlpPath",QCoreApplication::applicationFilePath());
    }
    void cleanup() {
        QVERIFY(QFile::remove(dbPath+"/kadruno.sqlite"));
        QDir().rmdir(dbPath);
    }
    void themeSwitchAndPersistence() {
        QSettings().remove("darkTheme");
        {
            MediaBackend backend;
            ToolInstaller installer;
            QQmlApplicationEngine engine;
            engine.rootContext()->setContextProperty("backend",&backend);
            engine.rootContext()->setContextProperty("installer",&installer);
            engine.load(QUrl::fromLocalFile(QFINDTESTDATA("../qml/Main.qml")));
            QVERIFY(!engine.rootObjects().isEmpty());
            auto window=qobject_cast<QQuickWindow *>(engine.rootObjects().first());
            QVERIFY(window);
            auto toggle=qmlContext(window)->objectForName("themeSwitch");
            QVERIFY(toggle);
            const auto snapshots=qEnvironmentVariable("KADRUNO_PREVIEW_DIR");
            if (!snapshots.isEmpty()) {
                backend.m_folder="D:/Downloads";
                backend.m_queuePaused=false;
                backend.m_ytDlp="C:/Tools/yt-dlp.exe";
                emit backend.settingsChanged();
                emit backend.queuePausedChanged();
            }
            for (const bool dark : {true,false}) {
                if (!dark) QVERIFY(QMetaObject::invokeMethod(toggle,"clicked"));
                QCOMPARE(backend.darkTheme(),dark);
                QCOMPARE(window->property("dark").toBool(),dark);
                const auto bg=window->property("surface").value<QColor>();
                const auto fg=window->property("ink").value<QColor>();
                QVERIFY(dark ? fg.lightness()-bg.lightness()>150 : bg.lightness()-fg.lightness()>150);
                if (!snapshots.isEmpty()) {
                    QTest::qWait(300);
                    QVERIFY(window->grabWindow().save(snapshots+(dark?"/dark.png":"/light.png")));
                }
            }
            if (!snapshots.isEmpty()) {
                auto popup=qmlContext(window)->objectForName("settingsPopup");
                QVERIFY(QMetaObject::invokeMethod(popup,"open"));
                QTest::qWait(300);
                QVERIFY(window->grabWindow().save(snapshots+"/settings.png"));
            }
        }
        MediaBackend reopened;
        QVERIFY(!reopened.darkTheme());
        reopened.setDarkTheme(true);
    }
    void deleteRecordedFile() {
        const auto output=temp.filePath(QStringLiteral("Тест [sample].mp4"));
        {
            MediaBackend backend;
            backend.enqueueUrl("https://example.org/file-test");
            backend.resumeAll();
            QTRY_COMPARE(backend.tasks().first().toMap().value("state").toString(),QStringLiteral("Готово"));
            QCOMPARE(backend.historyFiles(false),QStringList{QFileInfo(output).canonicalFilePath()});
        }
        MediaBackend reopened;
        const auto paths=reopened.historyFiles(false);
        QCOMPARE(paths.size(),1);
        reopened.clearHistory(false,paths);
        QVERIFY2(reopened.tasks().isEmpty(),qPrintable(reopened.error()));
        QVERIFY(!QFileInfo::exists(output));
    }
    void clearHistoryWithPausedTasks() {
        {
            MediaBackend backend;
            ToolInstaller installer;
            QQmlApplicationEngine engine;
            engine.rootContext()->setContextProperty("backend",&backend);
            engine.rootContext()->setContextProperty("installer",&installer);
            engine.load(QUrl::fromLocalFile(QFINDTESTDATA("../qml/Main.qml")));
            QVERIFY(!engine.rootObjects().isEmpty());
            auto window=qobject_cast<QQuickWindow *>(engine.rootObjects().first());
            QVERIFY(window);
            auto context=qmlContext(window);
            auto open=context->objectForName("clearHistoryButton");
            auto popup=context->objectForName("clearHistoryPopup");
            auto option=context->objectForName("includePaused");
            auto disk=context->objectForName("deleteFromDisk");
            QVERIFY(disk);
            auto confirm=context->objectForName("confirmClearHistory");
            QVERIFY(open && popup && option && confirm);
            backend.enqueueUrl("https://example.org/paused");
            backend.pauseTask(backend.tasks().first().toMap().value("id").toString());
            QVERIFY(open->property("enabled").toBool());
            QVERIFY(QMetaObject::invokeMethod(open,"clicked"));
            QVERIFY(!option->property("checked").toBool());
            QVERIFY(!confirm->property("enabled").toBool());
            QVERIFY(!disk->property("checked").toBool());
            QVERIFY(QMetaObject::invokeMethod(disk,"click"));
            QVERIFY(QMetaObject::invokeMethod(option,"click"));
            QVERIFY(confirm->property("enabled").toBool());
            QVERIFY(QMetaObject::invokeMethod(popup,"close"));
            QCOMPARE(backend.tasks().size(),1);
            backend.enqueueUrl("https://example.org/cancelled");
            backend.cancel(1);
            QVERIFY(QMetaObject::invokeMethod(open,"clicked"));
            QVERIFY(!option->property("checked").toBool());
            QVERIFY(!disk->property("checked").toBool());
            QCOMPARE(popup->property("selected").toInt(),1);
            QVERIFY(QMetaObject::invokeMethod(confirm,"clicked"));
            QCOMPARE(backend.tasks().size(),1);
            QCOMPARE(backend.tasks().first().toMap().value("state").toString(),QStringLiteral("Приостановлено"));
            backend.enqueueUrl("https://example.org/queued");
            backend.enqueueUrl("https://example.org/finished");
            backend.updateTask(2,{{"state","Готово"}});
            const auto part=temp.filePath("Clip [abc].mp4.part");
            const auto video=temp.filePath("Clip [xyz].mp4");
            for (const int index:{0,2}) {
                QFile f(index==0 ? part : video);
                QVERIFY(f.open(QIODevice::WriteOnly));
                f.write("test");
                f.close();
                backend.m_active=index;
                backend.m_reportedPaths={f.fileName()};
                backend.rememberFiles();
                backend.m_active=-1;
            }
            QCOMPARE(backend.historyFiles(false).size(),1);
            QCOMPARE(backend.historyFiles(true).size(),2);
            QVERIFY(QMetaObject::invokeMethod(open,"clicked"));
            QVERIFY(QMetaObject::invokeMethod(option,"click"));
            QCOMPARE(popup->property("selected").toInt(),2);
            QVERIFY(QMetaObject::invokeMethod(disk,"click"));
            QCOMPARE(popup->property("files").toStringList().size(),2);
            const auto snapshots=qEnvironmentVariable("KADRUNO_PREVIEW_DIR");
            if (!snapshots.isEmpty()) {
                QTest::qWait(250);
                QVERIFY(window->grabWindow().save(snapshots+"/history.png"));
            }
            QFile changed(video);
            QVERIFY(changed.open(QIODevice::Append));
            changed.write("changed");
            changed.close();
            QVERIFY(QMetaObject::invokeMethod(confirm,"clicked"));
            QCOMPARE(backend.tasks().size(),1);
            QVERIFY(QFileInfo::exists(video));
            QVERIFY(!QFileInfo::exists(part));
        }
        MediaBackend reopened;
        QCOMPARE(reopened.tasks().size(),1);
        QCOMPARE(reopened.tasks().first().toMap().value("url").toString(),QString("https://example.org/queued"));
    }
    void importAndRestart() {
        {
            MediaBackend backend;
            QSignalSpy changes(&backend,&MediaBackend::tasksChanged);
            QBuffer input;
            input.setData("https://example.org/a\ninvalid\nhttps://example.org/b\n");
            QVERIFY(input.open(QIODevice::ReadOnly));
            QCOMPARE(backend.importStream(input),2);
            QCOMPARE(changes.count(),1);
            backend.pauseTask(backend.tasks().first().toMap().value("id").toString());
            backend.setDownloadFolder(QDir::tempPath());
        }
        MediaBackend reopened;
        QCOMPARE(reopened.tasks().size(),2);
        auto first=reopened.tasks().first().toMap();
        QCOMPARE(first.value("url").toString(),QString("https://example.org/a"));
        QCOMPARE(first.value("folder").toString(),temp.path());
        QCOMPARE(first.value("state").toString(),QStringLiteral("Приостановлено"));
    }
    void rollbackOnSecondInsert() {
        MediaBackend backend;
        QSqlQuery query(backend.m_db);
        QVERIFY(query.exec("CREATE TRIGGER stop_batch BEFORE INSERT ON tasks "
                           "WHEN (SELECT count(*) FROM tasks)>0 BEGIN SELECT RAISE(ABORT,'full'); END"));
        QBuffer input;
        input.setData("https://example.org/a\nhttps://example.org/b\n");
        QVERIFY(input.open(QIODevice::ReadOnly));
        QCOMPARE(backend.importStream(input),-1);
        QVERIFY(!backend.error().isEmpty());
        QVERIFY(backend.tasks().isEmpty());
        QVERIFY(query.exec("SELECT count(*) FROM tasks"));
        QVERIFY(query.next());
        QCOMPARE(query.value(0).toInt(),0);
    }
    void formatAndUrlSelection() {
        MediaBackend backend;
        ToolInstaller installer;
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("backend",&backend);
        engine.rootContext()->setContextProperty("installer",&installer);
        engine.load(QUrl::fromLocalFile(QFINDTESTDATA("../qml/Main.qml")));
        QVERIFY(!engine.rootObjects().isEmpty());
        QCOMPARE(engine.rootObjects().first()->property("title").toString(),
                 QStringLiteral("Kadruno — Video & Audio Downloader"));
        auto context=qmlContext(engine.rootObjects().first());
        QVERIFY(context);
        auto toast=context->objectForName("updateToast");
        auto link=context->objectForName("updateLink");
        auto settings=context->objectForName("settingsPopup");
        auto yt=context->objectForName("installYtButton");
        auto ff=context->objectForName("installFfButton");
        QVERIFY(toast && link && settings && yt && ff);
        QFile probe(temp.filePath("ffprobe.exe"));
        QVERIFY(probe.open(QIODevice::WriteOnly));
        QFile tool(temp.filePath("ffmpeg.exe"));
        QVERIFY(tool.open(QIODevice::WriteOnly));
        backend.setFfmpegPath(tool.fileName());
        installer.publish(installer.m_yt,"update");
        installer.publish(installer.m_ff,"current");
        QVERIFY(toast->property("visible").toBool());
        QCOMPARE(ff->property("text").toString(),QStringLiteral("Обновлено"));
        QVERIFY(!ff->property("enabled").toBool());
        QVERIFY(QMetaObject::invokeMethod(link,"clicked"));
        QTRY_VERIFY(settings->property("visible").toBool());
        QVERIFY(!toast->property("visible").toBool());
        installer.publish(installer.m_yt,"current");
        QCOMPARE(yt->property("text").toString(),QStringLiteral("Обновлено"));
        QVERIFY(!yt->property("enabled").toBool());
        QVERIFY(QMetaObject::invokeMethod(settings,"close"));
        auto input=context->objectForName("urlInput");
        auto formats=context->objectForName("formatChoice");
        auto button=context->objectForName("downloadButton");
        QVERIFY(input && formats && button);
        const QString url="https://example.org/a";
        input->setProperty("text",url);
        backend.analyze(url);
        QTRY_VERIFY(!backend.analyzing());
        QVERIFY2(backend.error().isEmpty(),qPrintable(backend.error()));
        QTRY_COMPARE(formats->property("count").toInt(),2);
        formats->setProperty("currentIndex",1);
        const auto id=formats->property("currentValue").toString();
        QVERIFY(!id.isEmpty());
        QVERIFY(button->property("enabled").toBool());
        input->setProperty("text","https://example.org/b");
        QVERIFY(!button->property("enabled").toBool());
        input->setProperty("text",url);
        QVERIFY(button->property("enabled").toBool());
        QVERIFY(QMetaObject::invokeMethod(button,"clicked"));
        QCOMPARE(backend.tasks().size(),1);
        QCOMPARE(backend.tasks().first().toMap().value("videoId").toString(),id);
    }
    void shutdownDuringChannelDownload() {
        {
            MediaBackend backend;
            auto task=backend.urlTask("https://example.org/a");
            task.insert("targetHeight",720);
            QVERIFY(backend.appendTasks({task,backend.urlTask("https://example.org/b")}));
            backend.resumeAll();
            QTRY_COMPARE(backend.m_download.state(),QProcess::Running);
            QVERIFY(backend.m_download.arguments().contains("--progress"));
            QVERIFY(backend.m_download.arguments().contains("--print"));
        }
        QSettings().setValue("queuePaused",true);
        MediaBackend reopened;
        QCOMPARE(reopened.tasks().size(),2);
        for (const auto &task:reopened.tasks())
            QCOMPARE(task.toMap().value("state").toString(),QStringLiteral("В очереди"));
        QCOMPARE(reopened.tasks().first().toMap().value("targetHeight").toInt(),720);
    }
};

int main(int argc,char **argv) {
    qputenv("QT_QPA_PLATFORM","offscreen");
    qputenv("QT_QUICK_BACKEND","software");
    QApplication app(argc,argv);
    QQuickStyle::setStyle("Basic");
#ifdef Q_OS_WIN
    if (qEnvironmentVariableIsSet("KADRUNO_PREVIEW_DIR")) {
        for (auto file:{"segoeui.ttf","segoeuib.ttf","segoeuii.ttf","seguisym.ttf","SegUIVar.ttf"})
            QFontDatabase::addApplicationFont(qEnvironmentVariable("WINDIR")+"/Fonts/"+file);
    }
#endif
    if (app.arguments().contains("--dump-single-json")) {
        puts(R"({"formats":[
            {"format_id":"one","height":720,"fps":30,"ext":"mp4","vcodec":"avc1","acodec":"aac"},
            {"format_id":"two","height":720,"fps":30,"ext":"mp4","vcodec":"av01","acodec":"aac"}
        ]})");
        return 0;
    }
    // Stand in for a running yt-dlp process without using the network.
    if (app.arguments().last()=="https://example.org/file-test") {
        const auto args=app.arguments();
        const auto folder=args.value(args.indexOf("--paths")+1);
        if (folder.isEmpty() || !args.contains("after_move:KD_FILE:%(filepath)j")) return 1;
        QFile file(QDir(folder).filePath(QStringLiteral("Тест [sample].mp4")));
        if (!file.open(QIODevice::NewOnly|QIODevice::WriteOnly)) return 1;
        file.write("fixture");
        file.close();
        auto json=QJsonDocument(QJsonArray{QDir::toNativeSeparators(file.fileName())}).toJson(QJsonDocument::Compact);
        puts(("KD_FILE:"+json.mid(1,json.size()-2)).constData());
        return 0;
    }
    if (app.arguments().contains("--newline")) {
        QTimer::singleShot(15000,&app,&QCoreApplication::quit);
        return app.exec();
    }
    MediaBackendTest test;
    return QTest::qExec(&test,argc,argv);
}
#include "MediaBackendTest.moc"
