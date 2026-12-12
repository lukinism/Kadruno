#pragma once
#include <QCoreApplication>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>

namespace Profile {
inline QString databaseName() {
    return QCoreApplication::applicationName()=="MediaFlow" ? "mediaflow.sqlite" : "kadruno.sqlite";
}

inline void initialize() {
    // Keep an existing profile in place, including the managed tool directories.
    for (const auto &name : {QStringLiteral("Kadruno"),QStringLiteral("MediaFlow")}) {
        QCoreApplication::setOrganizationName(name);
        QCoreApplication::setApplicationName(name);
        const auto root=QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        if (QFileInfo::exists(root+"/"+databaseName()) || !QSettings().allKeys().isEmpty()) return;
    }
    QCoreApplication::setOrganizationName("Kadruno");
    QCoreApplication::setApplicationName("Kadruno");
}
}
