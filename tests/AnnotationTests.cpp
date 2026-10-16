#include <QApplication>
#include <QtTest>
#include "../src/AnnotationSession.h"
#include "../src/Capture.h"
class AnnotationTests : public QObject {
    Q_OBJECT
    QVariantMap rect(double x=10,double y=20,double w=100,double h=40){return {{"ax",x},{"ay",y},{"bx",x+w},{"by",y+h},{"mode",0}};}
private slots:
    void sequenceRendering(){
        const QList<int> numbers={1,10,11,20,21,35,36,50,51,100};
        const QStringList expected={"①","⑩","⑪","⑳","㉑","㉟","㊱","㊿","(51)","(100)"};
        const auto font=Capture::sequenceFont(QApplication::font());
        QVERIFY(QFontInfo(font).pixelSize()<QFontInfo(QApplication::font()).pixelSize());
        QFontMetrics metrics(font);
        for(int i=0;i<numbers.size();++i){
            QCOMPARE(Capture::sequenceText(numbers[i]),expected[i]);
            for(const QChar ch:expected[i])QVERIFY2(metrics.inFont(ch),qPrintable(expected[i]));
        }
    }
    void migrationAndUnits(){
        AnnotationSession s;s.begin({800,640},{1000,800},{rect(),rect(200)},true,"HEX");
        QCOMPARE(s.marks().size(),2);QVERIFY(s.dirty());QVERIFY(!s.canUndo());
        auto first=s.marks()[0].toMap();QCOMPARE(first["ax"].toDouble(),10.0);QCOMPARE(first["bx"].toDouble(),110.0);
        s.setUnits(false);QCOMPARE(s.marks()[0].toMap()["ax"],first["ax"]);QVERIFY(!s.marks()[0].toMap()["logical"].toBool());
        s.markExported();QVERIFY(!s.dirty());s.setUnits(true);QVERIFY(s.dirty());s.setUnits(false);QVERIFY(!s.dirty());
    }
    void transactionsAndBranch(){
        AnnotationSession s;s.begin({800,640},{1000,800},{},true,"HEX");
        int id=s.add(rect());QVERIFY(id);auto moved=rect(30);QVERIFY(s.update(id,moved));s.remove(id);QVERIFY(s.marks().isEmpty());
        s.undo();QCOMPARE(s.marks()[0].toMap()["ax"].toDouble(),30.0);s.undo();QCOMPARE(s.marks()[0].toMap()["ax"].toDouble(),10.0);s.undo();QVERIFY(s.marks().isEmpty());
        s.redo();s.redo();s.redo();QVERIFY(s.marks().isEmpty());s.undo();s.add(rect(250));QVERIFY(!s.canRedo());QCOMPARE(s.marks().size(),2);
    }
    void noOpAndInvalidDrafts(){
        AnnotationSession s;s.begin({800,640},{1000,800},{rect()},true,"HEX");auto m=s.marks()[0].toMap();
        s.update(m["id"].toInt(),m);QVERIFY(!s.canUndo());
        QCOMPARE(s.add(rect(0,0,0,20)),0);QCOMPARE(s.add(rect(-10)),0);
        auto bad=rect();bad["ax"]=std::numeric_limits<double>::quiet_NaN();QCOMPARE(s.add(bad),0);QCOMPARE(s.marks().size(),1);
    }
    void exportedStateAndHistory(){
        AnnotationSession s;s.begin({800,640},{1000,800},{},true,"HEX");QVERIFY(!s.dirty());int id=s.add(rect());s.markExported();s.update(id,rect(50));QVERIFY(s.dirty());s.undo();QVERIFY(!s.dirty());QVERIFY(s.canRedo());s.clear();QVERIFY(s.marks().isEmpty());QVERIFY(!s.canUndo());QVERIFY(!s.canRedo());
    }
    void rectangleStyleHistory(){
        AnnotationSession s;s.begin({800,640},{1000,800},{},true,"HEX");
        auto first=rect();first["strokeStyle"]="solid";first["strokeWidth"]=4;first["strokeColor"]="#e02020";
        const int id=s.add(first);QVERIFY(id);s.add(rect(250));s.markExported();
        auto edit=s.marks()[0].toMap();edit["strokeStyle"]="dashed";edit["strokeWidth"]=2;
        QVERIFY(s.update(id,edit));QVERIFY(s.dirty());QVERIFY(!s.marks()[1].toMap().contains("strokeWidth"));
        s.undo();QVERIFY(!s.dirty());QCOMPARE(s.marks()[0].toMap()["strokeWidth"].toInt(),4);
        s.redo();QCOMPARE(s.marks()[0].toMap()["strokeWidth"].toInt(),2);
        QCOMPARE(s.marks()[0].toMap()["ax"].toDouble(),10.0);QCOMPARE(s.marks()[0].toMap()["strokeColor"].toString(),QString("#e02020"));
        edit["strokeWidth"]=0;QVERIFY(!s.update(id,edit));
    }
    void mixedAnnotations(){
        AnnotationSession s;s.begin({800,640},{1000,800},{},true,"HEX");
        auto arrow=rect();arrow["mode"]=3;QVERIFY(s.add(arrow));auto text=rect();text["mode"]=4;text["text"]="按钮偏高\n请对照设计稿";QVERIFY(s.add(text));auto color=rect(100,100,0,0);color["mode"]=5;color["color"]=QColor("#123456");QVERIFY(s.add(color));
        s.setColorFormat("RGB");QCOMPARE(s.marks().last().toMap()["colorFormat"].toString(),QString("RGB"));s.remove(s.marks()[1].toMap()["id"].toInt());s.undo();QCOMPARE(s.marks()[1].toMap()["text"].toString(),QString("按钮偏高\n请对照设计稿"));
    }
    void fullImageAndColorFormatting(){
        SnapshotProvider provider;provider.image=QImage(100,80,QImage::Format_RGB32);provider.image.fill(QColor("#123456"));Capture capture(&provider);
        auto copy=capture.annotatedImage({},false,true);QCOMPARE(copy.size(),QSize(100,80));QCOMPARE(copy.pixelColor(0,0),QColor("#123456"));
        QCOMPARE(capture.colorText(QColor("#123456"),"HEX"),QString("#123456"));QCOMPARE(capture.colorText(QColor("#123456"),"RGB"),QString("RGB(18, 52, 86)"));capture.release();QVERIFY(provider.image.isNull());
    }
};
QTEST_MAIN(AnnotationTests)
#include "AnnotationTests.moc"
