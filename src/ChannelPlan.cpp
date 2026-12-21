#include <QCoreApplication>
#include "ChannelPlan.hpp"
#include "FormatSelector.hpp"
#include "ThumbnailSelector.hpp"
#include <QDateTime>
#include <QJsonArray>
#include <QRegularExpression>
#include <QHash>
#include <QTimeZone>
#include <QUrl>
#include <QUrlQuery>
#include <functional>

namespace {
bool validWebUrl(const QString &text) {
    const QUrl url(text);
    return url.isValid() && (url.scheme()=="https" || url.scheme()=="http") &&
           !url.host().isEmpty() && url.userInfo().isEmpty();
}
bool liveOrUpcoming(const QJsonObject &video) {
    const auto status=video.value("live_status").toString();
    return status=="is_live" || status=="is_upcoming" || video.value("is_live").toBool();
}
bool youtube(const QUrl &url) {
    const auto host=url.host().toLower();
    return host=="youtube.com" || host=="www.youtube.com" || host=="m.youtube.com" ||
           host=="music.youtube.com" || host=="youtu.be" || host=="www.youtu.be";
}
QString kindOf(const QJsonObject &video,const QString &path,const QString &fallback) {
    const auto status=video.value("live_status").toString();
    if (status=="was_live" || status=="post_live" || video.value("was_live").toBool() ||
        path.startsWith("/live/")) return "stream";
    if (path.startsWith("/shorts/") || video.value("is_short").toBool()) return "short";
    return fallback;
}
}

QString ChannelPlan::normalizedUrl(const QString &text) {
    QUrl url(text.trimmed());
    if (!validWebUrl(url.toString())) return {};
    if (youtube(url)) {
        const auto list=QUrlQuery(url).queryItemValue("list");
        const bool shortened=url.host().endsWith("youtu.be");
        if (url.path()=="/playlist" || url.path()=="/watch" || shortened ||
            url.path().startsWith("/shorts/") || url.path().startsWith("/live/")) {
            static const QRegularExpression id("^[A-Za-z0-9_-]+$");
            if (!id.match(list).hasMatch()) return {};
            return "https://www.youtube.com/playlist?list="+list;
        }
        const QStringList segments=url.path().split('/',Qt::SkipEmptyParts);
        if (segments.size()<1 ||
            !(segments.at(0).startsWith('@') || segments.at(0)=="channel" ||
              segments.at(0)=="c" || segments.at(0)=="user")) return {};
        if (!segments.at(0).startsWith('@') && segments.size()<2) return {};
        const int rootLength=segments.at(0).startsWith('@')?1:2;
        url.setPath("/"+segments.mid(0,rootLength).join('/'));
        url.setQuery(QString());
        url.setFragment({});
    }
    return url.toString();
}

bool ChannelPlan::isYouTubeCollection(const QString &text) {
    const QUrl url(text.trimmed());
    // Analyze a watch link as a single video unless the user asks for its playlist.
    return youtube(url) && !url.host().endsWith("youtu.be") && url.path()!="/watch" &&
        !url.path().startsWith("/shorts/") && !url.path().startsWith("/live/") &&
        !normalizedUrl(text).isEmpty();
}

QString ChannelPlan::videoKey(const QString &text) {
    const QUrl url(text);
    if (!youtube(url)) return url.toString(QUrl::FullyEncoded);
    QString id;
    if (url.path()=="/watch") id=QUrlQuery(url).queryItemValue("v");
    else if (url.host().endsWith("youtu.be")) id=url.path().section('/',1,1);
    else if (url.path().startsWith("/shorts/") || url.path().startsWith("/live/"))
        id=url.path().section('/',2,2);
    return id.isEmpty() ? url.toString(QUrl::FullyEncoded) : "youtube:"+id;
}

QString ChannelPlan::safeFolderName(const QString &name) {
    QString result=name.normalized(QString::NormalizationForm_C).trimmed();
    result.replace(QRegularExpression("[<>:\"/\\\\|?*\\x00-\\x1f]"),"_");
    result.replace(QRegularExpression("\\s+")," ");
    while (result.endsWith('.') || result.endsWith(' ')) result.chop(1);
    result=result.left(100).trimmed();
    while (result.endsWith('.')) result.chop(1);
    static const QRegularExpression reserved("^(CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])(?:\\..*)?$",
                                             QRegularExpression::CaseInsensitiveOption);
    if (reserved.match(result).hasMatch()) result.prepend('_');
    return result.isEmpty()?QStringLiteral("Канал"):result;
}

QString ChannelPlan::sortForHeight(int height) {
    return height>0 ? "res:"+QString::number(height)+",fps" : "res,fps";
}

QDate ChannelPlan::publicationDate(const QJsonObject &video) {
    if (liveOrUpcoming(video)) return {};
    for (const auto &field:{"upload_date","release_date"}) {
        const auto date=QDate::fromString(video.value(field).toString(),"yyyyMMdd");
        if (date.isValid()) return date;
    }
    for (const auto &field:{"timestamp","release_timestamp"}) {
        const auto seconds=video.value(field).toInteger();
        if (seconds>0 && seconds<=253402300799LL) // Last second of 9999-12-31 UTC
            return QDateTime::fromSecsSinceEpoch(seconds,QTimeZone::UTC).date();
    }
    return {};
}

bool ChannelFilter::acceptsDate(QDate date) const {
    return (!from.isValid() || date>=from) && (!to.isValid() || date<=to);
}

void ChannelPlanResult::filter(const ChannelFilter &criteria,bool final) {
    videos.removeIf([&](const QVariant &entry) {
        const auto item=entry.toMap();
        if (!criteria.kinds.contains(item.value("kind").toString())) {++skipped;return true;}
        const auto date=item.value("published").toDate();
        if (!date.isValid()) {
            if (final && criteria.needsDate()) {++undated;return true;}
            return false;
        }
        if (!criteria.acceptsDate(date)) {++skipped;return true;}
        return false;
    });
}

void ChannelPlan::applyDetails(QVariantMap &item,const QJsonObject &video,bool estimateSize) {
    if (liveOrUpcoming(video) || video.value("availability")=="private") {
        item.remove("kind");
        return;
    }
    const auto path=QUrl(video.value("webpage_url").toString(item.value("url").toString())).path();
    item.insert("kind",kindOf(video,path,item.value("kind").toString()));
    const auto date=publicationDate(video);
    if (date.isValid()) item.insert("published",date);
    const double duration=video.value("duration").toDouble();
    if (duration>0) item.insert("duration",FormatSelector::describeDuration(qRound(duration)));
    if (estimateSize) {
        const auto bytes=FormatSelector::estimatedBytes(video,duration);
        if (bytes>0) item.insert("bytes",bytes);
    }
}

ChannelPlanResult ChannelPlan::build(const QJsonObject &info,bool playlist) {
    ChannelPlanResult result;
    if (info.value("_type").toString()!="playlist") {
        result.error=QCoreApplication::translate("UI","По этой ссылке нет канала или плейлиста.");
        return result;
    }
    playlist=playlist || QUrl(info.value("webpage_url").toString()).path()=="/playlist";
    if (playlist) result.channelName=info.value("title").toString().trimmed();
    if (result.channelName.isEmpty()) result.channelName=info.value("channel").toString().trimmed();
    if (result.channelName.isEmpty()) result.channelName=info.value("uploader").toString().trimmed();
    if (result.channelName.isEmpty()) result.channelName=info.value("playlist_uploader").toString().trimmed();
    if (result.channelName.isEmpty()) {
        result.channelName=info.value("title").toString().trimmed();
        result.channelName.remove(QRegularExpression("\\s+-\\s+Videos$",QRegularExpression::CaseInsensitiveOption));
    }
    if (result.channelName.isEmpty()) result.channelName=QStringLiteral("Канал");
    result.folderName=safeFolderName(result.channelName);
    result.channelId=info.value("channel_id").toString();
    QHash<QString,int> seen;
    std::function<void(const QJsonObject &,int,QString)> collect=[&](const QJsonObject &video,int depth,QString kind) {
        if (depth>8) {++result.skipped;return;}
        if (video.value("_type").toString()=="playlist") {
            const QString nestedChannelId=video.value("channel_id").toString();
            if (!playlist && !result.channelId.isEmpty() && !nestedChannelId.isEmpty() && nestedChannelId!=result.channelId) {
                ++result.skipped;return;
            }
            const auto path=QUrl(video.value("webpage_url").toString()).path();
            const auto title=video.value("title").toString();
            const bool channelTab=!playlist && depth>0;
            if (path.endsWith("/shorts") || (channelTab && title.endsWith(" - Shorts"))) kind="short";
            if (path.endsWith("/streams") || (channelTab && title.endsWith(" - Live"))) kind="stream";
            for (const QJsonValue &nested:video.value("entries").toArray())
                collect(nested.toObject(),depth+1,kind);
            return;
        }
        QString url=video.value("webpage_url").toString();
        if (!validWebUrl(url)) url=video.value("url").toString();
        if (!validWebUrl(url) && video.value("ie_key").toString().startsWith("Youtube")) {
            const QString id=video.value("id").toString();
            static const QRegularExpression youtubeId("^[A-Za-z0-9_-]{11}$");
            if (youtubeId.match(id).hasMatch()) url="https://www.youtube.com/watch?v="+id;
        }
        if (!validWebUrl(url)) {++result.skipped;return;}
        QVariantMap item{{"url",url},{"kind",kind}};
        applyDetails(item,video,false);
        if (!item.contains("kind")) {++result.skipped;return;}
        const auto key=videoKey(url);
        if (seen.contains(key)) {
            auto &previous=result.videos[seen.value(key)];
            auto merged=previous.toMap();
            if (item.value("kind")!="video") merged.insert("kind",item.value("kind"));
            if (item.contains("published")) merged.insert("published",item.value("published"));
            previous=merged;
            ++result.skipped;
            return;
        }
        seen.insert(key,result.videos.size());
        QString title=video.value("title").toString().trimmed();
        if (title.isEmpty()) title=url;
        QString thumbnail=ThumbnailSelector::best(video);
        if (thumbnail.isEmpty()) thumbnail=ThumbnailSelector::fromVideoUrl(url);
        item.insert("title",title);
        item.insert("thumbnail",thumbnail);
        result.videos.append(item);
    };
    collect(info,0,"video");
    if (result.videos.isEmpty()) result.error=QCoreApplication::translate("UI","Нет доступных видео.");
    return result;
}
