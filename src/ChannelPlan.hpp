#pragma once
#include <QJsonObject>
#include <QString>
#include <QVariantList>

struct ChannelPlanResult {
    QString channelName;
    QString folderName;
    QString channelId;
    QVariantList videos;
    int skipped=0;
    QString error;
};

namespace ChannelPlan {
QString normalizedUrl(const QString &url);
QString safeFolderName(const QString &name);
QString sortForHeight(int height);
ChannelPlanResult build(const QJsonObject &info);
}
