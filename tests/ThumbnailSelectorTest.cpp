#include <QtTest>
#include <QJsonDocument>
#include "ThumbnailSelector.hpp"

class ThumbnailSelectorTest: public QObject {
    Q_OBJECT
private slots:
    void prefersHighestResolutionJpegOverWebp();
    void restoresOldYouTubeTaskThumbnail();
};

void ThumbnailSelectorTest::prefersHighestResolutionJpegOverWebp() {
    const auto info=QJsonDocument::fromJson(R"({
      "thumbnail":"https://i.ytimg.com/vi_webp/abcdefghijk/maxresdefault.webp",
      "thumbnails":[
        {"url":"https://i.ytimg.com/vi/abcdefghijk/mqdefault.jpg","width":320,"height":180},
        {"url":"https://i.ytimg.com/vi_webp/abcdefghijk/maxresdefault.webp","width":1920,"height":1080},
        {"url":"https://i.ytimg.com/vi/abcdefghijk/maxresdefault.jpg","width":1280,"height":720}
      ]})").object();
    QCOMPARE(ThumbnailSelector::best(info),QString("https://i.ytimg.com/vi/abcdefghijk/maxresdefault.jpg"));
}
void ThumbnailSelectorTest::restoresOldYouTubeTaskThumbnail() {
    QCOMPARE(ThumbnailSelector::fromVideoUrl("https://www.youtube.com/watch?v=dQw4w9WgXcQ"),
             QString("https://i.ytimg.com/vi/dQw4w9WgXcQ/hqdefault.jpg"));
    QVERIFY(ThumbnailSelector::fromVideoUrl("https://notyoutube.com/watch?v=dQw4w9WgXcQ").isEmpty());
}
QTEST_GUILESS_MAIN(ThumbnailSelectorTest)
#include "ThumbnailSelectorTest.moc"
