#pragma once
#include <QDate>
#include <QJsonObject>
#include <QStringList>
#include <QVariantList>

struct ChannelFilter {
    QDate from, to;
    QStringList kinds{"video","short","stream"};
    bool estimateSize=false;
    bool needsDate() const { return from.isValid() || to.isValid(); }
    bool acceptsDate(QDate date) const;
};

struct ChannelPlanResult {
    QString channelName;
    QString folderName;
    QString channelId;
    QVariantList videos;
    int skipped=0;
    int undated=0;
    QString error;

    void filter(const ChannelFilter &criteria,bool final);
};

namespace ChannelPlan {
QString normalizedUrl(const QString &url);
bool isYouTubeCollection(const QString &url);
QString videoKey(const QString &url);
QString safeFolderName(const QString &name);
QString sortForHeight(int height);
QDate publicationDate(const QJsonObject &video);
void applyDetails(QVariantMap &item,const QJsonObject &video,bool estimateSize);
ChannelPlanResult build(const QJsonObject &info,bool playlist=false);
}
