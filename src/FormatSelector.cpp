#include <QCoreApplication>
#include "FormatSelector.hpp"
#include <QJsonArray>
#include <QLocale>
#include <QFile>
#include <QJsonDocument>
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
QString codecName(const QString &raw) {
    static const QHash<QString,QString> names={
        {"avc1","H.264"},{"avc3","H.264"},{"avc","H.264"},{"h264","H.264"},
        {"hvc1","H.265"},{"hev1","H.265"},{"hevc","H.265"},{"h265","H.265"},
        {"av01","AV1"},{"vp09","VP9"},{"vp08","VP8"},{"mp4v","MPEG-4"},
        {"mp4a","AAC"},{"opus","Opus"},{"vorbis","Vorbis"},{"ac3","Dolby Digital"},
        {"ac-3","Dolby Digital"},{"ec-3","Dolby Digital Plus"},{"eac3","Dolby Digital Plus"},
        {"none",""},{"unknown",""}
    };
    const auto key=raw.toLower().section('.',0,0);
    if (raw=="mp4a.40.5" || raw=="mp4a.40.29") return "HE-AAC";
    if (raw=="mp4a.40.34") return "MP3";
    if (key.startsWith("pcm_")) return "PCM";
    return names.value(key,key.toUpper());
}

QLocale::Language languageOf(QString tag) {
    return QLocale::codeToLanguage(tag.replace('_','-').section('-',0,0).toLower());
}

QVariantMap trackInfo(const QJsonObject &f, QLocale::Language preferred) {
    static const auto russian=[]{
        QFile file(":/translations/languages_ru.json");
        if (!file.open(QIODevice::ReadOnly)) return QJsonObject{};
        return QJsonDocument::fromJson(file.readAll()).object();
    }();
    const auto tag=value(f,"language").replace('_','-');
    const auto lang=languageOf(tag);
    const bool known=lang!=QLocale::AnyLanguage && lang!=QLocale::C;
    const auto english=known ? QLocale::languageToString(lang) : QString();
    const auto ru=russian.value(QLocale::languageToCode(lang)).toString(english);
    const auto region=tag.section('-',1,1);
    const auto suffix=known && (region.size()==2 || region.size()==4) ? " ("+region+")" : QString();
    const auto note=value(f,"format_note").toLower();
    QString role;
    if (note.contains("descriptive") || note.contains("description") || note.contains("аудиоопис")) role="description";
    else if (note.contains("auto-dub") || note.contains("auto dub") || note.contains("автодуб")) role="auto";
    else if (note.contains("dubbed") || note.contains("дубляж")) role="dub";
    else if (note.contains("original") || note.contains("оригин")) role="original";
    // Retain provider-specific track names, but group bitrate variants together.
    QString name;
    if (!hasVideo(f)) {
        static const QRegularExpression metadata(
            R"(\b(?:low|medium|high|original|dubbed|auto[ -]dubbed|audio description|descriptive|оригинал|дубляж|автодубляж|аудиоописание)\b)",
            QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption);
        static const QRegularExpression edges(R"(^[ ,()\[\]-]+|[ ,()\[\]-]+$)");
        name=value(f,"format_note").remove(metadata).simplified().remove(edges);
        if (name.compare(english,Qt::CaseInsensitive)==0 || name.compare(ru,Qt::CaseInsensitive)==0
            || name.compare(tag,Qt::CaseInsensitive)==0) name.clear();
    }
    return {{"trackName",name},{"language",tag},{"languageEn",english+suffix},{"languageRu",ru+suffix},
            {"preferred",known && lang==preferred},{"role",role},
            {"originalRussian",lang==QLocale::Russian && role=="original"}};
}
}

QString FormatSelector::systemLanguage() {
    const auto locale=QLocale::system();
    return locale.uiLanguages().value(0,locale.name());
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
    const auto preferred=languageOf(systemLanguage());
    QVariantList result;
    const double duration=info.value("duration").toDouble();
    for (const auto &entry: info.value("formats").toArray()) {
        const auto f=entry.toObject();
        if (!hasVideo(f) || value(f,"format_id").isEmpty()) continue;
        const int height=f.value("height").toInt();
        const int fps=qRound(f.value("fps").toDouble());
        const qint64 bytes=estimatedBytes(f,duration);
        auto stream=trackInfo(f,preferred);
        stream.insert(QVariantMap{{"id",value(f,"format_id")},{"height",height},{"fps",fps},
            {"codec",codecName(value(f,"vcodec"))},{"ext",value(f,"ext")},
            {"range",value(f,"dynamic_range")},
            {"bitrate",streamRate(f,true)},{"audioRate",hasAudio(f)?streamRate(f,false):0},
            {"audioCodec",codecName(value(f,"acodec"))},{"channels",f.value("audio_channels").toInt()},
            {"bytes",bytes},{"hasAudio",hasAudio(f)}});
        result.append(stream);
    }
    std::stable_sort(result.begin(),result.end(),[](const QVariant &a,const QVariant &b){
        const auto x=a.toMap(),y=b.toMap();
        if (x.value("height")!=y.value("height")) return x.value("height").toInt()>y.value("height").toInt();
        if (x.value("fps")!=y.value("fps")) return x.value("fps").toInt()>y.value("fps").toInt();
        if (x.value("preferred")!=y.value("preferred")) return x.value("preferred").toBool();
        return x.value("bitrate").toDouble()>y.value("bitrate").toDouble();
    });
    return result;
}

QVariantList FormatSelector::audios(const QJsonObject &info,const QString &preferred,bool embedded) {
    QVariantList result;
    const double duration=info.value("duration").toDouble();
    for (const auto &entry: info.value("formats").toArray()) {
        const auto f=entry.toObject();
        if (!hasAudio(f) || hasVideo(f)!=embedded || value(f,"format_id").isEmpty()) continue;
        const qint64 bytes=estimatedBytes(f,duration);
        auto stream=trackInfo(f,languageOf(preferred));
        stream.insert(QVariantMap{{"id",value(f,"format_id")},{"bitrate",streamRate(f,false)},
            {"container",value(f,"ext")},{"channels",f.value("audio_channels").toInt()},{"codec",codecName(value(f,"acodec"))},{"bytes",bytes}});
        result.append(stream);
    }
    std::stable_sort(result.begin(),result.end(),[](const QVariant &a,const QVariant &b){
        const auto x=a.toMap(),y=b.toMap();
        if (x.value("preferred")!=y.value("preferred")) return x.value("preferred").toBool();
        const auto rank=[](const QVariantMap &track) {
            const auto role=track.value("role").toString();
            if (role=="original") return 0;
            if (role=="description") return 3;
            if (role=="auto") return 2;
            return 1;
        };
        if (rank(x)!=rank(y)) return rank(x)<rank(y);
        return x.value("bitrate").toDouble()>y.value("bitrate").toDouble();
    });
    return result;
}

Selection FormatSelector::select(const QJsonObject &info,const QString &videoId,const QString &audioId) {
    Selection s;
    const auto vs=videos(info),as=audios(info);
    for (const auto &v:vs) if (v.toMap().value("id").toString()==videoId) {
        s.videoId=videoId; s.estimatedBytes=v.toMap().value("bytes").toLongLong(); break;
    }
    if (s.videoId.isEmpty()) { s.error=QCoreApplication::translate("UI","Выбранный видеоформат недоступен."); return s; }
    const auto selectedVideo=std::find_if(vs.begin(),vs.end(),[&](const QVariant &v){return v.toMap().value("id").toString()==videoId;});
    if ((*selectedVideo).toMap().value("hasAudio").toBool()) return s;
    if (audioId.isEmpty()) { s.error=QCoreApplication::translate("UI","Для этого видео выберите аудиодорожку."); return s; }
    for (const auto &a:as) if (a.toMap().value("id").toString()==audioId) {
        s.audioId=audioId; s.estimatedBytes+=a.toMap().value("bytes").toLongLong(); return s;
    }
    s.error=QCoreApplication::translate("UI","Выбранная аудиодорожка недоступна. Загрузка остановлена без замены дорожки.");
    return s;
}

QString FormatSelector::describeDuration(int seconds) {
    if (seconds<0) return {};
    return QStringLiteral("%1:%2:%3").arg(seconds/3600,2,10,QLatin1Char('0'))
        .arg((seconds/60)%60,2,10,QLatin1Char('0')).arg(seconds%60,2,10,QLatin1Char('0'));
}
