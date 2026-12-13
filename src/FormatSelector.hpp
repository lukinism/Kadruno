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
    static QString systemLanguage();
    static QVariantList videos(const QJsonObject &info);
    static QVariantList audios(const QJsonObject &info, const QString &preferred=systemLanguage(),
                               bool embedded=false);
    static Selection select(const QJsonObject &info, const QString &videoId,
                            const QString &audioId);
    static QString describeDuration(int seconds);
private:
    static qint64 estimatedBytes(const QJsonObject &format, double duration);
};
