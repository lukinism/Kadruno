#include "FormatSelector.hpp"
#include <QJsonArray>
#include <QJsonValue>
#include <QRegularExpression>
#include <algorithm>

namespace {
QString value(const QJsonObject &o, const char *key) { return o.value(QLatin1String(key)).toString(); }
bool hasVideo(const QJsonObject &f) { const auto c=value(f,"vcodec"); return !c.isEmpty() && c!="none"; }
bool hasAudio(const QJsonObject &f) { const auto c=value(f,"acodec"); return !c.isEmpty() && c!="none"; }
double streamRate(const QJsonObject &f,bool video) {
    const double rate=f.value(video ? "vbr" : "abr").toDouble();
    if (rate>0) return rate;
    const double total=f.value("tbr").toDouble();
    if (!hasVideo(f) || !hasAudio(f)) return std::max(0.0,total);
    const double other=f.value(video ? "abr" : "vbr").toDouble();
    return other>0 && total>other ? total-other : 0;
}
QString trackName(const QJsonObject &f) {
    QString language=value(f,"language");
    QString note=value(f,"format_note");
    static const QRegularExpression quality("^(?:low|medium|high)(?:\\s*,\\s*|$)",QRegularExpression::CaseInsensitiveOption);
    note.remove(quality);
    if (language.isEmpty()) language=QStringLiteral("Язык не указан");
    return note.isEmpty() ? language : language+QStringLiteral(" · ")+note;
}
}

qint64 FormatSelector::estimatedBytes(const QJsonObject &f, double duration) {
    const auto size=f.value("filesize").toVariant().toLongLong();
    if (size>0) return size;
    const auto approximate=f.value("filesize_approx").toVariant().toLongLong();
    if (approximate>0) return approximate;
    double bitrate=f.value("tbr").toDouble();
    if (bitrate<=0) {
        const double video=hasVideo(f) ? streamRate(f,true) : 0;
        const double audio=hasAudio(f) ? streamRate(f,false) : 0;
        if ((hasVideo(f) && !video) || (hasAudio(f) && !audio)) return 0;
        bitrate=video+audio;
    }
    return bitrate>0 && duration>0 ? qint64(bitrate*1000.0/8.0*duration) : 0;
}

QVariantList FormatSelector::videos(const QJsonObject &info) {
    QVariantList result;
    const double duration=info.value("duration").toDouble();
    for (const auto &entry: info.value("formats").toArray()) {
        const auto f=entry.toObject();
        if (!hasVideo(f) || value(f,"format_id").isEmpty()) continue;
        const int height=f.value("height").toInt();
        const int fps=qRound(f.value("fps").toDouble());
        const qint64 bytes=estimatedBytes(f,duration);
        const QString codec=value(f,"vcodec");
        const QString ext=value(f,"ext");
        const QString label=QStringLiteral("%1p · %2 FPS · %3 · %4%5")
            .arg(height>0?QString::number(height):QStringLiteral("?"))
            .arg(fps>0?QString::number(fps):QStringLiteral("?"),codec,ext,
                 bytes>0?QStringLiteral(" · ~%1 MB").arg(qRound64(bytes/1048576.0)):QString());
        result.append(QVariantMap{{"id",value(f,"format_id")},{"label",label},
            {"height",height},{"fps",fps},{"codec",codec},{"ext",ext},
            {"bitrate",streamRate(f,true)},{"audioRate",hasAudio(f)?streamRate(f,false):0},
            {"audioCodec",value(f,"acodec")},{"language",value(f,"language")},
            {"bytes",bytes},{"hasAudio",hasAudio(f)}});
    }
    std::stable_sort(result.begin(),result.end(),[](const QVariant &a,const QVariant &b){
        const auto x=a.toMap(),y=b.toMap();
        if (x.value("height")!=y.value("height")) return x.value("height").toInt()>y.value("height").toInt();
        if (x.value("fps")!=y.value("fps")) return x.value("fps").toInt()>y.value("fps").toInt();
        return x.value("bitrate").toDouble()>y.value("bitrate").toDouble();
    });
    return result;
}

QVariantList FormatSelector::audios(const QJsonObject &info) {
    QVariantList result;
    const double duration=info.value("duration").toDouble();
    for (const auto &entry: info.value("formats").toArray()) {
        const auto f=entry.toObject();
        if (!hasAudio(f) || hasVideo(f) || value(f,"format_id").isEmpty()) continue;
        const qint64 bytes=estimatedBytes(f,duration);
        const QString language=value(f,"language");
        const QString note=value(f,"format_note").toLower();
        const bool originalRussian=(language.compare("ru",Qt::CaseInsensitive)==0 ||
            language.startsWith("ru-",Qt::CaseInsensitive)) &&
            (note.contains("original") || note.contains(QStringLiteral("оригин")));
        const QString label=QStringLiteral("%1 · %2 · %3%4")
            .arg(trackName(f),value(f,"acodec"),value(f,"format_id"),
                 bytes>0?QStringLiteral(" · ~%1 MB").arg(qRound64(bytes/1048576.0)):QString());
        result.append(QVariantMap{{"id",value(f,"format_id")},{"label",label},
            {"track",trackName(f)},{"bitrate",streamRate(f,false)},{"channels",f.value("audio_channels").toInt()},
            {"language",language},{"codec",value(f,"acodec")},{"bytes",bytes},
            {"note",value(f,"format_note")},{"originalRussian",originalRussian}});
    }
    std::stable_sort(result.begin(),result.end(),[](const QVariant &a,const QVariant &b){
        return a.toMap().value("bitrate").toDouble()>b.toMap().value("bitrate").toDouble();
    });
    return result;
}

Selection FormatSelector::select(const QJsonObject &info,const QString &videoId,const QString &audioId) {
    Selection s;
    const auto vs=videos(info),as=audios(info);
    for (const auto &v:vs) if (v.toMap().value("id").toString()==videoId) {
        s.videoId=videoId; s.estimatedBytes=v.toMap().value("bytes").toLongLong(); break;
    }
    if (s.videoId.isEmpty()) { s.error=QStringLiteral("Выбранный видеоформат недоступен."); return s; }
    const auto selectedVideo=std::find_if(vs.begin(),vs.end(),[&](const QVariant &v){return v.toMap().value("id").toString()==videoId;});
    if ((*selectedVideo).toMap().value("hasAudio").toBool()) return s;
    if (audioId.isEmpty()) { s.error=QStringLiteral("Для этого видео выберите аудиодорожку."); return s; }
    for (const auto &a:as) if (a.toMap().value("id").toString()==audioId) {
        s.audioId=audioId; s.estimatedBytes+=a.toMap().value("bytes").toLongLong(); return s;
    }
    s.error=QStringLiteral("Выбранная аудиодорожка недоступна. Загрузка остановлена без замены дорожки.");
    return s;
}

QString FormatSelector::describeDuration(int seconds) {
    if (seconds<0) return {};
    return QStringLiteral("%1:%2:%3").arg(seconds/3600,2,10,QLatin1Char('0'))
        .arg((seconds/60)%60,2,10,QLatin1Char('0')).arg(seconds%60,2,10,QLatin1Char('0'));
}
