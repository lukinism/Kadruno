#include <QtTest>
#include "FormatSelector.hpp"
#include <QJsonDocument>

class FormatSelectorTest: public QObject {
    Q_OBJECT
private slots:
    void selectsExactAudioId();
    void bitrateAndSize() {
        const auto info=QJsonDocument::fromJson(R"({"duration":100,"formats":[
          {"format_id":"combined","vcodec":"avc1","acodec":"aac","tbr":3128,"abr":128},
          {"format_id":"unknown","vcodec":"avc1","acodec":"aac","tbr":1100},
          {"format_id":"audio","vcodec":"none","acodec":"opus","abr":160}
        ]})").object();
        const auto video=FormatSelector::videos(info);
        QCOMPARE(video.first().toMap().value("bitrate").toDouble(),3000.0);
        QCOMPARE(video.first().toMap().value("audioRate").toDouble(),128.0);
        QCOMPARE(video.last().toMap().value("bitrate").toDouble(),0.0);
        QCOMPARE(FormatSelector::select(info,"combined","audio").estimatedBytes,39100000);
        QCOMPARE(FormatSelector::audios(info).first().toMap().value("bytes").toLongLong(),2000000);
    }
    void systemLanguageComesFirst() {
        const auto info=QJsonDocument::fromJson(R"({"formats":[
          {"format_id":"ru","language":"ru_RU","acodec":"opus","abr":320,"format_note":"original"},
          {"format_id":"unknown","acodec":"opus","abr":400},
          {"format_id":"us","language":"en-US","acodec":"mp4a.40.2","abr":64},
          {"format_id":"uk","language":"eng","acodec":"opus","abr":128},
          {"format_id":"video","vcodec":"avc1.640028","acodec":"none"}
        ]})").object();
        const auto tracks=FormatSelector::audios(info,"en_GB");
        QCOMPARE(tracks.size(),4);
        QCOMPARE(tracks[0].toMap()["id"].toString(),QString("uk"));
        QCOMPARE(tracks[1].toMap()["codec"].toString(),QString("AAC"));
        QCOMPARE(tracks[1].toMap()["languageEn"].toString(),QString("English (US)"));
        QCOMPARE(FormatSelector::audios(info,"rus").first().toMap()["id"].toString(),QString("ru"));
        QCOMPARE(FormatSelector::audios(info,"fr").first().toMap()["id"].toString(),QString("ru"));
        QCOMPARE(FormatSelector::videos(info).first().toMap()["codec"].toString(),QString("H.264"));
    }
    void namedTracks() {
        const auto info=QJsonDocument::fromJson(R"({"formats":[
          {"format_id":"a","language":"en","acodec":"aac","format_note":"medium, English original"},
          {"format_id":"b","language":"en","acodec":"aac","format_note":"low, Director commentary"}
        ]})").object();
        const auto audio=FormatSelector::audios(info,"en");
        QVERIFY(audio[0].toMap()["trackName"].toString().isEmpty());
        QCOMPARE(audio[1].toMap()["trackName"].toString(),QString("Director commentary"));
    }
    void rejectsUnavailableAudio();
    void excludesAudioOnlyFromVideo();
    void marksOnlyExplicitRussianOriginal();
};

static QJsonObject fixture() {
    return QJsonDocument::fromJson(R"({"duration":100,"formats":[
      {"format_id":"v1","height":1080,"fps":60,"vcodec":"av01","acodec":"none","tbr":2000},
      {"format_id":"a-en","vcodec":"none","acodec":"opus","language":"en","format_note":"original","tbr":128},
      {"format_id":"a-ru","vcodec":"none","acodec":"opus","language":"ru","format_note":"original","tbr":128}
    ]})").object();
}
void FormatSelectorTest::selectsExactAudioId() {
    const auto s=FormatSelector::select(fixture(),"v1","a-ru");
    QVERIFY(s.error.isEmpty());QCOMPARE(s.audioId,QString("a-ru"));
    QVERIFY(s.estimatedBytes>0);
}
void FormatSelectorTest::rejectsUnavailableAudio() {
    const auto s=FormatSelector::select(fixture(),"v1","not-here");
    QVERIFY(!s.error.isEmpty());QVERIFY(s.audioId.isEmpty());
}
void FormatSelectorTest::excludesAudioOnlyFromVideo() {
    QCOMPARE(FormatSelector::videos(fixture()).size(),1);
    QCOMPARE(FormatSelector::audios(fixture()).size(),2);
}
void FormatSelectorTest::marksOnlyExplicitRussianOriginal() {
    const auto tracks=FormatSelector::audios(fixture(),"en-US");
    QCOMPARE(tracks.at(0).toMap().value("originalRussian").toBool(),false);
    QCOMPARE(tracks.at(1).toMap().value("originalRussian").toBool(),true);
}
QTEST_GUILESS_MAIN(FormatSelectorTest)
#include "FormatSelectorTest.moc"
