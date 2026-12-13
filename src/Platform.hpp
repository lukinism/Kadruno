#pragma once
#include <QByteArray>
#include <QFile>
#include <QFileInfo>
#include <QStringList>

namespace Platform {
inline QString executableName(const QString &name) {
#ifdef Q_OS_WIN
    return name+".exe";
#else
    return name;
#endif
}
inline QStringList toolDirectories() {
#ifdef Q_OS_MACOS
    // Finder does not inherit the user's shell PATH.
    return {"/opt/homebrew/bin","/usr/local/bin","/usr/bin","/bin"};
#else
    return {};
#endif
}
inline bool runnable(const QString &path) {
    const QFileInfo file(path);
#ifdef Q_OS_WIN
    return file.isFile();
#else
    return file.isFile() && file.isExecutable();
#endif
}
inline bool prepareExecutable(const QString &path) {
    QFile file(path);
    if (QFileInfo(path).isSymLink() || !file.open(QIODevice::ReadOnly)) return false;
    const auto magic=file.read(4).toHex();
    file.close();
#ifdef Q_OS_MACOS
    // Thin Mach-O and universal binaries, in either byte order.
    if (magic!="cffaedfe" && magic!="feedfacf" && magic!="cafebabe" &&
        magic!="bebafeca" && magic!="cafebabf" && magic!="bfbafeca") return false;
    return file.setPermissions(QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner|
                               QFile::ReadGroup|QFile::ExeGroup|QFile::ReadOther|QFile::ExeOther);
#else
    return magic.startsWith("4d5a");
#endif
}
}
