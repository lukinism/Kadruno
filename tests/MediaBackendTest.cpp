#include "Platform.hpp"
#include "ExportPlan.hpp"
#include "MediaBackend.hpp"
#include "ToolInstaller.hpp"
#include <QtTest>
#include <QApplication>
#include <QDesktopServices>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QQuickItem>
#include <QFontDatabase>
#include <QSqlQuery>
#include <QSet>
#include <QSettings>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>

class MediaBackendTest : public QObject {
    Q_OBJECT
    QTemporaryDir temp;
    QString dbPath;
    QUrl openedUrl;
    bool installTestTools(MediaBackend &backend) {
        for (const auto name:{"ffmpeg","ffprobe"}) {
            QFile file(temp.filePath(Platform::executableName(name)));
            if (!file.open(QIODevice::WriteOnly)) return false;
            file.close();
#ifndef Q_OS_WIN
            if (!file.setPermissions(file.permissions()|QFile::ExeOwner)) return false;
#endif
        }
        backend.setFfmpegPath(temp.filePath(Platform::executableName("ffmpeg")));
        return !backend.resolvedFFmpegPath().isEmpty();
    }
    // A ListView can report a non-zero count before its popup and delegates
    // have been laid out. Only map mouse coordinates after a rendered frame.
    static bool waitForFrame(QQuickWindow *window) {
        QSignalSpy rendered(window,&QQuickWindow::frameSwapped);
        window->update();
        return QTest::qWaitFor([&rendered] { return !rendered.isEmpty(); });
    }
    Q_INVOKABLE void captureLink(const QUrl &url) { openedUrl=url; }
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
        QCoreApplication::setApplicationVersion("0.8.0");
        QSettings settings;
        settings.setValue(MediaBackend::changelogKey(),true);
        settings.setValue("language","ru");
        settings.remove("browser");
        settings.setValue("initialToolCheck",true);
        settings.setValue("queuePaused",true);
        settings.setValue("downloadFolder",temp.path());
        settings.setValue("ytDlpPath",QCoreApplication::applicationFilePath());
    }
    void cleanup() {
        QVERIFY(QFile::remove(dbPath+"/kadruno.sqlite"));
        QDir().rmdir(dbPath);
    }
    void changelogOnFirstRun() {
        QSettings settings;
        settings.remove("changelog");
        settings.setValue("changelog/0.4.0/previous",true);
        const auto previews=qEnvironmentVariable("KADRUNO_PREVIEW_DIR");
        for (const bool first : {true,false}) {
            MediaBackend backend;
            QCOMPARE(backend.changelogPending(),first);
            QVERIFY(!backend.changelog().isEmpty());
            for (const auto &item : backend.changelog()) {
                for (const auto lang : {"ru","en"}) {
                    const auto entry=item.toMap().value(lang).toMap();
                    QVERIFY(!entry.value("title").toString().isEmpty());
                    QVERIFY(!entry.value("text").toString().isEmpty());
                }
            }
            backend.setLanguage(first ? "ru" : "en");
            backend.setDarkTheme(first);
            if (!previews.isEmpty()) backend.m_folder=QDir::separator()=='/' ? "/Users/demo/Downloads" : "D:/Downloads";
            ToolInstaller installer;
            QQmlApplicationEngine engine;
            engine.rootContext()->setContextProperty("backend",&backend);
            engine.rootContext()->setContextProperty("installer",&installer);
            engine.load(QUrl::fromLocalFile(QFINDTESTDATA("../qml/Main.qml")));
            QVERIFY(!engine.rootObjects().isEmpty());
            auto win=qobject_cast<QQuickWindow *>(engine.rootObjects().first());
            QVERIFY(win && QTest::qWaitForWindowExposed(win));
            auto context=qmlContext(win);
            auto notes=context->objectForName("changelogPopup");
            auto title=context->objectForName("changelogTitle");
            auto closeButton=context->objectForName("dismissChangelog");
            auto popup=context->objectForName("settingsPopup");
            auto reopen=context->objectForName("changelogButton");
            QVERIFY(notes && title && closeButton && popup && reopen);
            if (!first) {
                QCoreApplication::processEvents();
                QVERIFY(!notes->property("visible").toBool());
                QVERIFY(QMetaObject::invokeMethod(popup,"open"));
                QTRY_VERIFY(popup->property("visible").toBool());
                QVERIFY(QMetaObject::invokeMethod(reopen,"clicked"));
            }
            QTRY_VERIFY(notes->property("opened").toBool());
            QVERIFY(!backend.changelogPending());
            QCOMPARE(title->property("text").toString(),first ? QStringLiteral("Что нового") : QStringLiteral("What’s new"));
            if (!previews.isEmpty()) {
                QTest::qWait(250);
                QVERIFY(win->grabWindow().save(previews+(first?"/notes-ru.png":"/notes-en.png")));
            }
            if (first) QVERIFY(QMetaObject::invokeMethod(closeButton,"clicked"));
            else QTest::keyClick(win,Qt::Key_Escape);
            QTRY_VERIFY(!notes->property("visible").toBool());
            if (!first) {
                QVERIFY(popup->property("visible").toBool());
                QCoreApplication::setApplicationVersion("0.8.1");
                QVERIFY(backend.changelogPending());
            }
        }
    }
    void applicationUpdateToast() {
        QCoreApplication::setApplicationVersion("0.1.0");
        QSettings().setValue(MediaBackend::changelogKey(),true);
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
        auto toast=context->objectForName("updateToast");
        auto dismiss=context->objectForName("dismissUpdateButton");
        auto settings=context->objectForName("settingsPopup");
        auto release=context->objectForName("appReleaseButton");
        QVERIFY(toast && dismiss && settings && release);
        const QByteArray newer=R"({"tag_name":"v0.2.0","draft":false,"prerelease":false})";
        installer.compareRelease(installer.m_app,newer);
        QVERIFY(toast->property("visible").toBool());
        QCOMPARE(window->property("releaseUrl").toString(),QString("https://github.com/lukinism/Kadruno/releases/tag/v0.2.0"));
        const auto previews=qEnvironmentVariable("KADRUNO_PREVIEW_DIR");
        if (!previews.isEmpty()) {
            backend.m_folder=QDir::separator()=='/' ? "/Users/demo/Downloads" : "D:/Downloads";
            emit backend.settingsChanged();
            QTest::qWait(250);
            QVERIFY(window->grabWindow().save(previews+"/app-update.png"));
        }
        QVERIFY(QMetaObject::invokeMethod(dismiss,"clicked"));
        QVERIFY(!toast->property("visible").toBool());
        installer.publish(installer.m_app,"checking");
        installer.compareRelease(installer.m_app,newer);
        QVERIFY(!toast->property("visible").toBool());
        QVERIFY(QMetaObject::invokeMethod(settings,"open"));
        QTRY_VERIFY(release->property("visible").toBool());
        QVERIFY(QMetaObject::invokeMethod(settings,"close"));
        installer.publish(installer.m_app,"checking");
        installer.compareRelease(installer.m_app,R"({"tag_name":"v0.3.0","draft":false,"prerelease":false})");
        QTRY_VERIFY(toast->property("visible").toBool());
        installer.publish(installer.m_yt,"update");
        QVERIFY(QMetaObject::invokeMethod(dismiss,"clicked"));
        QVERIFY(toast->property("visible").toBool());
        QVERIFY(!window->property("showAppUpdate").toBool());
    }
    void progressBarTracksPercentage() {
        MediaBackend backend;
        ToolInstaller installer;
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("backend",&backend);
        engine.rootContext()->setContextProperty("installer",&installer);
        engine.load(QUrl::fromLocalFile(QFINDTESTDATA("../qml/Main.qml")));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto window=qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        backend.enqueueUrl("https://example.org/video");
        auto findFill=[window]() -> QQuickItem * {
            QList<QQuickItem *> items{window->contentItem()};
            while (!items.isEmpty()) {
                auto item=items.takeLast();
                if (item->objectName()=="taskProgressFill") return item;
                items.append(item->childItems());
            }
            return nullptr;
        };
        for (const double percent : {0.0,25.0,62.5,100.0}) {
            backend.updateTask(0,{{"progress",percent}});
            // The queue can recreate the delegate when the task model changes.
            QTRY_VERIFY_WITH_TIMEOUT(findFill() && findFill()->parentItem()->width()>0,2000);
            auto fill=findFill();
            QCOMPARE(fill->width(),fill->parentItem()->width()*percent/100);
        }
        backend.m_queuePaused=false;
        emit backend.queuePausedChanged();
        auto footer=qmlContext(window)->objectForName("footerStatus");
        QVERIFY(footer);
        backend.updateTask(0,{{"state","Загрузка"},{"progress",0.0},{"duration","00:15:59"},
            {"exportOptions",QVariantMap{{"clip",true},{"from","00:15:19"},{"to","00:31:18"}}}});
        QTRY_VERIFY(findFill() && !findFill()->isVisible());
        QVERIFY(footer->property("text").toString().contains(QStringLiteral("Подготовка")));
        backend.updateTask(0,{{"progress",50.0},{"clipElapsed","00:07:59"},{"clipBytes",54525996}});
        QTRY_VERIFY(findFill() && findFill()->isVisible() && findFill()->width()>0);
        QCOMPARE(findFill()->width(),findFill()->parentItem()->width()/2);
        QVERIFY(footer->property("text").toString().contains("50%"));
        QVERIFY(footer->property("text").toString().contains("00:07:59 / 00:15:59"));
        const auto snapshots=qEnvironmentVariable("KADRUNO_PREVIEW_DIR");
        if (!snapshots.isEmpty()) {
            backend.m_folder="D:/Downloads";
            emit backend.settingsChanged();
            backend.updateTask(0,{{"title",QStringLiteral("Тестовая запись")},{"quality","480p"},{"ext","MP4"},{"fps",30}});
            window->resize(1070,828);
            QVERIFY(waitForFrame(window));
            QVERIFY(window->grabWindow().save(snapshots+"/clip-progress.png"));
        }
    }
    void windowResize() {
        MediaBackend backend;
        ToolInstaller installer;
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("backend",&backend);
        engine.rootContext()->setContextProperty("installer",&installer);
        engine.load(QUrl::fromLocalFile(QFINDTESTDATA("../qml/Main.qml")));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto window=qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        for (auto size : {QSize(760,560),QSize(1280,840)}) {
            window->resize(size);
            QTRY_COMPARE(window->size(),size);
            QCoreApplication::processEvents();
#ifdef Q_OS_MACOS
            QVERIFY(!window->flags().testFlag(Qt::FramelessWindowHint));
            auto frame=qobject_cast<QQuickItem *>(qmlContext(window)->objectForName("resizeFrame"));
            QVERIFY(frame && !frame->isVisible());
#else
            for (int x : {1,size.width()/2,size.width()-2}) {
                for (int y : {1,size.height()/2,size.height()-2}) {
                    Qt::Edges edges;
                    if (x==1) edges|=Qt::LeftEdge;
                    if (x==size.width()-2) edges|=Qt::RightEdge;
                    if (y==1) edges|=Qt::TopEdge;
                    if (y==size.height()-2) edges|=Qt::BottomEdge;
                    if (!edges) continue;
                    auto frame=qobject_cast<QQuickItem *>(qmlContext(window)->objectForName("resizeFrame"));
                    QVERIFY(frame && frame->isVisible());
                    auto point=frame->mapFromScene(QPointF(x,y));
                    auto area=frame->childAt(point.x(),point.y());
                    QVERIFY(area && area->isVisible());
                    QCOMPARE(area->objectName(),"resizeEdge"+QString::number(int(edges)));
                }
            }
#endif
        }
#ifdef Q_OS_MACOS
        for (const auto name : {"minimizeButton","maximizeButton","closeButton"}) {
            auto button=qobject_cast<QQuickItem *>(qmlContext(window)->objectForName(name));
            QVERIFY(button && !button->isVisible());
        }
        window->showMaximized();
        QTRY_COMPARE(window->visibility(),QWindow::Maximized);
        window->showNormal();
        QTRY_COMPARE(window->visibility(),QWindow::Windowed);
#else
        auto maximize=qmlContext(window)->objectForName("maximizeButton");
        QVERIFY(maximize && QMetaObject::invokeMethod(maximize,"clicked"));
        QTRY_COMPARE(window->visibility(),QWindow::Maximized);
        QVERIFY(QMetaObject::invokeMethod(maximize,"clicked"));
        QTRY_COMPARE(window->visibility(),QWindow::Windowed);
        QTest::mouseDClick(window,Qt::LeftButton,Qt::NoModifier,QPoint(380,32));
        QTRY_COMPARE(window->visibility(),QWindow::Maximized);
#endif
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
                backend.m_folder=QDir::separator()=='/' ? "/Users/demo/Downloads" : "D:/Downloads";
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
#ifndef Q_OS_WIN
    void platformToolPermissions() {
        QTemporaryDir tools;
        QVERIFY(tools.isValid());
        const auto path=tools.filePath("yt-dlp");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("#!/bin/sh\nexit 0\n");
        file.close();
        QVERIFY(file.setPermissions(QFile::ReadOwner|QFile::WriteOwner));
        MediaBackend backend;
        backend.setYtDlpPath(path);
        QVERIFY(backend.resolvedYtDlpPath().isEmpty());
        QVERIFY(file.setPermissions(file.permissions()|QFile::ExeOwner));
        QCOMPARE(backend.resolvedYtDlpPath(),path);
    }
#endif
    void selectedDownloader() {
        const auto dir=temp.filePath("custom tool");
        QVERIFY(QDir().mkpath(dir));
        #ifdef Q_OS_MACOS
        const auto x86=dir+"/yt-dlp_macos";
#else
        const auto x86=dir+"/yt-dlp_x86.exe";
#endif
        QVERIFY(QFile::copy(QCoreApplication::applicationFilePath(),x86));
        const auto runtime=dir+"/"+Platform::executableName("deno");
        QVERIFY(QFile::copy(QCoreApplication::applicationFilePath(),runtime));
        {
            MediaBackend backend;
            backend.setYtDlpPath('"'+QDir::toNativeSeparators(x86)+'"');
            QCOMPARE(backend.resolvedYtDlpPath(),x86);
            const auto runtimeArgs=backend.ytRuntimeArguments();
            QCOMPARE(runtimeArgs.size(),2);
            QCOMPARE(runtimeArgs.first(),QString("--js-runtimes"));
            QVERIFY(runtimeArgs.last().startsWith("deno:"));
            ToolInstaller installer;
            installer.m_yt.path=x86;
            installer.probeYtVersion();
            QTRY_COMPARE(installer.ytVersion(),QString("2026.01.01"));
            backend.analyze("https://example.org/a");
            QTRY_VERIFY(!backend.analyzing());
            QCOMPARE(backend.m_analysis.program(),x86);
            QVERIFY(backend.m_analysis.arguments().contains(runtimeArgs.last()));
            QCOMPARE(backend.m_analysis.arguments().last(),QString("https://example.org/a"));
            QVERIFY(!backend.videoFormats().isEmpty());
            backend.scanChannel("https://www.youtube.com/@example",720);
            QCOMPARE(backend.m_channel.program(),x86);
            QVERIFY(backend.m_channel.arguments().contains(runtimeArgs.last()));
            QTRY_VERIFY(!backend.channelScanning());
            backend.scanChannel("https://example.org/channel",720,"02.03.2024");
            QTRY_VERIFY(!backend.channelScanning());
            QVERIFY(backend.m_channel.arguments().contains("--batch-file"));
            QVERIFY(backend.m_channel.arguments().contains(runtimeArgs.last()));
            backend.enqueueUrl("https://example.org/test");
            backend.resumeAll();
            QTRY_COMPARE(backend.m_download.state(),QProcess::Running);
            QCOMPARE(backend.m_download.program(),x86);
            QVERIFY(backend.m_download.arguments().contains(runtimeArgs.last()));
            QCOMPARE(backend.m_download.arguments().last(),QString("https://example.org/test"));
            backend.stopAll();
        }
        {
            MediaBackend backend;
            QCOMPARE(backend.resolvedYtDlpPath(),x86);
            backend.setYtDlpPath(dir+"/missing.exe");
            QVERIFY(backend.resolvedYtDlpPath().isEmpty());
            backend.analyze("https://example.org/a");
            QVERIFY(!backend.analyzing());
            QVERIFY(!backend.error().isEmpty());
        }
    }
    void browserFallback() {
        QSettings().setValue("browser","missing-browser");
        MediaBackend backend;
        QCOMPARE(backend.browser(),QString("system"));
        QCOMPARE(QSettings().value("browser").toString(),QString("system"));
        backend.m_browsers.clear();
        backend.setBrowser("firefox");
        QCOMPARE(backend.browser(),QString("system"));
        backend.m_browsers.insert("firefox",temp.filePath("removed/firefox.exe"));
        backend.setBrowser("firefox");
        QCOMPARE(QSettings().value("browser").toString(),QString("firefox"));
        const QString url="https://example.org/video?a=1&b=2";
        QDesktopServices::setUrlHandler("https",this,"captureLink");
        const auto opened=backend.openInBrowser(url);
        QDesktopServices::unsetUrlHandler("https");
        QVERIFY(opened);
        QCOMPARE(openedUrl,QUrl(url));
        QCOMPARE(backend.browser(),QString("system"));
        QCOMPARE(QSettings().value("browser").toString(),QString("system"));
    }
    void loginMessage() {
        MediaBackend backend;
        const QString link="https://example.org/signin";
        backend.analyze(link);
        QTRY_VERIFY(!backend.analyzing());
        QCOMPARE(backend.browserUrl(),link);
        QVERIFY(backend.error().contains(QStringLiteral("требует входа")));
        ToolInstaller installer;
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("backend",&backend);
        engine.rootContext()->setContextProperty("installer",&installer);
        engine.load(QUrl::fromLocalFile(QFINDTESTDATA("../qml/Main.qml")));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto context=qmlContext(engine.rootObjects().first());
        auto input=context->objectForName("urlInput");
        auto browserButton=context->objectForName("browserButton");
        QVERIFY(input && browserButton);
        input->setProperty("text",link);
        QTRY_VERIFY(browserButton->property("visible").toBool());
        input->setProperty("text","https://example.org/b");
        QVERIFY(!browserButton->property("visible").toBool());
        QVERIFY(!backend.openInBrowser("file:///C:/test"));
        backend.analyze("https://example.org/a");
        QTRY_VERIFY(!backend.analyzing());
        QVERIFY(backend.browserUrl().isEmpty());
    }
    void languageMouseSelection() {
        MediaBackend backend;
        ToolInstaller installer;
        QQmlApplicationEngine engine;
        connect(&backend,&MediaBackend::languageChanged,&engine,&QQmlEngine::retranslate);
        engine.rootContext()->setContextProperty("backend",&backend);
        engine.rootContext()->setContextProperty("installer",&installer);
        engine.load(QUrl::fromLocalFile(QFINDTESTDATA("../qml/Main.qml")));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto window=qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window && QTest::qWaitForWindowExposed(window));
        auto context=qmlContext(window);
        auto settings=qobject_cast<QQuickItem *>(context->objectForName("settingsButton"));
        auto combo=qobject_cast<QQuickItem *>(context->objectForName("languageChoice"));
        auto download=context->objectForName("downloadButton");
        QVERIFY(settings && combo && download);
        auto click=[window](QQuickItem *item) {
            const auto pos=item->mapToScene(item->boundingRect().center()).toPoint();
            QTest::mouseMove(window,pos);
            QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,pos);
            QCoreApplication::processEvents();
        };
        click(settings);
        QTRY_VERIFY(combo->isVisible());
        // Wait for the popup layout to settle before mapping the next click.
        QVERIFY(waitForFrame(window));
        auto browsers=qobject_cast<QQuickItem *>(context->objectForName("browserChoice"));
        QVERIFY(browsers);
        QTRY_COMPARE(browsers->property("count").toInt(),int(backend.browsers().size()+1));
        QCOMPARE(browsers->property("currentValue").toString(),QString("system"));
        click(browsers);
        auto browserPopup=browsers->property("popup").value<QObject *>();
        QVERIFY(browserPopup);
        QTRY_VERIFY(browserPopup->property("visible").toBool());
        const auto previews=qEnvironmentVariable("KADRUNO_PREVIEW_DIR");
        if (!previews.isEmpty()) {
            QTest::qWait(250);
            QVERIFY(window->grabWindow().save(previews+"/browsers.png"));
        }
        auto options=browserPopup->property("contentItem").value<QQuickItem *>();
        QVERIFY(options);
        QQuickItem *option=nullptr;
        const int chosen=backend.browsers().isEmpty() ? 0 : 1;
        QTRY_VERIFY(QMetaObject::invokeMethod(options,"itemAtIndex",Q_RETURN_ARG(QQuickItem *,option),Q_ARG(int,chosen)) && option);
        click(option);
        QTRY_VERIFY(!browserPopup->property("visible").toBool());
        const QString selected=backend.browser();
        if (chosen) {
            QVERIFY(backend.browsers().contains(selected));
            QCOMPARE(QSettings().value("browser").toString(),selected);
        }
        auto popup=combo->property("popup").value<QObject *>();
        QVERIFY(popup);
        auto list=popup->property("contentItem").value<QQuickItem *>();
        QVERIFY(list);
        QSignalSpy activated(combo,SIGNAL(activated(int)));
        for (const int index : {2,1,0}) {
            click(combo);
            QTRY_VERIFY(popup->property("visible").toBool());
            QQuickItem *row=nullptr;
            QTRY_VERIFY(QMetaObject::invokeMethod(list,"itemAtIndex",Q_RETURN_ARG(QQuickItem *,row),Q_ARG(int,index)) && row);
            click(row);
            QTRY_VERIFY(!popup->property("visible").toBool());
            const QString choice=index==2 ? "en" : index==1 ? "ru" : "auto";
            QCOMPARE(backend.language(),choice);
            QTRY_COMPARE(browsers->property("currentValue").toString(),selected);
            QCOMPARE(backend.browser(),selected);
            if (choice!="auto") QCOMPARE(backend.uiLanguage(),choice);
            QCOMPARE(combo->property("currentValue").toString(),choice);
            QCOMPARE(QSettings().value("language").toString(),choice);
            QCOMPARE(download->property("text").toString(),backend.uiLanguage()=="en" ? QString("Download") : QStringLiteral("Скачать"));
            QCOMPARE(activated.count(),1);
            QCOMPARE(activated.takeFirst().first().toInt(),index);
        }
    }
    void languagePreference() {
        QSettings().remove("language");
        {
            MediaBackend backend;
            QCOMPARE(backend.language(),QString("auto"));
            backend.setLanguage("en");
        }
        MediaBackend restored;
        QCOMPARE(restored.uiLanguage(),QString("en"));
        QCOMPARE(QCoreApplication::translate("UI","Скачать"),QString("Download"));
    }
    void formatAndUrlSelection() {
        MediaBackend backend;
        ToolInstaller installer;
        QQmlApplicationEngine engine;
        connect(&backend,&MediaBackend::languageChanged,&engine,&QQmlEngine::retranslate);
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
        QFile probe(temp.filePath(Platform::executableName("ffprobe")));
        QVERIFY(probe.open(QIODevice::WriteOnly));
        QFile tool(temp.filePath(Platform::executableName("ffmpeg")));
        QVERIFY(tool.open(QIODevice::WriteOnly));
#ifndef Q_OS_WIN
        QVERIFY(tool.setPermissions(tool.permissions()|QFile::ExeOwner));
        QVERIFY(probe.setPermissions(probe.permissions()|QFile::ExeOwner));
#endif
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
        auto videoRate=context->objectForName("videoRate");
        auto audioRate=context->objectForName("audioRate");
        auto size=context->objectForName("estimatedSizeLabel");
        QVERIFY(videoRate && audioRate && size);
        QCOMPARE(videoRate->property("count").toInt(),3);
        QCOMPARE(audioRate->property("count").toInt(),3);
        QVERIFY(videoRate->property("displayText").toString().contains("5 "));
        QVERIFY(audioRate->property("displayText").toString().contains("192 "));
        QVERIFY(size->property("text").toString().contains("64,9"));
        QVERIFY(QMetaObject::invokeMethod(button,"clicked"));
        QCOMPARE(backend.tasks().last().toMap().value("videoId").toString(),QString("vHigh"));
        QCOMPARE(backend.tasks().last().toMap().value("audioId").toString(),QString("aHigh"));
        backend.removeTask(backend.tasks().last().toMap().value("id").toString());
        videoRate->setProperty("currentIndex",2);
        audioRate->setProperty("currentIndex",2);
        QVERIFY(size->property("text").toString().contains("26,6"));
        auto language=context->objectForName("languageChoice");
        auto audio=context->objectForName("audioChoice");
        QVERIFY(language && audio);
        QVERIFY(formats->property("displayText").toString().contains("H.264"));
        QVERIFY(audio->property("displayText").toString().contains(QStringLiteral("Русский")));
        QVERIFY(!audioRate->property("displayText").toString().contains("aLow"));
        QVERIFY(QMetaObject::invokeMethod(language,"activated",Q_ARG(int,2)));
        QCOMPARE(backend.uiLanguage(),QString("en"));
        QCOMPARE(language->property("displayText").toString(),QString("English"));
        QCOMPARE(QSettings().value("language").toString(),QString("en"));
        QCOMPARE(yt->property("text").toString(),QString("Up to date"));
        QVERIFY(audio->property("displayText").toString().contains("Russian"));
        QVERIFY(size->property("text").toString().contains("26.6"));
        const auto previewPath=qEnvironmentVariable("KADRUNO_PREVIEW_DIR");
        if (!previewPath.isEmpty()) {
            auto win=qobject_cast<QQuickWindow *>(engine.rootObjects().first());
            QTest::qWait(250);
            QVERIFY(win->grabWindow().save(previewPath+"/english.png"));
            QVERIFY(QMetaObject::invokeMethod(settings,"open"));
            QTest::qWait(250);
            QVERIFY(win->grabWindow().save(previewPath+"/english-settings.png"));
            QVERIFY(QMetaObject::invokeMethod(settings,"close"));
        }
        QVERIFY(QMetaObject::invokeMethod(language,"activated",Q_ARG(int,1)));
        QCOMPARE(backend.uiLanguage(),QString("ru"));
        QCOMPARE(language->property("currentValue").toString(),QString("ru"));
        QCOMPARE(yt->property("text").toString(),QStringLiteral("Обновлено"));
        QVERIFY(QMetaObject::invokeMethod(button,"clicked"));
        QCOMPARE(backend.tasks().last().toMap().value("videoId").toString(),QString("vLow"));
        QCOMPARE(backend.tasks().last().toMap().value("audioId").toString(),QString("aLow"));
        backend.removeTask(backend.tasks().last().toMap().value("id").toString());
        const auto previews=qEnvironmentVariable("KADRUNO_PREVIEW_DIR");
        if (!previews.isEmpty()) {
            auto win=qobject_cast<QQuickWindow *>(engine.rootObjects().first());
            backend.m_folder=QDir::separator()=='/' ? "/Users/demo/Downloads" : "D:/Downloads";
            emit backend.settingsChanged();
            videoRate->setProperty("currentIndex",0);
            audioRate->setProperty("currentIndex",0);
            backend.m_queuePaused=false;
            emit backend.queuePausedChanged();
            auto sample=backend.urlTask("https://example.org/landscapes");
            sample["title"]=QStringLiteral("Камчатка с высоты — Тихий океан");
            sample["quality"]="1080p";
            sample["ext"]="MP4";
            sample["fps"]=60;
            sample["state"]=QStringLiteral("Загрузка");
            sample["progress"]=63;
            sample["speed"]="8.4 MiB/s";
            sample["eta"]="00:18";
            backend.m_tasks.append(sample);
            emit backend.tasksChanged();
            win->resize(1080,760);
            for (const bool dark:{true,false}) {
                backend.setDarkTheme(dark);
                QTest::qWait(300);
                QVERIFY(win->grabWindow().save(previews+(dark?"/demo-dark.png":"/demo-light.png")));
            }
            QVERIFY(QMetaObject::invokeMethod(language,"activated",Q_ARG(int,2)));
            sample["title"]="Kamchatka from above — Pacific Ocean";
            backend.m_tasks.last()=sample;
            emit backend.tasksChanged();
            for (const bool dark:{true,false}) {
                backend.setDarkTheme(dark);
                QTest::qWait(300);
                QVERIFY(win->grabWindow().save(previews+(dark?"/demo-dark-en.png":"/demo-light-en.png")));
            }
            QVERIFY(QMetaObject::invokeMethod(language,"activated",Q_ARG(int,1)));
            backend.m_tasks.clear();
            emit backend.tasksChanged();
            backend.m_queuePaused=true;
            emit backend.queuePausedChanged();
            backend.setDarkTheme(true);
            backend.m_folder=temp.path();
            emit backend.settingsChanged();
        }
        formats->setProperty("currentIndex",1);
        QVERIFY(!audioRate->property("enabled").toBool());
        QCOMPARE(size->property("text").toString(),QStringLiteral("Размер неизвестен"));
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
        QVERIFY(backend.tasks().first().toMap().value("audioId").toString().isEmpty());
        formats->setProperty("currentIndex",0);
        QTRY_VERIFY(audioRate->property("enabled").toBool());
        QCOMPARE(videoRate->property("currentIndex").toInt(),0);
        QCOMPARE(audioRate->property("currentIndex").toInt(),0);
        QVERIFY(size->property("text").toString().contains("64,9"));
    }
    void firstToolWarning() {
        QSettings settings;
        settings.remove("initialToolCheck");
        settings.setValue("ytDlpPath",temp.filePath("missing-ytdlp.exe"));
        settings.setValue("ffmpegPath",QCoreApplication::applicationFilePath());
        for (const bool first:{true,false}) {
            MediaBackend backend;
            ToolInstaller installer;
            QQmlApplicationEngine engine;
            engine.rootContext()->setContextProperty("backend",&backend);
            engine.rootContext()->setContextProperty("installer",&installer);
            engine.load(QUrl::fromLocalFile(QFINDTESTDATA("../qml/Main.qml")));
            QVERIFY(!engine.rootObjects().isEmpty());
            auto win=qobject_cast<QQuickWindow *>(engine.rootObjects().first());
            auto ctx=qmlContext(win);
            auto popup=ctx->objectForName("setupPopup");
            QVERIFY(popup && ctx->objectForName("installMissing"));
            QVERIFY(QTest::qWaitForWindowExposed(win));
            if (first) {
                QTRY_VERIFY(popup->property("opened").toBool());
                QVERIFY(popup->property("missing").toString().contains("yt-dlp"));
                QVERIFY(popup->property("missing").toString().contains("ffprobe"));
                const auto previews=qEnvironmentVariable("KADRUNO_PREVIEW_DIR");
                if (!previews.isEmpty()) {
                    backend.m_folder=QDir::separator()=='/' ? "/Users/demo/Downloads" : "D:/Downloads";
                    emit backend.settingsChanged();
                    QTest::qWait(250);
                    QVERIFY(win->grabWindow().save(previews+"/setup.png"));
                    connect(&backend,&MediaBackend::languageChanged,&engine,&QQmlEngine::retranslate);
                    backend.setLanguage("en");
                    QTest::qWait(250);
                    QVERIFY(win->grabWindow().save(previews+"/setup-en.png"));
                    backend.setLanguage("ru");
                }
                backend.setYtDlpPath(QCoreApplication::applicationFilePath());
                QVERIFY(!popup->property("missing").toString().contains("yt-dlp"));
                QVERIFY(QMetaObject::invokeMethod(ctx->objectForName("deferSetup"),"click"));
                QTRY_VERIFY(!popup->property("visible").toBool());
            } else QVERIFY(!popup->property("visible").toBool());
        }
        settings.remove("ffmpegPath");
    }
    void channelAndSilentSelection() {
        MediaBackend backend;
        ToolInstaller installer;
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("backend",&backend);
        engine.rootContext()->setContextProperty("installer",&installer);
        engine.load(QUrl::fromLocalFile(QFINDTESTDATA("../qml/Main.qml")));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto win=qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        auto ctx=qmlContext(win);
        QVERIFY(!ctx->objectForName("audioChannels"));
        const auto tracks=ctx->objectForName("audioChoice");
        const auto codec=ctx->objectForName("audioCodec");
        const auto rate=ctx->objectForName("audioRate");
        const auto silent=ctx->objectForName("videoOnlyToggle");
        const auto download=ctx->objectForName("downloadButton");
        QVERIFY(tracks && codec && rate && silent && download);
        const QString url="https://example.org/a";
        ctx->objectForName("urlInput")->setProperty("text",url);
        backend.analyze(url);
        QTRY_VERIFY(!backend.analyzing());
        QCOMPARE(tracks->property("count").toInt(),3);
        QVERIFY(tracks->property("displayText").toString().contains(QStringLiteral("Стерео")));
        QCOMPARE(codec->property("count").toInt(),2);
        codec->setProperty("currentIndex",1);
        QCOMPARE(codec->property("currentValue").toString(),QString("Opus"));
        QCOMPARE(rate->property("count").toInt(),1);
        QVERIFY(rate->property("displayText").toString().contains("160"));
        QVERIFY(QMetaObject::invokeMethod(download,"click"));
        QCOMPARE(backend.tasks().last().toMap().value("audioId").toString(),QString("stereoOpus"));
        backend.removeTask(backend.tasks().last().toMap().value("id").toString());
        tracks->setProperty("currentIndex",1);
        QVERIFY(tracks->property("displayText").toString().contains(QStringLiteral("6 кан.")));
        const auto previews=qEnvironmentVariable("KADRUNO_PREVIEW_DIR");
        if (!previews.isEmpty()) {
            backend.m_folder=QDir::separator()=='/' ? "/Users/demo/Downloads" : "D:/Downloads";
            emit backend.settingsChanged();
            win->resize(760,720);
            QTest::qWait(250);
            QVERIFY(win->grabWindow().save(previews+"/narrow.png"));
            win->resize(1080,700);
            backend.m_folder=temp.path();
            emit backend.settingsChanged();
        }
        QCOMPARE(codec->property("currentValue").toString(),QString("AAC"));
        tracks->setProperty("currentIndex",2);
        QVERIFY(tracks->property("displayText").toString().contains(QStringLiteral("Моно")));
        QCOMPARE(codec->property("currentValue").toString(),QString("Opus"));
        QVERIFY(QMetaObject::invokeMethod(ctx->objectForName("audioOnlyToggle"),"click"));
        QVERIFY(QMetaObject::invokeMethod(silent,"click"));
        QVERIFY(!ctx->objectForName("audioOnlyToggle")->property("checked").toBool());
        QVERIFY(!ctx->objectForName("audioControls")->property("visible").toBool());
        QVERIFY(download->property("enabled").toBool());
        QVERIFY(QMetaObject::invokeMethod(download,"click"));
        auto task=backend.tasks().last().toMap();
        QVERIFY(task.value("videoOnly").toBool());
        QVERIFY(task.value("audioId").toString().isEmpty());
        QVERIFY(!task.value("stripAudio").toBool());
        if (!previews.isEmpty()) {
            backend.m_folder=QDir::separator()=='/' ? "/Users/demo/Downloads" : "D:/Downloads";
            emit backend.settingsChanged();
            QTest::qWait(250);
            task["title"]=QStringLiteral("Камчатка с высоты — Тихий океан");
            backend.m_tasks.last()=task;
            emit backend.tasksChanged();
            QTest::qWait(250);
            QVERIFY(win->grabWindow().save(previews+"/silent.png"));
            connect(&backend,&MediaBackend::languageChanged,&engine,&QQmlEngine::retranslate);
            backend.setLanguage("en");
            task["title"]="Kamchatka from above — Pacific Ocean";
            backend.m_tasks.last()=task;
            emit backend.tasksChanged();
            QTest::qWait(250);
            QVERIFY(win->grabWindow().save(previews+"/silent-en.png"));
            backend.setLanguage("ru");
            backend.m_folder=temp.path();
            emit backend.settingsChanged();
        }
        QVERIFY(QMetaObject::invokeMethod(ctx->objectForName("audioOnlyToggle"),"click"));
        QVERIFY(!silent->property("checked").toBool());
        backend.resumeAll();
        QTRY_COMPARE(backend.m_download.state(),QProcess::Running);
        QVERIFY(backend.m_download.arguments().contains("vHigh[acodec=none]"));
        QVERIFY(!backend.m_download.arguments().contains("--remux-video"));
    }
    void removeEmbeddedSound() {
        MediaBackend backend;
        backend.analyze("https://example.org/a");
        QTRY_VERIFY(!backend.analyzing());
        QFile ff(temp.filePath(Platform::executableName("ffmpeg"))),probe(temp.filePath(Platform::executableName("ffprobe")));
        QVERIFY(ff.open(QIODevice::WriteOnly) && probe.open(QIODevice::WriteOnly));
#ifndef Q_OS_WIN
        QVERIFY(ff.setPermissions(ff.permissions()|QFile::ExeOwner));
        QVERIFY(probe.setPermissions(probe.permissions()|QFile::ExeOwner));
#endif
        backend.setFfmpegPath(ff.fileName());
        backend.enqueue("two","",true);
        QCOMPARE(backend.tasks().first().toMap().value("ext").toString(),QString("MKV"));
        backend.resumeAll();
        QTRY_COMPARE(backend.m_download.state(),QProcess::Running);
        QVERIFY(backend.m_download.arguments().contains("VideoRemuxer+ffmpeg_o:-an"));
    }
    void audioOnlySelection() {
        {
            MediaBackend backend;
            ToolInstaller installer;
            QQmlApplicationEngine engine;
            engine.rootContext()->setContextProperty("backend",&backend);
            engine.rootContext()->setContextProperty("installer",&installer);
            engine.load(QUrl::fromLocalFile(QFINDTESTDATA("../qml/Main.qml")));
            QVERIFY(!engine.rootObjects().isEmpty());
            auto win=qobject_cast<QQuickWindow *>(engine.rootObjects().first());
            auto ctx=qmlContext(win);
            auto toggle=ctx->objectForName("audioOnlyToggle");
            auto controls=ctx->objectForName("videoControls");
            auto rate=ctx->objectForName("audioRate");
            auto button=ctx->objectForName("downloadButton");
            auto size=ctx->objectForName("estimatedSizeLabel");
            QVERIFY(toggle && controls && rate && button && size);
            const QString url="https://example.org/a";
            ctx->objectForName("urlInput")->setProperty("text",url);
            backend.analyze(url);
            QTRY_VERIFY(!backend.analyzing());
            QVERIFY(controls->property("visible").toBool());
            rate->setProperty("currentIndex",2);
            QVERIFY(QMetaObject::invokeMethod(toggle,"click"));
            QTRY_VERIFY(!controls->property("visible").toBool());
            QCOMPARE(rate->property("count").toInt(),3);
            QCOMPARE(rate->property("currentIndex").toInt(),2);
            QTRY_VERIFY(size->property("text").toString().contains("1,6"));
            QVERIFY(button->property("enabled").toBool());
            QVERIFY(QMetaObject::invokeMethod(button,"clicked"));
            QCOMPARE(backend.tasks().size(),1);
            const auto task=backend.tasks().first().toMap();
            QVERIFY(task.value("audioOnly").toBool());
            QVERIFY(!task.value("extractAudio").toBool());
            QCOMPARE(task.value("audioId").toString(),QString("aLow"));
            QCOMPARE(task.value("ext").toString(),QString("m4a"));
            QVERIFY(task.value("videoId").toString().isEmpty());
            const auto previews=qEnvironmentVariable("KADRUNO_PREVIEW_DIR");
            if (!previews.isEmpty()) {
                backend.m_folder=QDir::separator()=='/' ? "/Users/demo/Downloads" : "D:/Downloads";
                emit backend.settingsChanged();
                backend.setDarkTheme(true);
                auto sample=task;
                sample["title"]=QStringLiteral("Звуки Камчатки — Тихий океан");
                backend.m_tasks.last()=sample;
                emit backend.tasksChanged();
                QTest::qWait(250);
                QVERIFY(win->grabWindow().save(previews+"/audio.png"));
                connect(&backend,&MediaBackend::languageChanged,&engine,&QQmlEngine::retranslate);
                backend.setLanguage("en");
                sample["title"]="Sounds of Kamchatka — Pacific Ocean";
                backend.m_tasks.last()=sample;
                emit backend.tasksChanged();
                rate->setProperty("currentIndex",2);
                QTest::qWait(250);
                QVERIFY(win->grabWindow().save(previews+"/audio-en.png"));
                backend.setLanguage("ru");
            }
            QVERIFY(QMetaObject::invokeMethod(toggle,"click"));
            QVERIFY(controls->property("visible").toBool());
            backend.enqueue("","vHigh");
            QCOMPARE(backend.tasks().size(),1);
            backend.analyze("https://example.org/audio");
            QTRY_VERIFY(!backend.analyzing());
            QVERIFY(backend.error().isEmpty());
            QVERIFY(toggle->property("checked").toBool());
            QVERIFY(!controls->property("visible").toBool());
            ctx->objectForName("urlInput")->setProperty("text","https://example.org/audio");
            QTRY_VERIFY(button->property("enabled").toBool());
        }
        MediaBackend reopened;
        reopened.resumeAll();
        QTRY_COMPARE(reopened.m_download.state(),QProcess::Running);
        const auto args=reopened.m_download.arguments();
        QCOMPARE(args.value(args.indexOf("--format")+1),QString("aLow[vcodec=none]"));
        QVERIFY(!args.contains("--extract-audio"));
        QVERIFY(args.contains("--ignore-config"));
    }
    void embeddedAudioOnly() {
        MediaBackend backend;
        backend.analyze("https://example.org/a");
        QTRY_VERIFY(!backend.analyzing());
        backend.m_audios.clear();
        const auto sources=backend.audioSources();
        QCOMPARE(sources.size(),1);
        const auto id=sources.first().toMap().value("id").toString();
        QCOMPARE(id,QString("two"));
        backend.enqueue("",id);
        QVERIFY(backend.tasks().first().toMap().value("extractAudio").toBool());
        QFile ff(temp.filePath(Platform::executableName("ffmpeg"))),probe(temp.filePath(Platform::executableName("ffprobe")));
        QVERIFY(ff.open(QIODevice::WriteOnly) && probe.open(QIODevice::WriteOnly));
#ifndef Q_OS_WIN
        QVERIFY(ff.setPermissions(ff.permissions()|QFile::ExeOwner));
        QVERIFY(probe.setPermissions(probe.permissions()|QFile::ExeOwner));
#endif
        backend.setFfmpegPath(ff.fileName());
        backend.resumeAll();
        QTRY_COMPARE(backend.m_download.state(),QProcess::Running);
        const auto args=backend.m_download.arguments();
        QCOMPARE(args.value(args.indexOf("--format")+1),id);
        QVERIFY(args.contains("--extract-audio"));
        QVERIFY(args.contains("--ffmpeg-location"));
    }
    void exportValidation() {
        MediaBackend backend;
        backend.analyze("https://example.org/export");
        QTRY_VERIFY(!backend.analyzing());
        QCOMPARE(backend.video().value("clipLimit").toInt(),125);
        const auto tracks=backend.video().value("subtitles").toList();
        QCOMPARE(tracks.size(),3);
        QCOMPARE(tracks.first().toMap().value("value").toString(),QString("manual:en"));
        QCOMPARE(tracks.last().toMap().value("value").toString(),QString("auto:ru"));
        QCOMPARE(backend.clipRange("00:59","02:05").value("duration").toString(),QString("00:01:06"));
        QCOMPARE(backend.clipRange("60","00:01:30").value("start").toInt(),60);
        for (const auto start:{"","-5","0:60","1:3","1:00:60","4e1","125","10000000","00:00:00:00"}) {
            QVERIFY(!backend.enqueue("av","",false,{{"clip",true},{"from",start},{"to","125"}}));
        }
        QVERIFY(!backend.enqueue("av","",false,{{"clip",true},{"from","12"},{"to","126"}}));
        QVERIFY(!backend.enqueue("av","",false,{{"clip",true},{"from","12"},{"to","11"}}));
        QVERIFY(!backend.enqueue("av","",false,{{"format","mp3"}}));
        QVERIFY(!backend.enqueue("","a",false,{{"format","mp3"},{"rate",999}}));
        QVERIFY(!backend.enqueue("","",false,{{"extrasOnly",true}}));
        QVERIFY(!backend.enqueue("","",false,{{"extrasOnly",true},{"cover","--bad"}}));
        for (const auto code:{"manual:ru","auto:.*","auto:en,ru","manual:live_chat","manual:en:ru"})
            QVERIFY(!backend.enqueue("av","",false,{{"subtitle",code},{"subFormat","original"}}));
        QVERIFY(backend.tasks().isEmpty());
        QVERIFY(!ExportPlan::range("0","1",0).value("error").toString().isEmpty());
        QVERIFY(!ExportPlan::parse({{"cover","original"}},false,0).needsFFmpeg());
        for (const auto ext:{"mp3","opus","wav","flac","m4a"}) {
            const auto plan=ExportPlan::parse({{"format",ext}},true,0);
            QVERIFY(plan.error.isEmpty());
            const auto args=plan.arguments(true,false);
            QCOMPARE(args.value(args.indexOf("--audio-format")+1),QString(ext));
        }
        for (const auto ext:{"mp4","mkv","webm"}) {
            const auto plan=ExportPlan::parse({{"format",ext}},false,0);
            QVERIFY(plan.error.isEmpty());
            const auto args=plan.arguments(false,true);
            QVERIFY(args.contains("VideoRemuxer+ffmpeg_o:-an"));
            QVERIFY(!args.contains("--remux-video"));
            QCOMPARE(args.value(args.indexOf("--recode-video")+1),QString(ext));
        }
    }
    void exportAfterRestart() {
        {
            MediaBackend backend;
            QVERIFY(installTestTools(backend));
            backend.analyze("https://example.org/export");
            QTRY_VERIFY(!backend.analyzing());
            QVERIFY(backend.enqueue("","a",false,{{"format","mp3"},{"rate",192},{"clip",true},{"from","0:05"},
                {"to","1:00"},{"subtitle","auto:ru"},{"subFormat","srt"},{"cover","png"}}));
            QVERIFY(backend.enqueue("av","",true,{{"format","webm"}}));
        }
        MediaBackend backend;
        QCOMPARE(backend.tasks().size(),2);
        const auto task=backend.tasks().first().toMap();
        QCOMPARE(task.value("duration").toString(),QString("00:00:55"));
        QCOMPARE(task.value("ext").toString(),QString("MP3"));
        backend.resumeAll();
        QTRY_COMPARE(backend.m_download.state(),QProcess::Running);
        const auto args=backend.m_download.arguments();
        QVERIFY(args.contains("a[vcodec=none]"));
        QVERIFY(args.contains("--extract-audio"));
        QCOMPARE(args.value(args.indexOf("--audio-quality")+1),QString("192K"));
        QCOMPARE(args.value(args.indexOf("--download-sections")+1),QString("*5-60"));
        QCOMPARE(args.value(args.indexOf("--downloader-args")+1),QString("ffmpeg:-progress pipe:1 -nostats"));
        QVERIFY(args.value(args.indexOf("--output")+1).contains("[5-60s] [mp3-192]"));
        QVERIFY(args.contains("--write-auto-subs") && !args.contains("--write-subs"));
        QCOMPARE(args.value(args.indexOf("--sub-langs")+1),QString("^ru$"));
        QCOMPARE(args.value(args.indexOf("--convert-subs")+1),QString("srt"));
        QCOMPARE(args.value(args.indexOf("--convert-thumbnails")+1),QString("png"));
        backend.cancel(0);
        QTRY_COMPARE(backend.m_active,1);
        const auto second=backend.m_download.arguments();
        QVERIFY(second.contains("--recode-video") && second.contains("VideoRemuxer+ffmpeg_o:-an"));
        QVERIFY(!second.contains("--download-sections"));
        QVERIFY(!second.contains("--downloader-args"));
        QVERIFY(!second.contains("--write-thumbnail"));
        QVERIFY(!second.contains("--write-auto-subs"));
    }
    void clipProgress() {
        MediaBackend backend;
        QVERIFY(installTestTools(backend));
        backend.analyze("https://example.org/export-progress");
        QTRY_VERIFY(!backend.analyzing());
        QVERIFY(backend.enqueue("av","",false,{{"clip",true},{"from","0:20"},{"to","1:00"}}));
        backend.resumeAll();
        auto task=[&backend]{return backend.tasks().first().toMap();};
        QTRY_COMPARE(task().value("clipElapsed").toString(),QString("00:00:10"));
        QCOMPARE(task().value("progress").toDouble(),25.0);
        QCOMPARE(task().value("clipBytes").toLongLong(),qint64(5242880));
        backend.readClipProgress("out_time_us=N/A");
        backend.readClipProgress("out_time_us=-100");
        backend.readClipProgress("out_time_us=3000000");
        QCOMPARE(task().value("progress").toDouble(),25.0);
        backend.readClipProgress("out_time_us=40001000");
        QCOMPARE(task().value("progress").toDouble(),99.0);
        QCOMPARE(task().value("clipElapsed").toString(),QString("00:00:40"));
        backend.pauseTask(task().value("id").toString());
        QTRY_COMPARE(backend.m_active,-1);
        QVERIFY(!task().contains("clipElapsed"));
        backend.resumeTask(task().value("id").toString());
        QTRY_COMPARE(task().value("progress").toDouble(),25.0);
    }
    void extrasWithoutVideo() {
        MediaBackend backend;
        QVERIFY(installTestTools(backend));
        backend.analyze("https://example.org/export-files");
        QTRY_VERIFY(!backend.analyzing());
        QVERIFY(backend.enqueue("","",false,{{"extrasOnly",true},{"subtitle","manual:en"},{"subFormat","srt"},{"cover","jpg"}}));
        QVERIFY(backend.enqueue("","",false,{{"extrasOnly",true},{"subtitle","auto:ru"},{"subFormat","original"}}));
        backend.resumeAll();
        QTRY_COMPARE(backend.tasks().first().toMap().value("state").toString(),QStringLiteral("Готово"));
        QCOMPARE(backend.historyFiles(false).size(),2);
        QTRY_COMPARE(backend.tasks().last().toMap().value("state").toString(),QStringLiteral("Ошибка"));
        QVERIFY(backend.tasks().last().toMap().value("error").toString().contains(QStringLiteral("субтитры")));
    }
    void exportDialog() {
        MediaBackend backend;
        QVERIFY(installTestTools(backend));
        const QString url="https://example.org/export";
        backend.analyze(url);
        QTRY_VERIFY(!backend.analyzing());
        backend.m_video["thumbnail"]=QUrl::fromLocalFile(QFINDTESTDATA("../qml/Kadruno.png")).toString();
        ToolInstaller installer;
        QQmlApplicationEngine engine;
        connect(&backend,&MediaBackend::languageChanged,&engine,&QQmlEngine::retranslate);
        engine.rootContext()->setContextProperty("backend",&backend);
        engine.rootContext()->setContextProperty("installer",&installer);
        engine.load(QUrl::fromLocalFile(QFINDTESTDATA("../qml/Main.qml")));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto win=qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(win && QTest::qWaitForWindowExposed(win));
        win->resize(760,560);
        auto ctx=qmlContext(win);
        auto get=[ctx](const QString &name){return ctx->objectForName(name);};
        auto open=get("exportButton"),popup=get("exportPopup"),apply=get("applyExport");
        auto format=get("outputFormat"),clip=get("clipToggle"),sub=get("subtitleChoice"),cover=get("coverChoice");
        auto from=get("clipFrom"),to=get("clipTo"),extras=get("extrasButton");
        QVERIFY(open && popup && apply && format && clip && sub && cover && from && to && extras);
        QVERIFY(!open->property("enabled").toBool());
        get("urlInput")->setProperty("text",url);
        QVERIFY(QMetaObject::invokeMethod(open,"click"));
        QTRY_VERIFY(popup->property("opened").toBool());
        QCOMPARE(sub->property("count").toInt(),4);
        QCOMPARE(to->property("text").toString(),QString("00:02:05"));
        format->setProperty("currentIndex",2);
        sub->setProperty("currentIndex",1);
        cover->setProperty("currentIndex",2);
        clip->setProperty("checked",true);
        from->setProperty("text","01:05");
        to->setProperty("text","01:00");
        QVERIFY(!apply->property("enabled").toBool());
        to->setProperty("text","01:40");
        QVERIFY(apply->property("enabled").toBool());
        QVERIFY(waitForFrame(win));
        auto slider=qobject_cast<QQuickItem *>(get("clipSlider"));
        QVERIFY(slider && slider->isEnabled());
        const auto pos=slider->mapToScene(QPointF(slider->width()/4,slider->height()/2)).toPoint();
        QTest::mouseClick(win,Qt::LeftButton,Qt::NoModifier,pos);
        QTRY_VERIFY(from->property("text").toString()!="01:05");
        from->setProperty("text","01:05");
        QVERIFY(waitForFrame(win));
        const auto previews=qEnvironmentVariable("KADRUNO_PREVIEW_DIR");
        if (!previews.isEmpty()) QVERIFY(win->grabWindow().save(previews+"/export.png"));
        QVERIFY(QMetaObject::invokeMethod(apply,"click"));
        QTRY_VERIFY(!popup->property("visible").toBool());
        QVERIFY(QMetaObject::invokeMethod(get("downloadButton"),"click"));
        QCOMPARE(backend.tasks().size(),1);
        auto task=backend.tasks().first().toMap();
        QCOMPARE(task.value("ext").toString(),QString("MKV"));
        QCOMPARE(task.value("duration").toString(),QString("00:00:35"));
        QCOMPARE(task.value("exportOptions").toMap().value("subtitle").toString(),QString("manual:en"));
        QVERIFY(QMetaObject::invokeMethod(get("audioOnlyToggle"),"click"));
        backend.setLanguage("en");
        backend.setDarkTheme(false);
        QVERIFY(QMetaObject::invokeMethod(open,"click"));
        QTRY_VERIFY(popup->property("opened").toBool());
        QCOMPARE(format->property("currentIndex").toInt(),0);
        format->setProperty("currentIndex",1);
        QCOMPARE(format->property("currentValue").toString(),QString("mp3"));
        QVERIFY(waitForFrame(win));
        if (!previews.isEmpty()) {
            QTest::qWait(250);
            QVERIFY(win->grabWindow().save(previews+"/export-en.png"));
        }
        QVERIFY(QMetaObject::invokeMethod(extras,"click"));
        QCOMPARE(backend.tasks().size(),2);
        const auto options=backend.tasks().last().toMap().value("exportOptions").toMap();
        QVERIFY(options.value("extrasOnly").toBool() && !options.value("clip").toBool());
        QVERIFY(options.value("format").toString().isEmpty());
        backend.analyze("https://example.org/audio");
        QTRY_VERIFY(!backend.analyzing());
        QVERIFY(win->property("exportOptions").value<QJSValue>().property("subtitle").isUndefined());
    }

    void localMediaExport() {
        QSet<int> progressSeen;
        MediaBackend backend;
        if (qEnvironmentVariable("KADRUNO_MEDIA_TEST")!="1") QSKIP("Requires yt-dlp, ffmpeg and ffprobe on PATH");
        const auto yt=QStandardPaths::findExecutable("yt-dlp");
        const auto ff=QStandardPaths::findExecutable("ffmpeg");
        QVERIFY(!yt.isEmpty() && !ff.isEmpty());
        backend.setYtDlpPath(yt);
        backend.setFfmpegPath(ff);
        QVERIFY(!backend.resolvedFFmpegPath().isEmpty());

        // Test the actual queue and subprocesses without depending on an external site.
        QTemporaryDir fixture;
        QVERIFY(fixture.isValid());
        const auto input=fixture.filePath("sample.mp4");
        QCOMPARE(QProcess::execute(ff,{"-loglevel","error","-f","lavfi","-i","testsrc2=size=320x180:rate=25",
            "-f","lavfi","-i","anullsrc","-t","8","-c:v","mpeg4","-c:a","aac","-movflags","+faststart",input}),0);
        QFile video(input),poster(QFINDTESTDATA("../qml/Kadruno.png"));
        QVERIFY(video.open(QIODevice::ReadOnly) && poster.open(QIODevice::ReadOnly));
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        const auto url=QString("http://127.0.0.1:%1/").arg(server.serverPort());
        const QHash<QByteArray,QByteArray> files{
            {"/sample.mp4",video.readAll()},{"/cover.png",poster.readAll()},
            {"/sample.vtt","WEBVTT\n\n00:00:02.000 --> 00:00:04.000\nTest\n\n"},
            {"/index.html","<html><title>Local test</title><body><video controls poster='/cover.png'>"
                           "<source src='/sample.mp4' type='video/mp4'><track kind='subtitles' srclang='en' "
                           "src='/sample.vtt'></video></body></html>"}};
        connect(&server,&QTcpServer::newConnection,&server,[&server,files]{
            auto socket=server.nextPendingConnection();
            connect(socket,&QTcpSocket::readyRead,socket,[socket,files]{
                if (!socket->canReadLine()) return;
                const auto path=socket->readLine().split(' ').value(1);
                const auto payload=files.value(path);
                const QByteArray type=path.endsWith("mp4")?"video/mp4":path.endsWith("png")?"image/png":
                                      path.endsWith("vtt")?"text/vtt":"text/html";
                const QByteArray status=payload.isEmpty()?"404 Not Found":"200 OK";
                socket->write("HTTP/1.1 "+status+"\r\nConnection: close\r\nContent-Type: "+type+
                    "\r\nContent-Length: "+QByteArray::number(payload.size())+"\r\n\r\n"+payload);
                socket->disconnectFromHost();
            });
        });
        backend.analyze(url+"index.html");
        QTRY_VERIFY_WITH_TIMEOUT(!backend.analyzing(),30000);
        const auto formats=backend.m_info.value("formats").toArray();
        QVERIFY2(!formats.isEmpty(),qPrintable(backend.error()));
        // The generic HTML extractor does not probe the MP4 for its codecs or duration.
        auto av=formats.first().toObject();
        av.insert("vcodec","mpeg4");
        av.insert("acodec","aac");
        backend.m_info.insert("formats",QJsonArray{av});
        backend.m_video.insert("clipLimit",8);
        const auto id=av.value("format_id").toString();
        QVERIFY2(backend.enqueue(id,"",false,{{"format","webm"},{"clip",true},{"from","2"},{"to","5"},
            {"subtitle","manual:en"},{"subFormat","srt"},{"cover","jpg"}}),qPrintable(backend.error()));
        QVERIFY(backend.enqueue("",id,false,{{"format","mp3"},{"rate",192},{"clip",true},{"from","2"},{"to","5"}}));
        QVERIFY(backend.enqueue("","",false,{{"extrasOnly",true},{"subtitle","manual:en"},{"subFormat","vtt"},{"cover","png"}}));
        connect(&backend,&MediaBackend::tasksChanged,&backend,[&]{
            const auto i=backend.m_active;
            if (i>=0 && backend.tasks().at(i).toMap().contains("clipElapsed")) progressSeen.insert(i);
        });
        backend.resumeAll();
        QTRY_VERIFY_WITH_TIMEOUT(backend.m_active<0,120000);
        for (const auto &entry:backend.tasks()) {
            const auto t=entry.toMap();
            QVERIFY2(t.value("state")=="Готово",qPrintable(t.value("error").toString()));
            QCOMPARE(t.value("progress").toDouble(),100.0);
        }
        QCOMPARE(progressSeen,(QSet<int>{0,1}));
        const QDir output(backend.downloadFolder());
        for (const auto ext:{"webm","mp3","jpg","srt","png","vtt"}) {
            const auto paths=output.entryList({"Local test*."+QString(ext)},QDir::Files);
            QCOMPARE(paths.size(),1);
            if (QString(ext)!="webm" && QString(ext)!="mp3") continue;
            QProcess probe;
            probe.start(QStandardPaths::findExecutable("ffprobe"),{"-v","error","-show_entries","format=duration",
                "-of","csv=p=0",output.filePath(paths.first())});
            QVERIFY(probe.waitForFinished(15000));
            QCOMPARE(probe.exitCode(),0);
            QVERIFY(qAbs(probe.readAllStandardOutput().trimmed().toDouble()-3.0)<0.15);
        }
    }

    void partialExportsDoNotHideVideos() {
        MediaBackend backend;
        const QString url="https://example.org/channel";
        for (const auto key:{"extrasOnly","clip"}) {
            auto task=backend.urlTask(key==QString("clip")?"https://example.org/short":"https://example.org/boundary");
            task.insert("folder",temp.filePath("Example"));
            task.insert("exportOptions",QVariantMap{{key,true}});
            backend.m_tasks.append(task);
        }
        backend.scanChannel(url,720,"29.02.2024");
        QTRY_VERIFY(!backend.channelScanning());
        QCOMPARE(backend.channelPreview()->count(),2);
    }
    void channelFromDate() {
        MediaBackend backend;
        const QString url="https://example.org/channel";
        backend.scanChannel(url,720,"01.03.2024","29.02.2024");
        QVERIFY(!backend.channelScanning());
        QVERIFY(backend.channelStatus().contains(QStringLiteral("Начальная дата")));
        backend.scanChannel(url,720,{},"31.09.2024");
        QVERIFY(!backend.channelScanning());
        backend.scanChannel(url,720,{},{},{});
        QVERIFY(!backend.channelScanning());
        for (const auto &date:{QString("31.04.2024"),QString("29.02"),QDate::currentDate().addDays(1).toString("dd.MM.yyyy")}) {
            backend.scanChannel(url,720,date);
            QVERIFY(!backend.channelScanning());
            QVERIFY(!backend.channelStatus().isEmpty());
            QVERIFY(backend.m_channel.program().isEmpty());
        }
        backend.scanChannel(url,720,"29.02.2024");
        QTRY_VERIFY(!backend.channelScanning());
        QVERIFY(backend.tasks().isEmpty());
        QCOMPARE(backend.channelPreview()->count(),2);
        QVERIFY(backend.channelStatus().contains(QStringLiteral("Без даты 1")));
        backend.enqueueChannel();
        QCOMPARE(backend.tasks().size(),2);
        const auto first=backend.tasks().first().toMap();
        QCOMPARE(first.value("url").toString(),QString("https://example.org/boundary"));
        QCOMPARE(first.value("folder").toString(),temp.filePath("Example"));
        QCOMPARE(first.value("targetHeight").toInt(),720);
        QCOMPARE(backend.tasks().last().toMap().value("url").toString(),QString("https://example.org/short"));
        backend.scanChannel(url,720,"02.03.2024");
        QTRY_VERIFY(!backend.channelScanning());
        QVERIFY(backend.channelStatus().contains(QStringLiteral("Нет новых видео")));
        QCOMPARE(backend.channelPreview()->count(),0);
        QCOMPARE(backend.tasks().size(),2);
        backend.scanChannel(url,720);
        QTRY_VERIFY(!backend.channelScanning());
        QVERIFY(backend.m_channel.arguments().contains("--flat-playlist"));
        QCOMPARE(backend.channelPreview()->count(),3);
        backend.enqueueChannel();
        QCOMPARE(backend.tasks().size(),5);
    }
    void playlistSelection() {
        MediaBackend backend;
        const QString url="https://youtube.com/watch?v=abcdefghijk&list=PLdemo&index=4";
        const QString folder=temp.filePath("Road trip");
        auto preview=backend.channelPreview();
        backend.scanChannel(url,720,"29.02.2024","01.03.2024",{"video","short"},true);
        QCOMPARE(backend.m_channel.arguments().last(),QString("https://www.youtube.com/playlist?list=PLdemo"));
        QTRY_VERIFY(!backend.channelScanning());
        QCOMPARE(preview->name(),QString("Road trip"));
        QCOMPARE(preview->folder(),folder);
        QVERIFY(!QFileInfo::exists(folder));
        QCOMPARE(preview->count(),3);
        QCOMPARE(preview->selectedCount(),3);
        QCOMPARE(preview->totalBytes(),15000000);
        QCOMPARE(preview->unknownSizes(),1);
        QVERIFY(backend.tasks().isEmpty());
        preview->setAll(false);
        backend.enqueueChannel();
        QVERIFY(backend.tasks().isEmpty());
        QCOMPARE(preview->totalBytes(),0);
        QCOMPARE(preview->unknownSizes(),0);
        preview->setChosen(-1,true);
        preview->setChosen(3,true);
        preview->setChosen(1,true);
        preview->setChosen(0,true);
        preview->setChosen(0,true);
        QCOMPARE(preview->totalBytes(),15000000);
        QCOMPARE(preview->selectedCount(),2);
        backend.enqueueChannel();
        QCOMPARE(preview->count(),0);
        QCOMPARE(backend.tasks().size(),2);
        QCOMPARE(backend.tasks().first().toMap().value("url").toString(),QString("https://example.org/a"));
        QCOMPARE(backend.tasks().last().toMap().value("url").toString(),QString("https://example.org/shorts/b"));
        QCOMPARE(backend.tasks().last().toMap().value("targetHeight").toInt(),720);
        QCOMPARE(backend.tasks().last().toMap().value("folder").toString(),folder);
        backend.enqueueChannel();
        QCOMPARE(backend.tasks().size(),2);
        backend.scanChannel(url,1080,{},"01.03.2024",{"stream"});
        QTRY_VERIFY(!backend.channelScanning());
        QCOMPARE(preview->count(),1);
        QCOMPARE(preview->plan().videos.first().toMap().value("kind").toString(),QString("stream"));
        QVERIFY(backend.m_channel.arguments().contains("--flat-playlist"));
        backend.cancelChannel();
        backend.enqueueChannel();
        QCOMPARE(backend.tasks().size(),2);
    }
    void cancelChannelDateCheck() {
        MediaBackend backend;
        backend.scanChannel("https://example.org/slow-channel",1080,"01.01.2024");
        QTRY_VERIFY(backend.m_channel.arguments().contains("--batch-file"));
        QVERIFY(backend.channelScanning());
        backend.cancelChannel();
        QTRY_VERIFY(!backend.channelScanning());
        QVERIFY(backend.tasks().isEmpty());
        QVERIFY(backend.channelStatus().contains(QStringLiteral("отменено")));
    }
    void channelDateDialog() {
        MediaBackend backend;
        ToolInstaller installer;
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("backend",&backend);
        engine.rootContext()->setContextProperty("installer",&installer);
        engine.load(QUrl::fromLocalFile(QFINDTESTDATA("../qml/Main.qml")));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto win=qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(win);
        win->resize(760,560);
        auto ctx=qmlContext(win);
        auto popup=ctx->objectForName("channelPopup");
        auto field=ctx->objectForName("channelFromDate");
        auto button=ctx->objectForName("startChannelButton");
        QVERIFY(popup && field && button);
        ctx->objectForName("urlInput")->setProperty("text","https://example.org/channel");
        QVERIFY(QMetaObject::invokeMethod(popup,"open"));
        QTRY_VERIFY(popup->property("opened").toBool());
        QVERIFY(field->property("text").toString().isEmpty());
        field->setProperty("text","01.03.2024");
        const auto previews=qEnvironmentVariable("KADRUNO_PREVIEW_DIR");
        if (!previews.isEmpty()) {
            QTest::qWait(250);
            QVERIFY(win->grabWindow().save(previews+"/channel.png"));
        }
        QVERIFY(QMetaObject::invokeMethod(button,"clicked"));
        QVERIFY(!field->property("enabled").toBool());
        QTRY_VERIFY(!backend.channelScanning());
        QVERIFY(field->property("enabled").toBool());
        QCOMPARE(backend.channelPreview()->count(),1);
        QVERIFY(backend.tasks().isEmpty());
        QVERIFY(QMetaObject::invokeMethod(button,"clicked"));
        QCOMPARE(backend.tasks().size(),1);
        QCOMPARE(backend.tasks().first().toMap().value("url").toString(),QString("https://example.org/short"));
    }
    void playlistDialog() {
        MediaBackend backend;
        ToolInstaller installer;
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("backend",&backend);
        engine.rootContext()->setContextProperty("installer",&installer);
        engine.load(QUrl::fromLocalFile(QFINDTESTDATA("../qml/Main.qml")));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto win=qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(win && QTest::qWaitForWindowExposed(win));
        win->resize(760,560);
        auto ctx=qmlContext(win);
        auto popup=ctx->objectForName("channelPopup");
        auto list=ctx->objectForName("channelList");
        auto button=ctx->objectForName("startChannelButton");
        auto selectAll=ctx->objectForName("channelSelectAll");
        QVERIFY(popup && list && button && selectAll);
        ctx->objectForName("urlInput")->setProperty("text","https://www.youtube.com/playlist?list=PLdemo");
        QVERIFY(QMetaObject::invokeMethod(ctx->objectForName("analyzeButton"),"clicked"));
        QTRY_VERIFY(popup->property("opened").toBool());
        QVERIFY(!backend.analyzing());
        ctx->objectForName("channelQuality")->setProperty("currentIndex",2);
        ctx->objectForName("channelFromDate")->setProperty("text","29.02.2024");
        ctx->objectForName("channelToDate")->setProperty("text","01.03.2024");
        ctx->objectForName("channelStreams")->setProperty("checked",false);
        ctx->objectForName("estimateChannelSize")->setProperty("checked",true);
        QVERIFY(QMetaObject::invokeMethod(button,"clicked"));
        QTRY_VERIFY(!backend.channelScanning());
        QTRY_COMPARE(list->property("count").toInt(),3);
        QVERIFY(waitForFrame(win));
        QVERIFY(backend.tasks().isEmpty());
        QVERIFY(QMetaObject::invokeMethod(selectAll,"clicked"));
        QVERIFY(!button->property("enabled").toBool());
        QVERIFY(QMetaObject::invokeMethod(selectAll,"clicked"));
        QVERIFY(button->property("enabled").toBool());
        list->setProperty("currentIndex",0);
        QVERIFY(waitForFrame(win));
        auto current=[list](){return list->property("currentItem").value<QQuickItem *>();};
        QTRY_VERIFY(current() && current()->isVisible() && current()->width()>200);
        const auto pos=current()->mapToScene(QPointF(175,30)).toPoint();
        QTest::mouseMove(win,pos);
        QTest::mouseClick(win,Qt::LeftButton,Qt::NoModifier,pos);
        QTRY_COMPARE(backend.channelPreview()->selectedCount(),2);
        QCOMPARE(backend.channelPreview()->totalBytes(),5000000);
        QVERIFY(waitForFrame(win));
        const auto previews=qEnvironmentVariable("KADRUNO_PREVIEW_DIR");
        if (!previews.isEmpty()) {
            QTest::qWait(250);
            QVERIFY(win->grabWindow().save(previews+"/playlist.png"));
        }
        QVERIFY(QMetaObject::invokeMethod(button,"clicked"));
        QCOMPARE(backend.tasks().size(),2);
        QCOMPARE(backend.tasks().first().toMap().value("url").toString(),QString("https://example.org/shorts/b"));
        QCOMPARE(backend.tasks().last().toMap().value("url").toString(),QString("https://example.org/c"));
    }
    void largePreviewKeepsSelection() {
        MediaBackend backend;
        backend.setLanguage("en");
        backend.setDarkTheme(false);
        ToolInstaller installer;
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("backend",&backend);
        engine.rootContext()->setContextProperty("installer",&installer);
        engine.load(QUrl::fromLocalFile(QFINDTESTDATA("../qml/Main.qml")));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto win=qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(win && QTest::qWaitForWindowExposed(win));
        auto ctx=qmlContext(win);
        auto popup=ctx->objectForName("channelPopup");
        auto list=ctx->objectForName("channelList");
        QVERIFY(popup && list);
        ChannelPlanResult plan;
        plan.channelName="Science";
        for (int i=0;i<500;++i)
            plan.videos.append(QVariantMap{{"url",QString("https://example.org/%1").arg(i)},
                {"title",QString("Episode %1").arg(i+1)},{"kind","video"},{"duration","00:05:00"}});
        backend.channelPreview()->load(plan,temp.filePath("Science"));
        QVERIFY(QMetaObject::invokeMethod(popup,"open"));
        QTRY_VERIFY(popup->property("opened").toBool());
        QTRY_COMPARE(list->property("count").toInt(),500);
        list->setProperty("currentIndex",0);
        QVERIFY(waitForFrame(win));
        auto current=[list](){return list->property("currentItem").value<QQuickItem *>();};
        QTRY_VERIFY(current() && current()->isVisible() && current()->width()>200);
        const auto pos=current()->mapToScene(QPointF(18,30)).toPoint();
        QTest::mouseMove(win,pos);
        QTest::mouseClick(win,Qt::LeftButton,Qt::NoModifier,pos);
        QTRY_COMPARE(backend.channelPreview()->selectedCount(),499);
        list->setProperty("currentIndex",499);
        QTRY_VERIFY(current() && current()->property("index").toInt()==499 && current()->property("chosen").toBool());
        list->setProperty("currentIndex",0);
        QTRY_VERIFY(current() && current()->property("index").toInt()==0 && !current()->property("chosen").toBool());
        QVERIFY(QMetaObject::invokeMethod(popup,"close"));
        QTRY_COMPARE(backend.channelPreview()->count(),0);
        QVERIFY(backend.tasks().isEmpty());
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
    if (app.arguments().contains("--version")) {
        puts("2026.01.01");
        return 0;
    }
    if (app.arguments().last()=="https://example.org/signin") {
        fputs("ERROR: Sign in to confirm your age",stderr);
        return 1;
    }
    if (app.arguments().contains("--flat-playlist") && app.arguments().last()=="https://example.org/channel") {
        puts(R"({"_type":"playlist","channel":"Example","entries":[
            {"url":"https://example.org/old","upload_date":"20240228"},
            {"url":"https://example.org/boundary","upload_date":"20240229"},
            {"url":"https://example.org/unavailable"},
            {"url":"https://example.org/replay","live_status":"was_live"},
            {"url":"https://example.org/short"},
            {"url":"https://example.org/upcoming","live_status":"is_upcoming"}
        ]})");
        return 0;
    }
    if (app.arguments().contains("--flat-playlist") && app.arguments().last()=="https://example.org/slow-channel") {
        puts(R"({"_type":"playlist","entries":[{"url":"https://example.org/wait"}]})");
        return 0;
    }
    if (app.arguments().contains("--flat-playlist") && app.arguments().last()=="https://www.youtube.com/playlist?list=PLdemo") {
        puts(R"({"_type":"playlist","title":"Road trip","channel":"Author","entries":[
            {"url":"https://example.org/a","title":"Iceland in winter","upload_date":"20240229","duration":180},
            {"url":"https://example.org/shorts/b","title":"Northern lights","duration":40},
            {"url":"https://example.org/c","title":"Coastal roads","upload_date":"20240301","duration":412},
            {"url":"https://example.org/d","title":"Behind the scenes","upload_date":"20240229","live_status":"was_live"},
            {"url":"https://example.org/e","upload_date":"20240302"},
            {"url":"https://example.org/f","upload_date":"20240228"}
        ]})");
        return 0;
    }
    if (app.arguments().contains("--batch-file")) {
        if (!app.arguments().contains("--simulate") || !app.arguments().contains("--no-playlist")) return 2;
        QFile input;
        if (!input.open(stdin,QIODevice::ReadOnly|QIODevice::Text)) return 2;
        const auto urls=input.readAll();
        if (urls=="https://example.org/a\nhttps://example.org/shorts/b\nhttps://example.org/c\n") {
            if (!app.arguments().contains("res:720,fps") || !app.arguments().contains("--format")) return 2;
            puts(R"({"original_url":"https://example.org/shorts/b","upload_date":"20240301","duration":40,"tbr":1000})");
            puts(R"({"webpage_url":"https://example.org/a","filesize_approx":10000000})");
            puts(R"({"original_url":"https://example.org/c"})");
            return 0;
        }
        if (urls=="https://example.org/wait\n") {
            QTimer::singleShot(15000,&app,&QCoreApplication::quit);
            return app.exec();
        }
        const QByteArray remaining="https://example.org/unavailable\nhttps://example.org/replay\n";
        if (urls!=remaining && urls!=remaining+"https://example.org/short\n") return 2;
        puts(R"({"original_url":"https://example.org/replay","release_date":"20230228"})");
        if (urls!=remaining) puts(R"({"original_url":"https://example.org/short","upload_date":"20240301"})");
        return 1; // One unavailable video, other results still apply.
    }
    if (app.arguments().contains("--dump-single-json") && app.arguments().last().startsWith("https://example.org/export")) {
        puts(R"({"title":"Mountains at sunrise","duration":125.5,"thumbnail":"https://example.org/cover.png",
            "subtitles":{"en":[{"name":"English","ext":"vtt"}],"live_chat":[{}],"bad.*":[{}],"empty":[]},
            "automatic_captions":{"en":[{"name":"English","ext":"vtt"}],"ru":[{"name":"Russian","ext":"vtt"}]},
            "formats":[{"format_id":"av","height":720,"ext":"mp4","vcodec":"avc1","acodec":"aac"},
                       {"format_id":"a","ext":"m4a","vcodec":"none","acodec":"aac","abr":128}]})");
        return 0;
    }
    if (app.arguments().contains("--dump-single-json") && app.arguments().last()=="https://example.org/audio") {
        puts(R"({"formats":[{"format_id":"a","ext":"m4a","vcodec":"none","acodec":"aac","abr":128}]})");
        return 0;
    }
    if (app.arguments().contains("--dump-single-json")) {
        puts(R"({"duration":100,"formats":[
            {"format_id":"vLow","height":720,"fps":30,"ext":"mp4","vcodec":"avc1","acodec":"none","vbr":2000},
            {"format_id":"vHigh","height":720,"fps":30,"ext":"mp4","vcodec":"avc1","acodec":"none","vbr":5000},
            {"format_id":"aLow","audio_channels":2,"ext":"m4a","vcodec":"none","acodec":"aac","abr":128,"language":"ru","format_note":"low, original"},
            {"format_id":"aHigh","audio_channels":2,"ext":"m4a","vcodec":"none","acodec":"aac","abr":192,"language":"ru","format_note":"medium, original"},
            {"format_id":"stereoOpus","audio_channels":2,"ext":"webm","vcodec":"none","acodec":"opus","abr":160,"language":"ru","format_note":"original"},
            {"format_id":"mono","audio_channels":1,"ext":"webm","vcodec":"none","acodec":"opus","abr":64,"language":"ru","format_note":"original"},
            {"format_id":"surround","audio_channels":6,"ext":"m4a","vcodec":"none","acodec":"aac","abr":144,"language":"ru","format_note":"original"},
            {"format_id":"two","audio_channels":2,"height":720,"fps":30,"ext":"mp4","vcodec":"av01","acodec":"aac"}
        ]})");
        return 0;
    }
    if (app.arguments().last()=="https://example.org/export-progress") {
        if (!app.arguments().contains("ffmpeg:-progress pipe:1 -nostats")) return 1;
        // Subtitle progress must not finish the clip. Split FFmpeg's timestamp
        // across two writes to exercise the asynchronous line buffer.
        puts("KD_PROGRESS:100.0%|1KiB/s|0|NA|NA");
        puts("total_size=5242880");
        fputs("out_time_us=1000",stdout);
        fflush(stdout);
        QTimer::singleShot(40,&app,[]{
            puts("0000");
            puts("progress=continue");
            puts("KD_PROGRESS:100.0%|1KiB/s|0|NA|NA");
            fflush(stdout);
        });
        QTimer::singleShot(15000,&app,&QCoreApplication::quit);
        return app.exec();
    }
    if (app.arguments().last()=="https://example.org/export-files") {
        const auto args=app.arguments();
        if (!args.contains("--skip-download") || args.contains("--format")) return 1;
        if (args.contains("^ru$")) return 0; // yt-dlp may succeed even with missing tracks.
        const QDir output(args.value(args.indexOf("--paths")+1));
        for (const bool cover:{false,true}) {
            QFile file(output.filePath(cover?"cover.jpg":"captions.en.srt"));
            if (!file.open(QIODevice::NewOnly|QIODevice::WriteOnly)) return 1;
            file.write("fixture");
            file.close();
            const auto paths=QJsonDocument(QJsonArray{file.fileName()}).toJson(QJsonDocument::Compact);
            puts(((cover?"KD_COVER:":"KD_SUB:")+paths).constData());
        }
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
