#include "ThumbnailSelector.hpp"
#include <QJsonArray>
#include <QJsonValue>
#include <QRegularExpression>
#include <QUrl>
#include <QUrlQuery>

namespace {
bool validImageUrl(const QString &value) {
    const QUrl url(value);
    return url.isValid() && (url.scheme()=="https" || url.scheme()=="http") &&
           !url.host().isEmpty() && url.userInfo().isEmpty();
}
bool supportedImage(const QString &value) {
    const QString path=QUrl(value).path().toLower();
    return path.endsWith(".jpg") || path.endsWith(".jpeg") || path.endsWith(".png");
}
}

QString ThumbnailSelector::best(const QJsonObject &info) {
    QString selected;
    qint64 largest=-1;
    for (const QJsonValue &entry:info.value("thumbnails").toArray()) {
        const QJsonObject image=entry.toObject();
        const QString url=image.value("url").toString();
        if (!validImageUrl(url) || !supportedImage(url)) continue;
        const qint64 width=image.value("width").toInteger();
        const qint64 height=image.value("height").toInteger();
        const qint64 area=width*height;
        if (area>largest) { largest=area; selected=url; }
    }
    if (!selected.isEmpty()) return selected;
    const QString primary=info.value("thumbnail").toString();
    return validImageUrl(primary) ? primary : QString();
}

QString ThumbnailSelector::fromVideoUrl(const QString &value) {
    const QUrl url(value);
    const QString host=url.host().toLower();
    QString id;
    if (host=="youtu.be" || host=="www.youtu.be") id=url.path().mid(1).section('/',0,0);
    else if (host=="youtube.com" || host=="www.youtube.com" || host=="m.youtube.com") {
        if (url.path()=="/watch") id=QUrlQuery(url).queryItemValue("v");
        else if (url.path().startsWith("/shorts/") || url.path().startsWith("/embed/"))
            id=url.path().section('/',2,2);
    }
    static const QRegularExpression validId("^[A-Za-z0-9_-]{11}$");
    if (!validId.match(id).hasMatch()) return {};
    return "https://i.ytimg.com/vi/"+id+"/hqdefault.jpg";
}
