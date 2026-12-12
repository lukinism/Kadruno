#include <QCoreApplication>
#include "ChannelPlan.hpp"
#include "FormatSelector.hpp"
#include "ThumbnailSelector.hpp"
#include <QJsonArray>
#include <QRegularExpression>
#include <QSet>
#include <QUrl>
#include <functional>

namespace {
bool validWebUrl(const QString &text) {
    const QUrl url(text);
    return url.isValid() && (url.scheme()=="https" || url.scheme()=="http") &&
           !url.host().isEmpty() && url.userInfo().isEmpty();
}
}

QString ChannelPlan::normalizedUrl(const QString &text) {
    QUrl url(text.trimmed());
    if (!validWebUrl(url.toString())) return {};
    const QString host=url.host().toLower();
    if (host=="youtu.be" || host=="www.youtu.be") return {};
    if (host=="youtube.com" || host=="www.youtube.com" || host=="m.youtube.com") {
        const QStringList segments=url.path().split('/',Qt::SkipEmptyParts);
        if (segments.size()<1 ||
            !(segments.at(0).startsWith('@') || segments.at(0)=="channel" ||
              segments.at(0)=="c" || segments.at(0)=="user")) return {};
        if (!segments.at(0).startsWith('@') && segments.size()<2) return {};
        const int rootLength=segments.at(0).startsWith('@')?1:2;
        url.setPath("/"+segments.mid(0,rootLength).join('/'));
        url.setQuery({});
        url.setFragment({});
    }
    return url.toString();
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

ChannelPlanResult ChannelPlan::build(const QJsonObject &info) {
    ChannelPlanResult result;
    if (info.value("_type").toString()!="playlist") {
        result.error=QCoreApplication::translate("UI","Ссылка не содержит список видео канала.");
        return result;
    }
    result.channelName=info.value("channel").toString().trimmed();
    if (result.channelName.isEmpty()) result.channelName=info.value("uploader").toString().trimmed();
    if (result.channelName.isEmpty()) result.channelName=info.value("playlist_uploader").toString().trimmed();
    if (result.channelName.isEmpty()) {
        result.channelName=info.value("title").toString().trimmed();
        result.channelName.remove(QRegularExpression("\\s+-\\s+Videos$",QRegularExpression::CaseInsensitiveOption));
    }
    if (result.channelName.isEmpty()) result.channelName=QStringLiteral("Канал");
    result.folderName=safeFolderName(result.channelName);
    result.channelId=info.value("channel_id").toString();
    QSet<QString> seen;
    std::function<void(const QJsonObject &,int)> collect=[&](const QJsonObject &video,int depth) {
        if (depth>8) {++result.skipped;return;}
        if (video.value("_type").toString()=="playlist") {
            const QString nestedChannelId=video.value("channel_id").toString();
            if (!result.channelId.isEmpty() && !nestedChannelId.isEmpty() && nestedChannelId!=result.channelId) {
                ++result.skipped;return;
            }
            for (const QJsonValue &nested:video.value("entries").toArray())
                collect(nested.toObject(),depth+1);
            return;
        }
        if (video.value("live_status").toString()=="is_live" ||
            video.value("live_status").toString()=="is_upcoming") {++result.skipped;return;}
        QString url=video.value("webpage_url").toString();
        if (!validWebUrl(url)) url=video.value("url").toString();
        if (!validWebUrl(url) && video.value("ie_key").toString().startsWith("Youtube")) {
            const QString id=video.value("id").toString();
            static const QRegularExpression youtubeId("^[A-Za-z0-9_-]{11}$");
            if (youtubeId.match(id).hasMatch()) url="https://www.youtube.com/watch?v="+id;
        }
        if (!validWebUrl(url) || seen.contains(url)) {++result.skipped;return;}
        seen.insert(url);
        QString title=video.value("title").toString().trimmed();
        if (title.isEmpty()) title=url;
        QString thumbnail=ThumbnailSelector::best(video);
        if (thumbnail.isEmpty()) thumbnail=ThumbnailSelector::fromVideoUrl(url);
        QVariantMap item{{"url",url},{"title",title},{"thumbnail",thumbnail}};
        const int duration=video.value("duration").toInt();
        if (duration>0) item.insert("duration",FormatSelector::describeDuration(duration));
        result.videos.append(item);
    };
    for (const QJsonValue &entry:info.value("entries").toArray()) collect(entry.toObject(),0);
    if (result.videos.isEmpty()) result.error=QCoreApplication::translate("UI","В канале не найдено доступных видео.");
    return result;
}
