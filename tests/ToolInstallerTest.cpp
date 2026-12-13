#include "Profile.hpp"
#include <QtTest>
#include <QFileInfo>
#include <QSettings>
#include "ToolInstaller.hpp"

class ToolInstallerTest: public QObject {
    Q_OBJECT
private slots:
    void appReleaseVersions() {
        QCoreApplication::setApplicationVersion("0.9.0");
        ToolInstaller i;
        auto check=[&](QString tag,bool draft=false,bool pre=false) {
            const QJsonObject data{{"tag_name",tag},{"draft",draft},{"prerelease",pre}};
            i.compareRelease(i.m_app,QJsonDocument(data).toJson());
            return i.appState();
        };
        QCOMPARE(check("v0.9.0"),QString("current"));
        QCOMPARE(check("0.9"),QString("current"));
        QCOMPARE(check("v0.8.99"),QString("current"));
        QCOMPARE(check("v0.10.0"),QString("update"));
        QCOMPARE(i.appRelease(),QString("v0.10.0"));
        QCOMPARE(check("1.0.0"),QString("update"));
        QCOMPARE(check("v2.0.0",true),QString("unknown"));
        QCOMPARE(check("v2.0.0",false,true),QString("unknown"));
        QCOMPARE(check("v2.0.0-rc.1"),QString("unknown"));
        QCOMPARE(check("bad"),QString("unknown"));
    }
    void networkAppRelease() {
        if (qEnvironmentVariable("KADRUNO_NETWORK_TEST")!="1") QSKIP("Live network test is opt-in");
        QCoreApplication::setApplicationVersion(KADRUNO_VERSION);
        ToolInstaller i;
        i.checkUpdates();
        QTRY_VERIFY_WITH_TIMEOUT(i.appState()!="checking",30000);
        qInfo()<<i.appRelease()<<i.appState();
        QVERIFY(i.appState()=="current" || i.appState()=="update");
    }
    void x86Release();
    void updateStates();
    void networkUpdates();
    void managedChecksums() {
        ToolInstaller i;
        const QByteArray hash(64,'a');
        i.m_yt.path=i.toolRoot()+"/yt-dlp-aaaaaaaaaaaaaaaa/yt-dlp_x86.exe";
        QVERIFY(!i.compareManifest(i.m_yt,hash+"  yt-dlp.exe"));
        QVERIFY(i.compareManifest(i.m_yt,hash+"  yt-dlp_x86.exe"));
        QCOMPARE(i.ytState(),QString("current"));
        QCOMPARE(i.ytRelease(),QString("sha256:")+hash);
        i.m_ff.path=i.toolRoot()+"/ffmpeg-bbbbbbbbbbbbbbbb/bin/ffmpeg.exe";
        QVERIFY(!i.compareManifest(i.m_ff,"invalid"));
        QVERIFY(i.compareManifest(i.m_ff,hash+"  ffmpeg-master-latest-win64-lgpl-shared.zip"));
        QCOMPARE(i.ffState(),QString("update"));
        i.m_ff.path="C:/Tools/ffmpeg.exe";
        QVERIFY(!i.compareManifest(i.m_ff,hash));
    }
    void parsesYtChecksum();
    void parsesFfmpegChecksum();
    void parsesTarOutput();
    void rejectsUnsafeArchivePaths();
    void selectsSharedRuntimeFiles();
    void networkYtDlp();
    void networkFFmpeg();
};

void ToolInstallerTest::x86Release() {
    ToolInstaller i;
    QCOMPARE(i.ytAsset("C:/Test/yt-dlp_X86.exe"),QString("yt-dlp_x86.exe"));
    QCOMPARE(i.ytAsset(""),QString("yt-dlp.exe"));
    i.m_yt.path=i.toolRoot()+"/yt-dlp-aaaaaaaaaaaaaaaa/yt-dlp_x86.exe";
    const QByteArray hash(64,'a');
    const QByteArray release=R"({"assets":[{"name":"yt-dlp.exe","digest":"sha256:)" + QByteArray(64,'b')
        + R"("},{"name":"yt-dlp_x86.exe","digest":"sha256:)" + hash + R"("}]})";
    i.compareRelease(i.m_yt,release);
    QCOMPARE(i.ytState(),QString("current"));
    QCOMPARE(i.ytRelease(),QString("sha256:")+hash);
    i.compareRelease(i.m_yt,"{}");
    QCOMPARE(i.ytState(),QString("unknown"));
}

void ToolInstallerTest::updateStates() {
    ToolInstaller i;
    const QByteArray hash(64,'a');
    const QByteArray release=R"({"assets":[{"name":"ffmpeg-master-latest-win64-lgpl-shared.zip","digest":"sha256:)" + hash + R"("}]})";
    i.m_ff.path=i.toolRoot()+"/ffmpeg-aaaaaaaaaaaaaaaa/bin/ffmpeg.exe";
    i.compareRelease(i.m_ff,release);
    QCOMPARE(i.ffState(),QString("current"));
    i.m_ff.path=i.toolRoot()+"/ffmpeg-bbbbbbbbbbbbbbbb/bin/ffmpeg.exe";
    i.compareRelease(i.m_ff,release);
    QCOMPARE(i.ffState(),QString("update"));
    i.compareRelease(i.m_ff,"{}");
    QCOMPARE(i.ffState(),QString("unknown"));
    QCOMPARE(i.compareVersion(true,"2026.01.01","2026.01.01"),QString("current"));
    QCOMPARE(i.compareVersion(true,"2026.01.01","2026.01.02"),QString("update"));
    QCOMPARE(i.compareVersion(false,"ffmpeg version 2026-03-18-git-abc","2026-03-20"),QString("update"));
    QCOMPARE(i.compareVersion(false,"ffmpeg version 7.1","2026-03-20"),QString("unknown"));
}
void ToolInstallerTest::networkUpdates() {
    if (qEnvironmentVariable("KADRUNO_NETWORK_TEST")!="1") QSKIP("Live network test is opt-in");
    ToolInstaller i;
    const auto path=qEnvironmentVariable("KADRUNO_TEST_TOOLS");
    if (path.isEmpty()) QSKIP("Set KADRUNO_TEST_TOOLS to the tools directory or configured");
    if (path=="configured") {
        Profile::initialize();
        QSettings settings;
        i.setToolPaths(settings.value("ytDlpPath").toString(),settings.value("ffmpegPath").toString());
    } else i.setToolPaths(path+"/yt-dlp.exe",path+"/ffmpeg.exe");
    QTRY_VERIFY_WITH_TIMEOUT(i.ytState()!="checking" && i.ffState()!="checking",45000);
    QTRY_VERIFY_WITH_TIMEOUT(!i.m_ytProbing,20000);
    qInfo()<<i.ytState()<<i.ffState();
    QVERIFY(i.ytState()=="update" || i.ytState()=="current");
    QVERIFY(i.ffState()=="update" || i.ffState()=="current");
}

void ToolInstallerTest::parsesYtChecksum() {
    const QByteArray hash(64,'a');
    QCOMPARE(ToolInstaller::checksumFor(hash+"  yt-dlp.exe\n","yt-dlp.exe"),hash);
    QVERIFY(ToolInstaller::checksumFor(hash+"  another.exe\n","yt-dlp.exe").isEmpty());
}
void ToolInstallerTest::parsesFfmpegChecksum() {
    const QByteArray hash(64,'b');
    const QByteArray manifest=QByteArray(64,'a')+"  other.zip\n"+hash+"  ffmpeg-master-latest-win64-lgpl-shared.zip\n";
    QCOMPARE(ToolInstaller::checksumFor(manifest,"ffmpeg-master-latest-win64-lgpl-shared.zip"),hash);
}
void ToolInstallerTest::parsesTarOutput() {
    const QString root="ffmpeg-master-latest-win64-lgpl-shared/bin/";
    const QStringList files{root+"ffmpeg.exe",root+"ffprobe.exe",root+"avcodec-62.dll"};
    for (const auto &newline : {QStringLiteral("\r\n"),QStringLiteral("\n")}) {
        const auto entries=ToolInstaller::archiveEntries((files.join(newline)+newline).toUtf8());
        QCOMPARE(entries,files);
        QCOMPARE(ToolInstaller::archiveEntry(entries,"ffmpeg.exe"),files[0]);
        QCOMPARE(ToolInstaller::archiveEntry(entries,"ffprobe.exe"),files[1]);
        QCOMPARE(ToolInstaller::archiveRuntimeEntries(entries,files[0]),files);
    }
}
void ToolInstallerTest::rejectsUnsafeArchivePaths() {
    QCOMPARE(ToolInstaller::archiveEntry({"ffmpeg-master-latest-win64-lgpl-shared/bin/ffmpeg.exe"},"ffmpeg.exe"),
             QString("ffmpeg-master-latest-win64-lgpl-shared/bin/ffmpeg.exe"));
    QVERIFY(ToolInstaller::archiveEntry({"../bin/ffmpeg.exe","/bin/ffmpeg.exe"},"ffmpeg.exe").isEmpty());
    QVERIFY(ToolInstaller::archiveEntry({"ffmpeg-master-latest-win64-lgpl-shared/bin/malware.exe"},"ffmpeg.exe").isEmpty());
}
void ToolInstallerTest::selectsSharedRuntimeFiles() {
    const QString root="ffmpeg-master-latest-win64-lgpl-shared/bin/";
    const auto files=ToolInstaller::archiveRuntimeEntries({root+"ffmpeg.exe",root+"ffprobe.exe",
        root+"avcodec-62.dll",root+"../../escape.dll",root+"ffplay.exe"},root+"ffmpeg.exe");
    QCOMPARE(files.size(),3);
    QVERIFY(files.contains(root+"avcodec-62.dll"));
}
void ToolInstallerTest::networkYtDlp() {
    if (qEnvironmentVariable("KADRUNO_NETWORK_TEST")!="1") QSKIP("Live network test is opt-in");
    Profile::initialize();
    ToolInstaller installer;
    QSignalSpy installed(&installer,&ToolInstaller::installed);
    installer.installYtDlp();
    QTRY_VERIFY_WITH_TIMEOUT(!installer.busy(),300000);
    if (installed.isEmpty()) QFAIL(qPrintable(installer.status()));
    const auto path=installed.first().at(1).toString();
    QVERIFY(QFileInfo::exists(path));
}
void ToolInstallerTest::networkFFmpeg() {
    if (qEnvironmentVariable("KADRUNO_NETWORK_TEST")!="1") QSKIP("Live network test is opt-in");
    Profile::initialize();
    ToolInstaller installer;
    QSignalSpy installed(&installer,&ToolInstaller::installed);
    installer.installFFmpeg();
    QTRY_VERIFY_WITH_TIMEOUT(!installer.busy(),1200000);
    if (installed.isEmpty()) QFAIL(qPrintable(installer.status()));
    const auto path=installed.first().at(1).toString();
    QVERIFY(QFileInfo::exists(path));
    QVERIFY(QFileInfo::exists(QFileInfo(path).absolutePath()+"/ffprobe.exe"));
}
QTEST_GUILESS_MAIN(ToolInstallerTest)
#include "ToolInstallerTest.moc"
