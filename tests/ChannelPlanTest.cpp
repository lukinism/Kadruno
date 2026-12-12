#include <QtTest>
#include <QJsonDocument>
#include "ChannelPlan.hpp"

class ChannelPlanTest: public QObject {
    Q_OBJECT
private slots:
    void normalizesYouTubeChannel();
    void rejectsVideoUrl();
    void plansVideosAndFolder();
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
