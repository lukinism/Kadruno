#pragma once
#include <QJsonObject>
#include <QVariantMap>

// Reconstructed from queue data on each attempt. Only validated values may
// become yt-dlp arguments or parts of the output template.
struct ExportPlan {
    QString format, subtitle, subFormat, cover;
    int rate=0, start=0, end=0;
    bool extrasOnly=false;
    QString error;

    static QVariantList tracks(const QJsonObject &info);
    static QVariantMap range(const QString &from,const QString &to,int duration);
    static ExportPlan parse(const QVariantMap &options,bool audio,int duration);
    QString checkSource(const QVariantMap &video) const;
    bool enabled() const;
    bool needsFFmpeg() const;
    QString outputTemplate(bool audio,bool silent) const;
    QStringList arguments(bool audio,bool strip) const;
};
