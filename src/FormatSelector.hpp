#pragma once
#include <QJsonObject>
#include <QVariantList>
#include <QString>

struct Selection {
    QString videoId;
    QString audioId;
    QString error;
    qint64 estimatedBytes = 0;
};

class FormatSelector {
public:
    static QVariantList videos(const QJsonObject &info);
    static QVariantList audios(const QJsonObject &info);
    static Selection select(const QJsonObject &info, const QString &videoId,
                            const QString &audioId);
    static QString describeDuration(int seconds);
private:
    static qint64 estimatedBytes(const QJsonObject &format, double duration);
};
