#include <QtTest>
#include "FormatSelector.hpp"
#include <QJsonDocument>

class FormatSelectorTest: public QObject {
    Q_OBJECT
private slots:
    void selectsExactAudioId();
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
    const auto tracks=FormatSelector::audios(fixture());
    QCOMPARE(tracks.at(0).toMap().value("originalRussian").toBool(),false);
    QCOMPARE(tracks.at(1).toMap().value("originalRussian").toBool(),true);
}
QTEST_GUILESS_MAIN(FormatSelectorTest)
#include "FormatSelectorTest.moc"
