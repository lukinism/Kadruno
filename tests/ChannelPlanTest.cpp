#include <QtTest>
#include <QJsonDocument>
#include "ChannelPlan.hpp"

class ChannelPlanTest: public QObject {
    Q_OBJECT
private slots:
    void normalizesYouTubeChannel();
    void rejectsVideoUrl();
    void normalizesPlaylists();
    void playlistAndVideoTypes();
    void plansVideosAndFolder();
    void filtersDatesInclusively();
    void usesUtcForTimestamps();
    void sanitizesWindowsFolderNames();
    void sortsAroundTargetQuality();
};

void ChannelPlanTest::normalizesYouTubeChannel() {
    QCOMPARE(ChannelPlan::normalizedUrl("https://www.youtube.com/@example"),
             QString("https://www.youtube.com/@example"));
    QCOMPARE(ChannelPlan::normalizedUrl("https://www.youtube.com/channel/UCabc/shorts"),
             QString("https://www.youtube.com/channel/UCabc"));
}
void ChannelPlanTest::rejectsVideoUrl() {
    QVERIFY(ChannelPlan::normalizedUrl("https://www.youtube.com/watch?v=dQw4w9WgXcQ").isEmpty());
    QVERIFY(ChannelPlan::normalizedUrl("https://youtu.be/dQw4w9WgXcQ").isEmpty());
}
void ChannelPlanTest::normalizesPlaylists() {
    const QString playlist="https://www.youtube.com/playlist?list=PLabc-123_";
    for (const auto &url:{playlist,QString("https://m.youtube.com/watch?v=abcdefghijk&list=PLabc-123_&index=2"),
                         QString("https://youtu.be/abcdefghijk?list=PLabc-123_&si=x")})
        QCOMPARE(ChannelPlan::normalizedUrl(url),playlist);
    QVERIFY(ChannelPlan::isYouTubeCollection(playlist));
    QVERIFY(ChannelPlan::isYouTubeCollection("https://www.youtube.com/@example/videos"));
    QVERIFY(!ChannelPlan::isYouTubeCollection("https://www.youtube.com/watch?v=abcdefghijk&list=PLabc"));
    QVERIFY(ChannelPlan::normalizedUrl("https://www.youtube.com/playlist?list=").isEmpty());
    QVERIFY(ChannelPlan::normalizedUrl("https://www.youtube.com/playlist?list=one%26two").isEmpty());
}
void ChannelPlanTest::playlistAndVideoTypes() {
    const auto info=QJsonDocument::fromJson(R"({
        "_type":"playlist","channel":"Author","title":"Playlist / 1","channel_id":"owner",
        "entries":[
          {"url":"https://www.youtube.com/watch?v=shortid0123"},
          {"url":"https://www.youtube.com/shorts/shortid0123"},
          {"url":"https://example.org/very-short-video","duration":12},
          {"_type":"playlist","channel_id":"other","webpage_url":"https://www.youtube.com/@someone/streams",
           "entries":[{"url":"https://example.org/replay"},{"url":"https://example.org/live","live_status":"is_live"}]},
          {"url":"https://example.org/private","availability":"private"},
          {"url":"https://example.org/archived","live_status":"was_live"}
        ]})").object();
    auto plan=ChannelPlan::build(info,true);
    QCOMPARE(plan.channelName,QString("Playlist / 1"));
    QCOMPARE(plan.folderName,QString("Playlist _ 1"));
    QCOMPARE(plan.videos.size(),4);
    QCOMPARE(plan.videos.at(0).toMap().value("kind").toString(),QString("short"));
    QCOMPARE(plan.videos.at(1).toMap().value("kind").toString(),QString("video"));
    ChannelFilter filter;
    filter.kinds={"stream"};
    plan.filter(filter,true);
    QCOMPARE(plan.videos.size(),2);
    QCOMPARE(plan.videos.first().toMap().value("url").toString(),QString("https://example.org/replay"));
    QCOMPARE(ChannelPlan::build(info).channelName,QString("Author"));
}
void ChannelPlanTest::plansVideosAndFolder() {
    const auto info=QJsonDocument::fromJson(R"({
      "_type":"playlist","title":"Rick Astley - Videos","channel":"Rick Astley","channel_id":"UC123",
      "entries":[
        {"_type":"url","id":"dQw4w9WgXcQ","ie_key":"Youtube","url":"https://www.youtube.com/watch?v=dQw4w9WgXcQ","title":"One"},
        {"_type":"playlist","channel_id":"UC123","title":"Rick Astley - Shorts","entries":[
          {"_type":"url","id":"abcdefghijk","ie_key":"Youtube","url":"https://www.youtube.com/watch?v=abcdefghijk","title":"Two"}
        ]},
        {"_type":"url","id":"dQw4w9WgXcQ","ie_key":"Youtube","url":"https://www.youtube.com/watch?v=dQw4w9WgXcQ","title":"Duplicate"},
        {"_type":"url","id":"livevideoid","ie_key":"Youtube","live_status":"is_live","url":"https://www.youtube.com/watch?v=livevideoid"}
      ]})").object();
    const auto plan=ChannelPlan::build(info);
    QVERIFY(plan.error.isEmpty());
    QCOMPARE(plan.channelName,QString("Rick Astley"));
    QCOMPARE(plan.folderName,QString("Rick Astley"));
    QCOMPARE(plan.videos.size(),2);
    QCOMPARE(plan.skipped,2);
    QCOMPARE(plan.videos.at(0).toMap().value("thumbnail").toString(),
             QString("https://i.ytimg.com/vi/dQw4w9WgXcQ/hqdefault.jpg"));
}
void ChannelPlanTest::filtersDatesInclusively() {
    const auto info=QJsonDocument::fromJson(R"({
        "_type":"playlist","entries":[
            {"url":"https://example.org/older","upload_date":"20240228"},
            {"url":"https://example.org/on-date","upload_date":"20240229"},
            {"_type":"playlist","entries":[
                {"url":"https://example.org/newer","release_date":"20240301"},
                {"url":"https://example.org/invalid","upload_date":"20240230"},
                {"url":"https://example.org/missing"},
                {"url":"https://example.org/scheduled","live_status":"is_upcoming","release_date":"20240301"}
            ]}
        ]})").object();
    auto plan=ChannelPlan::build(info);
    plan.filter({QDate(2024,2,29),QDate(2024,3,1)},true);
    QCOMPARE(plan.videos.size(),2);
    QCOMPARE(plan.videos.first().toMap().value("url").toString(),QString("https://example.org/on-date"));
    QCOMPARE(plan.videos.last().toMap().value("url").toString(),QString("https://example.org/newer"));
    QCOMPARE(plan.skipped,2);
    QCOMPARE(plan.undated,2);
    auto until=ChannelPlan::build(info);
    until.filter({{},QDate(2024,2,28)},true);
    QCOMPARE(until.videos.size(),1);
    auto oneDay=ChannelPlan::build(info);
    oneDay.filter({QDate(2024,2,29),QDate(2024,2,29)},true);
    QCOMPARE(oneDay.videos.size(),1);
    QCOMPARE(ChannelPlan::build(info).videos.size(),5);
}
void ChannelPlanTest::usesUtcForTimestamps() {
    QCOMPARE(ChannelPlan::publicationDate({{"timestamp",1709164799}}),QDate(2024,2,28));
    QCOMPARE(ChannelPlan::publicationDate({{"release_timestamp",1709164800}}),QDate(2024,2,29));
    QVERIFY(!ChannelPlan::publicationDate({{"timestamp",QJsonValue::Null}}).isValid());
    QVERIFY(!ChannelPlan::publicationDate({{"live_status","is_live"},{"upload_date","20240229"}}).isValid());
}
void ChannelPlanTest::sanitizesWindowsFolderNames() {
    QCOMPARE(ChannelPlan::safeFolderName("  CON.  "),QString("_CON"));
    QCOMPARE(ChannelPlan::safeFolderName("A/B: C*?"),QString("A_B_ C__"));
    QCOMPARE(ChannelPlan::safeFolderName("..."),QString::fromUtf8("Канал"));
}
void ChannelPlanTest::sortsAroundTargetQuality() {
    QCOMPARE(ChannelPlan::sortForHeight(1080),QString("res:1080,fps"));
    QCOMPARE(ChannelPlan::sortForHeight(0),QString("res,fps"));
}
QTEST_GUILESS_MAIN(ChannelPlanTest)
#include "ChannelPlanTest.moc"
