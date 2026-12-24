#include "ExportPlan.hpp"
#include "FormatSelector.hpp"
#include <QCoreApplication>
#include <QJsonArray>
#include <QRegularExpression>
#include <QStringList>

namespace {
bool languageCode(const QString &code) {
    static const QRegularExpression valid(R"(\A[A-Za-z0-9][A-Za-z0-9_-]{0,62}\z)");
    return code!="live_chat" && valid.match(code).hasMatch();
}

int seconds(const QString &text) {
    const auto parts=text.trimmed().split(':');
    if (parts.size()>3) return -1;
    static const QRegularExpression digits(R"(\A[0-9]{1,7}\z)");
    int total=0;
    for (int i=0;i<parts.size();++i) {
        const auto &part=parts.at(i);
        if (!digits.match(part).hasMatch()) return -1;
        const int n=part.toInt();
        if (i && (part.size()!=2 || n>=60)) return -1;
        // Bound each component before multiplying, including pasted values.
        if (total>9999999/60) return -1;
        total=total*60+n;
    }
    return total;
}
}

QVariantList ExportPlan::tracks(const QJsonObject &info) {
    QVariantList result;
    for (const bool automatic:{false,true}) {
        const auto group=info.value(automatic?"automatic_captions":"subtitles").toObject();
        for (auto it=group.begin();it!=group.end();++it) {
            if (!languageCode(it.key())) continue;
            const auto formats=it.value().toArray();
            if (formats.isEmpty()) continue;
            const QString name=formats.first().toObject().value("name").toString().simplified();
            result.append(QVariantMap{{"value",(automatic?"auto:":"manual:")+it.key()},
                {"name",name.isEmpty() || name==it.key()?it.key():name+" ("+it.key()+")"},
                {"automatic",automatic}});
        }
    }
    return result;
}

QVariantMap ExportPlan::range(const QString &from,const QString &to,int duration) {
    const int first=seconds(from),last=seconds(to);
    QString error;
    if (duration<=0)
        error=QCoreApplication::translate("UI","Для фрагмента нужна запись с известной длительностью.");
    else if (first<0 || last<0)
        error=QCoreApplication::translate("UI","Введите время в секундах, ММ:СС или ЧЧ:ММ:СС.");
    else if (first>=last)
        error=QCoreApplication::translate("UI","Конец фрагмента должен быть позже начала.");
    else if (last>duration)
        error=QCoreApplication::translate("UI","Фрагмент выходит за пределы записи.");
    return {{"error",error},{"start",first},{"end",last},
            {"duration",error.isEmpty()?FormatSelector::describeDuration(last-first):QString()}};
}

ExportPlan ExportPlan::parse(const QVariantMap &options,bool audio,int duration) {
    ExportPlan p;
    p.format=options.value("format").toString();
    p.rate=options.value("rate").toInt();
    p.subtitle=options.value("subtitle").toString();
    p.subFormat=options.value("subFormat").toString();
    p.cover=options.value("cover").toString();
    p.extrasOnly=options.value("extrasOnly").toBool();
    const bool clip=options.value("clip").toBool();
    const QStringList audioFormats={"mp3","m4a","opus","wav","flac"};
    const QStringList videoFormats={"mp4","mkv","webm"};
    const bool validRate=p.rate==0 || (p.format=="mp3" && (p.rate==128 || p.rate==192 || p.rate==256 || p.rate==320));
    const bool validTrack=p.subtitle.isEmpty() ? p.subFormat.isEmpty() :
        (p.subtitle.startsWith("manual:") || p.subtitle.startsWith("auto:")) &&
        languageCode(p.subtitle.section(':',1)) &&
        (p.subFormat=="srt" || p.subFormat=="vtt" || p.subFormat=="original");
    if ((!p.format.isEmpty() && !(audio?audioFormats:videoFormats).contains(p.format)) ||
        !validRate || !validTrack ||
        (!p.cover.isEmpty() && p.cover!="original" && p.cover!="jpg" && p.cover!="png") ||
        (p.extrasOnly && (clip || !p.format.isEmpty() || (p.subtitle.isEmpty() && p.cover.isEmpty())))) {
        p.error=QCoreApplication::translate("UI","Проверьте параметры сохранения.");
        return p;
    }
    if (clip) {
        const auto times=range(options.value("from").toString(),options.value("to").toString(),duration);
        p.error=times.value("error").toString();
        p.start=times.value("start").toInt();
        p.end=times.value("end").toInt();
    }
    return p;
}

QString ExportPlan::checkSource(const QVariantMap &video) const {
    if (!error.isEmpty()) return error;
    if (!cover.isEmpty() && video.value("thumbnail").toString().isEmpty())
        return QCoreApplication::translate("UI","Обложка недоступна для этой ссылки.");
    if (!subtitle.isEmpty()) {
        const auto tracks=video.value("subtitles").toList();
        for (const auto &entry:tracks)
            if (entry.toMap().value("value").toString()==subtitle) return {};
        return QCoreApplication::translate("UI","Выбранные субтитры недоступны. Повторите анализ ссылки.");
    }
    return {};
}

bool ExportPlan::enabled() const {
    return end>0 || !format.isEmpty() || !subtitle.isEmpty() || !cover.isEmpty();
}

bool ExportPlan::needsFFmpeg() const {
    return end>0 || !format.isEmpty() || (!subFormat.isEmpty() && subFormat!="original")
           || (!cover.isEmpty() && cover!="original");
}

QString ExportPlan::outputTemplate(bool audio,bool silent) const {
    QString text="%(title).120B [%(id)s]";
    if (audio) text+=" [audio-%(format_id)s]";
    if (silent) text+=" [silent-%(format_id)s]";
    if (extrasOnly) text+=" [extras]";
    if (end>0) text+=" ["+QString::number(start)+"-"+QString::number(end)+"s]";
    if (!format.isEmpty()) text+=" ["+format+(rate?"-"+QString::number(rate):QString())+"]";
    // A converted sidecar must not consume a previous export in its source
    // format. Give every variant a distinct base shared with its media file.
    if (subtitle.startsWith("auto:")) text+=" [auto]";
    if (!subFormat.isEmpty()) text+=" [sub-"+subFormat+"]";
    if (!cover.isEmpty()) text+=" [cover-"+cover+"]";
    return text+".%(ext)s";
}

QStringList ExportPlan::arguments(bool audio,bool strip) const {
    QStringList args;
    if (extrasOnly) args << "--skip-download";
    if (end>0) {
        // The external downloader only notifies yt-dlp once the section is complete.
        // Let FFmpeg report its output timeline on the same line-based stdout pipe.
        args << "--download-sections" << QString("*%1-%2").arg(start).arg(end) << "--force-keyframes-at-cuts"
             << "--downloader-args" << "ffmpeg:-progress pipe:1 -nostats";
    }
    if (!format.isEmpty()) {
        if (audio) {
            args << "--extract-audio" << "--audio-format" << format;
            if (rate) args << "--audio-quality" << QString::number(rate)+"K";
        } else {
            // --recode-video would silently disable --remux-video. Strip the
            // embedded audio in a separate pass before the requested conversion.
            if (strip) args << "--use-postprocessor" << "FFmpegVideoRemuxer:preferedformat=mkv>mp4/mkv"
                            << "--postprocessor-args" << "VideoRemuxer+ffmpeg_o:-an";
            args << "--recode-video" << format;
        }
    }
    if (!subtitle.isEmpty()) {
        args << (subtitle.startsWith("auto:")?"--write-auto-subs":"--write-subs")
             << "--sub-langs" << "^"+subtitle.section(':',1)+"$"
             << "--print" << "after_video:KD_SUB:%(requested_subtitles.:.filepath)j";
        if (subFormat!="original")
            args << "--sub-format" << (subFormat=="srt"?"srt/vtt/best":"vtt/best") << "--convert-subs" << subFormat;
    }
    if (!cover.isEmpty()) {
        args << "--write-thumbnail" << "--print" << "after_video:KD_COVER:%(thumbnails.:.filepath)j";
        if (cover!="original") args << "--convert-thumbnails" << cover;
    }
    return args;
}
