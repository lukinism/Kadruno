#include "Platform.hpp"
#include "Profile.hpp"
#include <QtTest>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>
#include "ToolInstaller.hpp"

namespace {
#ifdef Q_OS_MACOS
#if defined(Q_PROCESSOR_ARM_64)
const QByteArray ffAsset="ffmpeg-darwin-arm64.tar.gz";
#else
const QByteArray ffAsset="ffmpeg-darwin-amd64.tar.gz";
#endif
const QString ytAssetName="yt-dlp_macos";
#else
const QByteArray ffAsset="ffmpeg-master-latest-win64-lgpl-shared.zip";
const QString ytAssetName="yt-dlp_x86.exe";
#endif
}

class ToolInstallerTest: public QObject {
    Q_OBJECT
private slots:
    void initTestCase() {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setOrganizationName("KadrunoTests");
        QCoreApplication::setApplicationName("ToolInstallerTest");
    }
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
    void platformPayloads() {
#ifdef Q_OS_MACOS
        QCOMPARE(ToolInstaller::archiveEntry({"ffmpeg","ffprobe"},"ffmpeg"),QString("ffmpeg"));
        QVERIFY(ToolInstaller::archiveEntry({"../ffmpeg","/ffmpeg","dir/ffmpeg"},"ffmpeg").isEmpty());
        QVERIFY(ToolInstaller::archiveEntry({"ffmpeg","ffmpeg"},"ffmpeg").isEmpty());
        QCOMPARE(ToolInstaller::archiveRuntimeEntries({"ffmpeg","ffprobe","unexpected"},"ffmpeg"),
                 QStringList({"ffmpeg","ffprobe"}));
        QTemporaryDir temp;
        const auto path=temp.filePath("tool");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("MZbad"); file.close();
        QVERIFY(!Platform::prepareExecutable(path));
        QVERIFY(file.open(QIODevice::WriteOnly|QIODevice::Truncate));
        file.write(QByteArray::fromHex("cffaedfe")); file.close();
        QVERIFY(Platform::prepareExecutable(path));
        QVERIFY(QFileInfo(path).isExecutable());
        const auto link=temp.filePath("link");
        QVERIFY(QFile::link(path,link));
        QVERIFY(!Platform::prepareExecutable(link));
#endif
    }
    void x86Release();
    void updateStates();
    void networkUpdates();
    void managedChecksums() {
        ToolInstaller i;
        const QByteArray hash(64,'a');
        i.m_yt.path=i.toolRoot()+"/yt-dlp-aaaaaaaaaaaaaaaa/"+ytAssetName;
        QVERIFY(!i.compareManifest(i.m_yt,hash+"  yt-dlp.exe"));
        QVERIFY(i.compareManifest(i.m_yt,hash+"  "+ytAssetName.toLatin1()));
        QCOMPARE(i.ytState(),QString("current"));
        QCOMPARE(i.ytRelease(),QString("sha256:")+hash);
        i.m_ff.path=i.toolRoot()+"/ffmpeg-bbbbbbbbbbbbbbbb/bin/"+Platform::executableName("ffmpeg");
        QVERIFY(!i.compareManifest(i.m_ff,"invalid"));
        QVERIFY(i.compareManifest(i.m_ff,hash+"  "+ffAsset));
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
#ifdef Q_OS_MACOS
    QCOMPARE(i.ytAsset("/opt/homebrew/bin/yt-dlp"),QString("yt-dlp_macos"));
#else
    QCOMPARE(i.ytAsset("C:/Test/yt-dlp_X86.exe"),QString("yt-dlp_x86.exe"));
    QCOMPARE(i.ytAsset(""),QString("yt-dlp.exe"));
#endif
    i.m_yt.path=i.toolRoot()+"/yt-dlp-aaaaaaaaaaaaaaaa/"+ytAssetName;
    const QByteArray hash(64,'a');
    const QByteArray release=R"({"assets":[{"name":"yt-dlp.exe","digest":"sha256:)" + QByteArray(64,'b')
        + R"("},{"name":")" + ytAssetName.toLatin1() + R"(","digest":"sha256:)" + hash + R"("}]})";
    i.compareRelease(i.m_yt,release);
    QCOMPARE(i.ytState(),QString("current"));
    QCOMPARE(i.ytRelease(),QString("sha256:")+hash);
    i.compareRelease(i.m_yt,"{}");
    QCOMPARE(i.ytState(),QString("unknown"));
}

void ToolInstallerTest::updateStates() {
    ToolInstaller i;
    const QByteArray hash(64,'a');
    const QByteArray release=R"({"assets":[{"name":")"+ffAsset+R"(","digest":"sha256:)" + hash + R"("}]})";
    i.m_ff.path=i.toolRoot()+"/ffmpeg-aaaaaaaaaaaaaaaa/bin/"+Platform::executableName("ffmpeg");
    i.compareRelease(i.m_ff,release);
    QCOMPARE(i.ffState(),QString("current"));
    i.m_ff.path=i.toolRoot()+"/ffmpeg-bbbbbbbbbbbbbbbb/bin/"+Platform::executableName("ffmpeg");
    i.compareRelease(i.m_ff,release);
    QCOMPARE(i.ffState(),QString("update"));
    i.compareRelease(i.m_ff,"{}");
    QCOMPARE(i.ffState(),QString("unknown"));
    QCOMPARE(i.compareVersion(true,"2026.01.01","2026.01.01"),QString("current"));
    QCOMPARE(i.compareVersion(true,"2026.01.01","2026.01.02"),QString("update"));
#ifdef Q_OS_MACOS
    QCOMPARE(i.compareVersion(false,"ffmpeg version 7.1 Copyright","v8.0"),QString("update"));
    QCOMPARE(i.compareVersion(false,"ffmpeg version 8.0 Copyright","v8.0"),QString("current"));
    QCOMPARE(i.compareVersion(false,"ffmpeg version N-123-git","v8.0"),QString("unknown"));
#else
    QCOMPARE(i.compareVersion(false,"ffmpeg version 2026-03-18-git-abc","2026-03-20"),QString("update"));
#endif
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
    } else i.setToolPaths(path+"/"+Platform::executableName("yt-dlp"),path+"/"+Platform::executableName("ffmpeg"));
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
    ToolInstaller installer;
    QSignalSpy installed(&installer,&ToolInstaller::installed);
    installer.installYtDlp();
    QTRY_VERIFY_WITH_TIMEOUT(!installer.busy(),300000);
    if (installed.isEmpty()) QFAIL(qPrintable(installer.status()));
    const auto path=installed.first().at(1).toString();
    QVERIFY(Platform::runnable(path));
    QTRY_VERIFY_WITH_TIMEOUT(!installer.m_ytProbing,30000);
    QProcess probe;
    probe.start(path,{"--ignore-config","--version"});
    QVERIFY(probe.waitForFinished(30000));
    QCOMPARE(probe.exitCode(),0);
}
void ToolInstallerTest::networkFFmpeg() {
    if (qEnvironmentVariable("KADRUNO_NETWORK_TEST")!="1") QSKIP("Live network test is opt-in");
    ToolInstaller installer;
    QSignalSpy installed(&installer,&ToolInstaller::installed);
    installer.installFFmpeg();
    QTRY_VERIFY_WITH_TIMEOUT(!installer.busy(),1200000);
    if (installed.isEmpty()) QFAIL(qPrintable(installer.status()));
    const auto path=installed.first().at(1).toString();
    QVERIFY(QFileInfo::exists(path));
    const auto ffprobe=QFileInfo(path).absolutePath()+"/"+Platform::executableName("ffprobe");
    for (const auto &tool : {path,ffprobe}) {
        QVERIFY(Platform::runnable(tool));
        QProcess probe;
        probe.start(tool,{"-version"});
        QVERIFY(probe.waitForFinished(30000));
        QCOMPARE(probe.exitCode(),0);
    }
}
QTEST_GUILESS_MAIN(ToolInstallerTest)
#include "ToolInstallerTest.moc"
