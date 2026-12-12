#pragma once
#include <QJsonObject>
#include <QString>

namespace ThumbnailSelector {
QString best(const QJsonObject &info);
QString fromVideoUrl(const QString &url);
}
