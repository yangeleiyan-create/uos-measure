// uos-design: allow-icon-rasterization — test-only resource decode assertion; no application icon rendering replacement.
#include <QApplication>
#include "../src/InspectionToolbar.h"
#include <DFloatingWidget>
#include <DIconTheme>
#include <DSlider>
#include <QComboBox>
#include <QHBoxLayout>
#include <QButtonGroup>
#include <QProcess>
#include "../third_party/deepin-screen-recorder/src/widgets/toolbutton.h"
#include "../third_party/deepin-screen-recorder/src/widgets/savemenumanager.h"
#include <QtTest>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QQuickItem>
#include <QQuickImageProvider>
#include <QTimer>
#include <QScreen>
#include <QJSValue>
#include <DGuiApplicationHelper>
#include <QTranslator>
#include <QQmlExpression>
#include "../src/UserGuide.h"
#include <QToolTip>
#include "../src/AnnotationSession.h"
#include "../src/Capture.h"
#include "../src/PreferenceStore.h"
class Service : public QObject {
 Q_OBJECT
public:
 QString chosenImagePath,requestedSaveDirectory,locationOpened;
 QString openLocationError;
 Q_INVOKABLE QString openImageLocation(QString path){locationOpened=path;return openLocationError;}
 Q_INVOKABLE QString savedImageMessage(QString path){return "已保存至 "+path;}
 Q_INVOKABLE QString chooseImageFile(QQuickWindow*,QString directory,QString){requestedSaveDirectory=directory;return chosenImagePath;}
 Q_INVOKABLE void chooseRectangleColor(QQuickWindow*,QColor,int){}
 bool pickingCursor=false;
 Q_INVOKABLE void setCanvasCursor(QQuickItem *item,bool picking,int shape){pickingCursor=picking;item->setCursor(QCursor(static_cast<Qt::CursorShape>(shape)));}
 Q_PROPERTY(bool colorDialogVisible READ colorDialogVisible NOTIFY colorDialogVisibleChanged)
 bool colorVisible=false;
 bool colorDialogVisible()const{return colorVisible;}
 Q_PROPERTY(bool discardDialogVisible MEMBER discardVisible NOTIFY discardDialogVisibleChanged)
 Q_PROPERTY(bool applicationMenuVisible READ applicationMenuVisible CONSTANT)
 Q_PROPERTY(QVariantMap preferences READ preferences NOTIFY preferencesChanged)
 Q_PROPERTY(QString version READ version CONSTANT)
 Q_PROPERTY(QString helpText READ helpText NOTIFY preferencesChanged)
 Q_PROPERTY(QUrl helpDocumentUrl READ helpDocumentUrl NOTIFY preferencesChanged)
 Q_PROPERTY(bool trayAvailable READ available CONSTANT)
public:
 Service(){connect(Dtk::Gui::DGuiApplicationHelper::instance(),&Dtk::Gui::DGuiApplicationHelper::paletteTypeChanged,this,[this](Dtk::Gui::DGuiApplicationHelper::ColorType type){if(p["theme"].toInt()!=int(type))set("theme",int(type));});}
 QVariantMap p=PreferenceStore::defaults();
 QString version()const{return "0.1.0";}
 bool discardVisible=false;
 Q_INVOKABLE void confirmDiscard(QQuickWindow*){discardVisible=true;emit discardDialogVisibleChanged();}
 void resolveDiscard(bool value){discardVisible=false;emit discardDialogVisibleChanged();emit discardDecision(value);}
 int settingsRequests=0;
 Q_INVOKABLE void showSettings(QQuickWindow*){++settingsRequests;}
 Q_INVOKABLE void hideSettings(){}
 int aboutRequests=0;
 Q_INVOKABLE void showAbout(QQuickWindow*){++aboutRequests;}
 bool applicationMenuVisible()const{return false;}
 Q_INVOKABLE void showApplicationMenu(QQuickItem*,const QPointF&){}
 Q_INVOKABLE void closeApplicationMenu(){}
 QString helpText()const{return UserGuide::text(p.value("shortcut").toString());}
 QUrl helpDocumentUrl()const{return UserGuide::document(p.value("shortcut").toString());}
 QVariantMap preferences()const{return p;} bool available()const{return true;}
 Q_INVOKABLE bool background()const{return true;}
 Q_INVOKABLE bool closeToTray()const{return true;}
 Q_INVOKABLE bool set(QString key,QVariant value){p[key]=value;if(key=="theme")Dtk::Gui::DGuiApplicationHelper::instance()->setPaletteType(static_cast<Dtk::Gui::DGuiApplicationHelper::ColorType>(value.toInt()));emit preferencesChanged();return true;}
 Q_INVOKABLE void defaults(){}
signals:void colorDialogVisibleChanged();void discardDialogVisibleChanged();void rectangleColorSelected(int,QColor);void discardDecision(bool);void quitRequested();void saveFailed(QString);void preferencesChanged();void measureRequested();void settingsRequested();void showRequested();void helpRequested();void aboutRequested();
};
class ShortcutStub:public QObject {
 Q_OBJECT
 Q_PROPERTY(QString status READ status CONSTANT)
public:bool recording=false;Q_INVOKABLE void setRecording(bool value,QString){recording=value;}int remembered=0,restored=0;Q_INVOKABLE void rememberFocus(){++remembered;}
 QString status()const{return "isolated test";}
 Q_INVOKABLE void restoreFocus(){++restored;}
signals:void activated();
};
class Provider:public QQuickImageProvider {
public:Provider():QQuickImageProvider(QQuickImageProvider::Image){}
 QImage requestImage(const QString&,QSize *size,const QSize&)override{QImage im(800,800,QImage::Format_RGB32);im.fill(Qt::gray);if(size)*size=im.size();return im;}
};
class CaptureStub:public QObject {
 Q_OBJECT
 Q_PROPERTY(QRect geometry READ geometry NOTIFY ready)
 Q_PROPERTY(QSize pixels READ pixels NOTIFY ready)
 Q_PROPERTY(QRect availableGeometry READ availableGeometry NOTIFY ready)
 Q_PROPERTY(bool testMode READ testMode CONSTANT)
public:int captures=0;bool exportSuccess=true;QRect geometry()const{return QGuiApplication::primaryScreen()->geometry();}QRect availableGeometry()const{return QGuiApplication::primaryScreen()->availableGeometry();}QSize pixels()const{return geometry().size();}bool testMode()const{return false;}
 Q_INVOKABLE void finish(){}
 Q_INVOKABLE void release(){}
 Q_INVOKABLE int defaultFontPixels(){return 14;}
 Q_INVOKABLE QColor sample(double,double){return QColor("#123456");}
 Q_INVOKABLE QString colorText(QColor c,QString format){return format=="HEX"?c.name().toUpper():QString("RGB(%1, %2, %3)").arg(c.red()).arg(c.green()).arg(c.blue());}
 Q_INVOKABLE QString inspectionText(QVariantMap m){if(m["mode"].toInt()==4)return m["text"].toString();if(m["mode"].toInt()==5)return colorText(m["color"].value<QColor>(),m["colorFormat"].toString());return measure(m["ax"].toDouble(),m["ay"].toDouble(),m["bx"].toDouble(),m["by"].toDouble(),m["mode"].toInt(),true);}
 Q_INVOKABLE QString saveInspection(QString,QVariantList marks,bool){if(exportSuccess)copiedMarks=marks;return exportSuccess?QString():QString("测试写入失败");}
 Q_INVOKABLE bool copyInspection(QVariantList marks,bool){if(exportSuccess)copiedMarks=marks;return exportSuccess;}
 Q_INVOKABLE QVariantList annotationLabels(QVariantList marks,int,int,QFont font){if(marks.isEmpty())return {};return {QVariantMap{{"x",100},{"y",70},{"width",200},{"height",28},{"text","宽 100 px × 高 50 px"},{"badge","①"},{"badgeSize",14},{"badgeFont",font}}};}
 Q_INVOKABLE void begin(){++captures;QTimer::singleShot(0,this,[this]{emit ready();emit captured("image://snapshot/1");});}
 Q_INVOKABLE QString measure(double ax,double ay,double bx,double by,int mode,bool){return mode==0?QString("宽 %1 px × 高 %2 px").arg(qRound(qAbs(bx-ax))).arg(qRound(qAbs(by-ay))):QString("%1间距 %2 px").arg(mode==1?"水平":"垂直").arg(qRound(mode==1?qAbs(bx-ax):qAbs(by-ay)));}
 QString copied;
 Q_INVOKABLE bool copy(QString value){if(exportSuccess)copied=value;return exportSuccess;}
 QVariantList copiedMarks;
 Q_INVOKABLE bool copyAnnotated(QVariantList marks,bool){if(exportSuccess)copiedMarks=marks;return exportSuccess;}
signals:void ready();void captured(QString);void failed(QString);
};
class Review:public QObject {
 Q_OBJECT
 AnnotationSession annotations;Service service;ShortcutStub shortcut;CaptureStub capture;InspectionToolbar toolbar;QQmlApplicationEngine engine;
 QObject *root=nullptr;QQuickWindow *overlay=nullptr;
 QQuickItem *findVisual(QQuickItem *parent,const QString &name){if(parent->objectName()==name)return parent;for(auto item:parent->childItems())if(auto found=findVisual(item,name))return found;return nullptr;}
 void drag(QPoint a,QPoint b){
    // Native X11 motion is queued; deliver it before releasing the grab.
    QTest::qWait(50);QTest::mouseMove(overlay,a);QTest::qWait(30);
    QTest::mousePress(overlay,Qt::LeftButton,{},a);QTest::qWait(30);
    QTest::mouseMove(overlay,b,20);QTest::qWait(50);
    QTest::mouseRelease(overlay,Qt::LeftButton,{},b);QTest::qWait(30);
 }
 void start(int mode){service.set("mode",mode);QMetaObject::invokeMethod(root,"startMeasurement",Q_ARG(QVariant,QVariant(false)));QTest::qWait(80);for(auto w:QGuiApplication::allWindows())if(w->title()=="UOS 测量覆盖层")overlay=qobject_cast<QQuickWindow*>(w);}
private slots:
 void initTestCase(){engine.rootContext()->setContextProperty("inspectionToolbar",&toolbar);engine.rootContext()->setContextProperty("annotations",&annotations);engine.addImageProvider("snapshot",new Provider);engine.rootContext()->setContextProperty("appService",&service);engine.rootContext()->setContextProperty("desktopShortcut",&shortcut);engine.rootContext()->setContextProperty("capture",&capture);engine.load(QUrl::fromLocalFile(QStringLiteral(TEST_SOURCE_DIR)+"/qml/Main.qml"));QVERIFY(!engine.rootObjects().isEmpty());root=engine.rootObjects().first();}
 void init(){service.set("theme",qEnvironmentVariableIsSet("MEASURE_TEST_DARK")?2:1);service.set("autoMagnifier",true);capture.exportSuccess=true;start(0);QVERIFY(overlay);QVERIFY(QTest::qWaitForWindowActive(overlay));QTest::qWait(80);QTest::mouseMove(overlay,{10,10});QMetaObject::invokeMethod(overlay,"clearHover");}
 void cleanup(){QTest::qWait(200);QMetaObject::invokeMethod(overlay,"leave");for(auto window:QGuiApplication::allWindows())if(window!=qobject_cast<QWindow*>(root)&&window->type()!=Qt::Popup)window->hide();}
 void nativeHeaderInactiveIcons(){
    QMetaObject::invokeMethod(overlay,"leave");auto window=qobject_cast<QQuickWindow*>(root);QVERIFY(window);window->show();QTest::qWait(100);
    QQmlExpression buttons(QQmlEngine::contextForObject(root),root,"titleBar.nativeWindowButtons");auto list=buttons.evaluate().value<QJSValue>();QVERIFY(!buttons.hasError());QCOMPARE(list.property("length").toInt(),3);
    QQuickWindow other;other.resize(200,100);other.show();other.requestActivate();QTest::qWait(100);
    for(int i=0;i<3;++i){auto button=qobject_cast<QQuickItem*>(list.property(i).toQObject());QVERIFY(button);QTest::mouseMove(window,button->mapToScene(QPointF(button->width()/2,button->height()/2)).toPoint());auto icon=button->property("contentItem").value<QQuickItem*>();QVERIFY(icon);if(!window->isActive())QCOMPARE(icon->property("mode").toInt(),0);}
 }
 void mainHasNoMeasurementModeSelector(){
    auto window=qobject_cast<QQuickWindow*>(root);QVERIFY(window);
    QVERIFY(!findVisual(window->contentItem(),"measurementMode"));
 }
 void measurementMenuFollowsThemeChanges(){
    QQmlExpression expression(QQmlEngine::contextForObject(overlay),overlay,"context");auto menu=expression.evaluate().value<QObject*>();QVERIFY(menu);
    for(int theme:{2,1,2,1}){
        service.set("theme",theme);QTest::qWait(150);QTest::mouseClick(overlay,Qt::RightButton,{},QPoint(400,200));QTest::qWait(150);QVERIFY(menu->property("visible").toBool());
        auto loader=menu->property("background").value<QObject*>();QVERIFY(loader);auto panel=qobject_cast<QQuickItem*>(loader->property("item").value<QObject*>());QVERIFY(panel);
        auto shot=overlay->grabWindow();auto point=panel->mapToScene(QPointF(12,12))*overlay->devicePixelRatio();auto color=shot.pixelColor(point.toPoint());
        const QString directory=qEnvironmentVariable("MEASURE_TEST_ARTIFACTS");if(!directory.isEmpty()){QDir().mkpath(directory);shot.save(directory+QString("/context-theme-%1.png").arg(theme));}
        QVERIFY(theme==1?color.lightness()>128:color.lightness()<128);QMetaObject::invokeMethod(menu,"close");QTest::qWait(50);
    }
 }
 void compactMeasurementMenu(){
    QQmlExpression expression(QQmlEngine::contextForObject(overlay),overlay,"context");auto menu=expression.evaluate().value<QObject*>();QVERIFY(menu);
    auto item=[&](int index){QQmlExpression e(QQmlEngine::contextForObject(menu),menu,QString("itemAt(%1)").arg(index));return qobject_cast<QQuickItem*>(e.evaluate().value<QObject*>());};
    QTest::mouseClick(overlay,Qt::RightButton,{},QPoint(400,200));QTest::qWait(100);QCOMPARE(menu->property("count").toInt(),5);QCOMPARE(item(0)->property("text").toString(),QString("添加标注"));QMetaObject::invokeMethod(menu,"close");
    drag({100,100},{250,200});QTest::mouseClick(overlay,Qt::RightButton,{},QPoint(400,200));QTest::qWait(100);QCOMPARE(menu->property("count").toInt(),8);
    for(int i=0;i<menu->property("count").toInt();++i){auto text=item(i)->property("text").toString();QVERIFY(!text.contains("间距"));QVERIFY(text!="测量模式");}
    QMetaObject::invokeMethod(menu,"close");QMetaObject::invokeMethod(overlay,"continueInspection");
    for(int tool:{0,1,4,5,6})QVERIFY(toolbar.widget()->findChild<ToolButton*>("inspectionTool"+QString::number(tool)));
    QVERIFY(!toolbar.widget()->findChild<ToolButton*>("inspectionTool2"));QVERIFY(!toolbar.widget()->findChild<ToolButton*>("inspectionTool3"));
 }
 void multipleMeasurementsViaMenu(){
    service.set("autoMagnifier",false);capture.copiedMarks.clear();
    QQmlExpression expression(QQmlEngine::contextForObject(overlay),overlay,"context");auto menu=expression.evaluate().value<QObject*>();QVERIFY(menu);
    auto clickAction=[&](const QString &label){
        QTest::mouseClick(overlay,Qt::RightButton,{},QPoint(450,200));QTest::qWait(100);
        for(int i=0;i<menu->property("count").toInt();++i){QQmlExpression e(QQmlEngine::contextForObject(menu),menu,QString("itemAt(%1)").arg(i));auto item=qobject_cast<QQuickItem*>(e.evaluate().value<QObject*>());if(item && item->property("text").toString()==label){QTest::mouseClick(overlay,Qt::LeftButton,{},item->mapToScene(QPointF(item->width()/2,item->height()/2)).toPoint());QTest::qWait(100);return true;}}
        return false;
    };
    auto count=[&]{return overlay->property("savedMarks").value<QJSValue>().toVariant().toList().size();};
    drag({100,100},{200,150});QVERIFY(clickAction("保留当前标注，继续测量"));QCOMPARE(count(),1);QVERIFY(!overlay->property("hasResult").toBool());
    drag({250,250},{350,300});QVERIFY(clickAction("保留当前标注，继续测量"));QCOMPARE(count(),2);
    QVERIFY(clickAction("撤销上一条标注"));QCOMPARE(count(),1);
    drag({250,250},{350,300});QVERIFY(clickAction("保留当前标注，继续测量"));
    drag({400,400},{500,450});QVERIFY(clickAction("重新测量当前选框"));QCOMPARE(count(),2);QVERIFY(!overlay->property("hasResult").toBool());
    drag({400,400},{500,450});QVERIFY(clickAction("复制标注截图"));QCOMPARE(capture.copiedMarks.size(),3);QVERIFY(!overlay->isVisible());
 }
 void compactLauncher(){
    QMetaObject::invokeMethod(overlay,"leave");auto window=qobject_cast<QQuickWindow*>(root);QVERIFY(window);window->showNormal();QTest::qWait(100);
    QVERIFY(!window->flags().testFlag(Qt::WindowMaximizeButtonHint));QCOMPARE(window->minimumSize(),window->maximumSize());
    auto maximize=findVisual(window->contentItem(),"maxOrWindedBtn");QVERIFY(maximize);QVERIFY(!maximize->isVisible());
    auto minimize=findVisual(window->contentItem(),"minimizeBtn");QVERIFY(minimize);QVERIFY(window->flags().testFlag(Qt::WindowMinimizeButtonHint));if(QGuiApplication::platformName()!="offscreen")QVERIFY(minimize->isVisible());
    const QSize before=window->size();QTest::mouseDClick(window,Qt::LeftButton,{},QPoint(100,20));QTest::qWait(100);QCOMPARE(window->size(),before);QVERIFY(window->visibility()!=QWindow::Maximized);
    root->setProperty("message",QString("这是较长的测量提示，需要自动换行并完整显示。").repeated(5));QTest::qWait(100);QCOMPARE(window->minimumSize(),window->maximumSize());QVERIFY(window->minimumHeight()>before.height());
    root->setProperty("message",QString());QTest::qWait(100);QCOMPARE(window->minimumSize(),before);
 }
 void adjustmentCursors(){
    service.set("autoMagnifier",false);drag({100,200},{300,400});auto pointer=findVisual(overlay->contentItem(),"measurementPointer");QVERIFY(pointer);
    const QList<QPair<QPoint,Qt::CursorShape>> cases={{{100,300},Qt::SizeHorCursor},{{200,200},Qt::SizeVerCursor},{{100,200},Qt::SizeFDiagCursor},{{300,200},Qt::SizeBDiagCursor},{{200,300},Qt::SizeAllCursor},{{400,450},Qt::CrossCursor}};
    for(const auto &entry:cases){QTest::mouseMove(overlay,entry.first);QCOMPARE(pointer->property("cursorShape").toInt(),int(entry.second));}
    QTest::mousePress(overlay,Qt::LeftButton,{},QPoint(100,200));QTest::mouseMove(overlay,{350,180},20);QCOMPARE(pointer->property("cursorShape").toInt(),int(Qt::SizeBDiagCursor));QTest::mouseRelease(overlay,Qt::LeftButton,{},QPoint(350,180));
    QCOMPARE(overlay->property("ax").toDouble(),350.0);QCOMPARE(overlay->property("ay").toDouble(),180.0);
    for(int mode:{1,2}){QMetaObject::invokeMethod(overlay,"leave");start(mode);drag({100,200},mode==1?QPoint(300,200):QPoint(100,400));QTest::mouseMove(overlay,{100,200});QCOMPARE(pointer->property("cursorShape").toInt(),int(mode==1?Qt::SizeHorCursor:Qt::SizeVerCursor));}
 }
 void directCopyValue(){
    service.set("autoMagnifier",false);capture.copied.clear();drag({100,200},{300,400});auto button=findVisual(overlay->contentItem(),"copyValueButton");QVERIFY(button);QVERIFY(button->isVisible());
    const QString directory=qEnvironmentVariable("MEASURE_TEST_ARTIFACTS");if(!directory.isEmpty()){QDir().mkpath(directory);QVERIFY(overlay->grabWindow().save(directory+(qEnvironmentVariableIsSet("MEASURE_TEST_DARK")?"/dark-copy.png":"/light-copy.png")));}
    const QString expected=overlay->property("result").toString();QTest::mouseClick(overlay,Qt::LeftButton,{},button->mapToScene(QPointF(button->width()/2,button->height()/2)).toPoint());
    QCOMPARE(capture.copied,expected);QVERIFY(!overlay->isVisible());
 }
 void rectangle(){drag({100,100},{200,150});QCOMPARE(overlay->property("result").toString(),QString("宽 100 px × 高 50 px"));}
 void reverseRectangle(){drag({200,150},{100,100});QCOMPARE(overlay->property("result").toString(),QString("宽 100 px × 高 50 px"));}
 void horizontal(){service.set("mode",1);drag({100,100},{200,150});QCOMPARE(overlay->property("result").toString(),QString("水平间距 100 px"));QCOMPARE(overlay->property("ay").toDouble(),overlay->property("by").toDouble());}
 void vertical(){service.set("mode",2);drag({100,100},{200,150});QCOMPARE(overlay->property("result").toString(),QString("垂直间距 50 px"));QCOMPARE(overlay->property("ax").toDouble(),overlay->property("bx").toDouble());}
 void emptyHorizontal(){service.set("mode",1);drag({100,100},{100,150});QVERIFY(!overlay->property("hasResult").toBool());}
 void emptyVertical(){service.set("mode",2);drag({100,100},{200,100});QVERIFY(!overlay->property("hasResult").toBool());}
 void hoverShowsWithoutPress(){QTest::mouseMove(overlay,{300,300});QVERIFY(!overlay->property("lensVisible").toBool());QTest::qWait(300);QVERIFY(overlay->property("lensVisible").toBool());QVERIFY(!overlay->property("hasResult").toBool());}
 void smallMovementKeepsLens(){QTest::mouseMove(overlay,{300,300});QTest::qWait(300);QTest::mouseMove(overlay,{301,301},20);QVERIFY(overlay->property("lensVisible").toBool());}
 void rapidMovementHidesLens(){QTest::mouseMove(overlay,{300,300});QTest::qWait(300);QTest::mouseMove(overlay,{400,400});QVERIFY(!overlay->property("lensVisible").toBool());QTest::qWait(300);QVERIFY(overlay->property("lensVisible").toBool());}
 void resultOnlyMagnifiesBoundary(){drag({100,100},{200,150});QVERIFY(!overlay->property("lensVisible").toBool());QTest::mouseMove(overlay,{300,300});QTest::qWait(300);QVERIFY(!overlay->property("lensVisible").toBool());QTest::mouseMove(overlay,{100,120});QTest::qWait(300);QVERIFY(overlay->property("lensVisible").toBool());}
 void disabledAutoLensDoesNotAffectMeasurement(){service.set("autoMagnifier",false);QTest::mouseMove(overlay,{300,300});QTest::qWait(300);QVERIFY(!overlay->property("lensVisible").toBool());drag({100,100},{200,150});QVERIFY(!overlay->property("lensVisible").toBool());QCOMPARE(overlay->property("result").toString(),QString("宽 100 px × 高 50 px"));}
 void pendingHoverCancelledOnExit(){QTest::mouseMove(overlay,{300,300});QMetaObject::invokeMethod(overlay,"leave");QTest::qWait(300);QVERIFY(!overlay->property("hoverZoom").toBool());}
 void magnifierLifecycle(){QTest::mousePress(overlay,Qt::LeftButton,{},QPoint(100,100));QVERIFY(overlay->property("dragging").toBool());QVERIFY(overlay->property("lensVisible").toBool());QTest::mouseMove(overlay,{200,150},20);QTest::mouseRelease(overlay,Qt::LeftButton,{},QPoint(200,150));QVERIFY(!overlay->property("dragging").toBool());QVERIFY(!overlay->property("lensVisible").toBool());}
 void acceptedShortcutRecordsOnce(){QMetaObject::invokeMethod(overlay,"leave");const int before=shortcut.remembered;QMetaObject::invokeMethod(root,"startMeasurement",Q_ARG(QVariant,QVariant(true)));QMetaObject::invokeMethod(root,"startMeasurement",Q_ARG(QVariant,QVariant(true)));QTest::qWait(80);QCOMPARE(shortcut.remembered,before+1);QMetaObject::invokeMethod(root,"startMeasurement",Q_ARG(QVariant,QVariant(true)));QCOMPARE(shortcut.remembered,before+1);const int restored=shortcut.restored;QMetaObject::invokeMethod(overlay,"leave");QCOMPARE(shortcut.restored,restored+1);}
 void trayRecordsNewTarget(){QMetaObject::invokeMethod(overlay,"leave");const int before=shortcut.remembered;emit service.measureRequested();QTest::qWait(80);QCOMPARE(shortcut.remembered,before+1);}
 void captureFailureRecovers(){emit capture.failed("test failure");QVERIFY(!overlay->isVisible());QVERIFY(!root->property("preparing").toBool());QCOMPARE(root->property("message").toString(),QString("test failure"));}
 void nudgeAndKeep(){drag({100,100},{200,150});QTest::mouseClick(overlay,Qt::LeftButton,{},QPoint(200,150));QMetaObject::invokeMethod(overlay,"nudge",Q_ARG(QVariant,QVariant(1)),Q_ARG(QVariant,QVariant(0)));QCOMPARE(overlay->property("result").toString(),QString("宽 101 px × 高 50 px"));QMetaObject::invokeMethod(overlay,"keep");QVERIFY(!overlay->property("hasResult").toBool());QCOMPARE(overlay->property("savedMarks").value<QJSValue>().toVariant().toList().size(),1);}
 void magnifierTracksAdjustedBoundary(){
    drag({100,200},{300,400});QTest::mousePress(overlay,Qt::LeftButton,{},QPoint(200,300));QTest::mouseMove(overlay,{220,320},20);QVERIFY(!overlay->property("lensVisible").toBool());QTest::mouseRelease(overlay,Qt::LeftButton,{},QPoint(220,320));
    // Grab near, but not exactly on, a corner: magnify the corner rather than the hit-area offset.
    QTest::mousePress(overlay,Qt::LeftButton,{},QPoint(124,224));QCOMPARE(overlay->property("samplePoint").toPointF(),QPointF(120,220));QVERIFY(overlay->property("lensVisible").toBool());QTest::mouseRelease(overlay,Qt::LeftButton,{},QPoint(124,224));
    QTest::mousePress(overlay,Qt::LeftButton,{},QPoint(124,300));QCOMPARE(overlay->property("samplePoint").toPointF(),QPointF(120,300));QTest::mouseRelease(overlay,Qt::LeftButton,{},QPoint(124,300));
    QMetaObject::invokeMethod(overlay,"nudge",Q_ARG(QVariant,QVariant(1)),Q_ARG(QVariant,QVariant(0)));QCOMPARE(overlay->property("samplePoint").toPointF(),QPointF(121,300));
    QMetaObject::invokeMethod(overlay,"leave");start(1);QTest::mousePress(overlay,Qt::LeftButton,{},QPoint(100,200));QTest::mouseMove(overlay,{300,350},20);QCOMPARE(overlay->property("samplePoint").toPointF(),QPointF(300,200));QTest::mouseRelease(overlay,Qt::LeftButton,{},QPoint(300,350));
 }
 void endpointUsesActiveAccent(){QCOMPARE(overlay->property("handleColor").value<QColor>(),Dtk::Gui::DGuiApplicationHelper::instance()->applicationPalette().color(QPalette::Active,QPalette::Highlight));}
 void moveRectangle(){drag({100,100},{200,150});drag({150,125},{170,145});QCOMPARE(overlay->property("ax").toDouble(),120.0);QCOMPARE(overlay->property("ay").toDouble(),120.0);QCOMPARE(overlay->property("result").toString(),QString("宽 100 px × 高 50 px"));}
 void endpointPixelAlignment(){
    service.set("autoMagnifier",false);
    for(int offset=0;offset<4;++offset){
        QMetaObject::invokeMethod(overlay,"resetMeasurement");drag({100+offset,100+offset},{250,250});QTest::mouseClick(overlay,Qt::LeftButton,{},QPoint(100+offset,100+offset));QTest::mouseMove(overlay,{400,400});QTest::qWait(80);
        auto focus=findVisual(overlay->contentItem(),"measurementSelectionFocus");QVERIFY(focus->isVisible());auto shot=overlay->grabWindow();const QPoint center=(focus->mapToScene(QPointF(focus->width()/2,focus->height()/2))*overlay->devicePixelRatio()).toPoint();const QColor accent=overlay->property("handleColor").value<QColor>();
        auto gaps=[&](bool vertical){QList<QPair<int,int>> runs;bool previous=false;for(int d=-20;d<=20;++d){auto color=shot.pixelColor(center+ (vertical?QPoint(0,d):QPoint(d,0)));bool blue=qAbs(color.hsvHue()-accent.hsvHue())<3 && color.hsvSaturation()>accent.hsvSaturation()/2;if(blue&&!previous)runs.append({d,d});if(blue)runs.last().second=d;previous=blue;}return runs;};
        auto horizontal=gaps(false),vertical=gaps(true);QCOMPARE(horizontal.size(),3);QCOMPARE(vertical.size(),3);
        const int left=horizontal[1].first-horizontal[0].second-1,right=horizontal[2].first-horizontal[1].second-1,top=vertical[1].first-vertical[0].second-1,bottom=vertical[2].first-vertical[1].second-1;
        QCOMPARE(left,right);QCOMPARE(top,bottom);QCOMPARE(left,top);
        const QString directory=qEnvironmentVariable("MEASURE_TEST_ARTIFACTS");if(!directory.isEmpty()){QDir().mkpath(directory);shot.save(directory+(qEnvironmentVariableIsSet("MEASURE_TEST_DARK")?"/endpoint-dark.png":"/endpoint-light.png"));}
    }
 }
 void newMeasurementWaitsForSelection(){
    for(int mode:{0,1,2}){
        start(mode);drag({100,100},{250,200});QCOMPARE(overlay->property("operation").toString(),QString("none"));
        const QString before=overlay->property("result").toString();
        for(const QPoint delta:{QPoint(-1,0),QPoint(1,0),QPoint(0,-1),QPoint(0,1)})QMetaObject::invokeMethod(overlay,"nudge",Q_ARG(QVariant,QVariant(delta.x())),Q_ARG(QVariant,QVariant(delta.y())));
        QCOMPARE(overlay->property("result").toString(),before);QCOMPARE(overlay->property("ax").toDouble(),100.0);QCOMPARE(overlay->property("ay").toDouble(),100.0);
        QTest::mouseClick(overlay,Qt::LeftButton,{},QPoint(100,100));QVERIFY(overlay->property("operation").toString()!="none");
        drag({400,400},{550,500});QCOMPARE(overlay->property("operation").toString(),QString("none"));QVERIFY(!findVisual(overlay->contentItem(),"measurementSelectionFocus")->isVisible());
    }
 }
 void selectionFocusAndMovement(){
    service.set("autoMagnifier",false);drag({100,100},{200,150});
    auto focus=findVisual(overlay->contentItem(),"measurementSelectionFocus");auto edge=findVisual(overlay->contentItem(),"measurementSelectedEdge");QVERIFY(focus);QVERIFY(edge);
    QCOMPARE(overlay->property("operation").toString(),QString("none"));QVERIFY(!focus->isVisible());QVERIFY(!edge->isVisible());
    QTest::mouseMove(overlay,{150,125});QVERIFY(!focus->isVisible());
    QMetaObject::invokeMethod(overlay,"nudge",Q_ARG(QVariant,QVariant(0)),Q_ARG(QVariant,QVariant(-1)));QCOMPARE(overlay->property("ay").toDouble(),100.0);QCOMPARE(overlay->property("by").toDouble(),150.0);
    QTest::mouseClick(overlay,Qt::LeftButton,{},QPoint(150,125));QCOMPARE(overlay->property("operation").toString(),QString("move"));QVERIFY(focus->isVisible());QCOMPARE(focus->width(),100.0);
    QMetaObject::invokeMethod(overlay,"nudge",Q_ARG(QVariant,QVariant(0)),Q_ARG(QVariant,QVariant(-1)));QCOMPARE(overlay->property("ay").toDouble(),99.0);QCOMPARE(overlay->property("by").toDouble(),149.0);QCOMPARE(overlay->property("result").toString(),QString("宽 100 px × 高 50 px"));
    QTest::mouseClick(overlay,Qt::LeftButton,{},QPoint(100,99));QCOMPARE(focus->width(),overlay->property("paintedHandleSize").toDouble());QTest::mouseMove(overlay,{350,350});QVERIFY(focus->isVisible());
    QMetaObject::invokeMethod(overlay,"nudge",Q_ARG(QVariant,QVariant(-1)),Q_ARG(QVariant,QVariant(-1)));QCOMPARE(overlay->property("ax").toDouble(),99.0);QCOMPARE(overlay->property("ay").toDouble(),98.0);QCOMPARE(overlay->property("bx").toDouble(),200.0);QCOMPARE(overlay->property("by").toDouble(),149.0);
    QTest::mouseClick(overlay,Qt::LeftButton,{},QPoint(150,98));QVERIFY(edge->isVisible());QVERIFY(!focus->isVisible());QMetaObject::invokeMethod(overlay,"nudge",Q_ARG(QVariant,QVariant(1)),Q_ARG(QVariant,QVariant(0)));QCOMPARE(overlay->property("ax").toDouble(),99.0);
    QMetaObject::invokeMethod(overlay,"nudge",Q_ARG(QVariant,QVariant(0)),Q_ARG(QVariant,QVariant(1)));QCOMPARE(overlay->property("ay").toDouble(),99.0);
    QTest::mouseClick(overlay,Qt::LeftButton,{},QPoint(150,125));QVERIFY(focus->isVisible());QVERIFY(!edge->isVisible());
    const QString directory=qEnvironmentVariable("MEASURE_TEST_ARTIFACTS");if(!directory.isEmpty()){QDir().mkpath(directory);overlay->grabWindow().save(directory+(qEnvironmentVariableIsSet("MEASURE_TEST_DARK")?"/selection-dark.png":"/selection-light.png"));}
    QMetaObject::invokeMethod(overlay,"nudge",Q_ARG(QVariant,QVariant(-1000)),Q_ARG(QVariant,QVariant(-1000)));QCOMPARE(overlay->property("ax").toDouble(),0.0);QCOMPARE(overlay->property("ay").toDouble(),0.0);QCOMPARE(overlay->property("bx").toDouble(),101.0);QCOMPARE(overlay->property("by").toDouble(),50.0);
    QMetaObject::invokeMethod(overlay,"keep");QVERIFY(!focus->isVisible());QVERIFY(!edge->isVisible());
 }
 void bottomLeftCornerNudgesCorrectAxes(){drag({100,100},{200,150});drag({100,150},{90,160});QMetaObject::invokeMethod(overlay,"nudge",Q_ARG(QVariant,QVariant(1)),Q_ARG(QVariant,QVariant(1)));QCOMPARE(overlay->property("ax").toDouble(),91.0);QCOMPARE(overlay->property("ay").toDouble(),100.0);QCOMPARE(overlay->property("by").toDouble(),161.0);}
 void settingsCanOpenDuringMeasurement(){const int before=service.settingsRequests;QMetaObject::invokeMethod(root,"openSettings");QVERIFY(!overlay->isVisible());QCOMPARE(service.settingsRequests,before+1);}
 void failedExportPreservesSession(){drag({100,100},{200,150});capture.exportSuccess=false;QMetaObject::invokeMethod(overlay,"copyImage");QVERIFY(overlay->isVisible());QVERIFY(overlay->property("hasResult").toBool());QVERIFY(!overlay->property("exportError").toString().isEmpty());}
 void helpAndAboutDoNotInterruptMeasurement(){const int before=service.aboutRequests;drag({100,100},{200,150});QMetaObject::invokeMethod(root,"openHelp");QMetaObject::invokeMethod(root,"openAbout");QCOMPARE(service.aboutRequests,before);QVERIFY(overlay->isVisible());QVERIFY(overlay->property("hasResult").toBool());}
 void nativeHelpAndAboutOpen(){QMetaObject::invokeMethod(overlay,"leave");QMetaObject::invokeMethod(root,"openHelp");bool help=false;for(auto window:QGuiApplication::allWindows())if(window->objectName()=="helpWindow")help=window->isVisible();QVERIFY(help);const int before=service.aboutRequests;QMetaObject::invokeMethod(root,"openAbout");QCOMPARE(service.aboutRequests,before+1);}
 void visualScenes(){
    const QString directory=qEnvironmentVariable("MEASURE_TEST_ARTIFACTS");if(directory.isEmpty())return;
    QDir().mkpath(directory);const QString theme=qEnvironmentVariableIsSet("MEASURE_TEST_DARK")?"dark":"light";
    QTest::mouseMove(overlay,{300,300});QTest::qWait(300);QVERIFY(overlay->property("lensVisible").toBool());QVERIFY(overlay->grabWindow().save(directory+"/"+theme+"-hover-lens.png"));
    drag({100,100},{200,150});QMetaObject::invokeMethod(overlay,"keep");QTest::qWait(100);QVERIFY(overlay->grabWindow().save(directory+"/"+theme+"-measurement.png"));
    QMetaObject::invokeMethod(overlay,"leave");auto mainWindow=qobject_cast<QQuickWindow*>(root);QVERIFY(mainWindow);mainWindow->resize(420,230);mainWindow->show();QTest::qWait(100);QVERIFY(mainWindow->grabWindow().save(directory+"/"+theme+"-main.png"));

    for(const QString &kind:{QString("helpWindow")}){
        QMetaObject::invokeMethod(root,kind=="helpWindow"?"openHelp":"openAbout");QTest::qWait(100);
        for(auto window:QGuiApplication::allWindows())if(window->objectName()==kind){auto quick=qobject_cast<QQuickWindow*>(window);QVERIFY(quick);QVERIFY(quick->isVisible());QVERIFY(quick->grabWindow().save(directory+"/"+theme+"-"+kind+".png"));window->hide();}
    }

 }
 void upstreamWidgetToolbarIntegration(){
    const int captures=capture.captures;
    drag({100,100},{200,150});QMetaObject::invokeMethod(overlay,"continueInspection");QTest::qWait(100);
    auto bar=toolbar.widget();QVERIFY(bar->isVisible());QVERIFY(overlay->screen()->availableGeometry().contains(bar->geometry()));
    auto arrow=bar->findChild<ToolButton*>("inspectionTool4");auto copy=bar->findChild<ToolButton*>("copyInspectionImage");QVERIFY(arrow);QVERIFY(copy);
    auto click=[&](ToolButton *button){
        if(qEnvironmentVariableIsSet("MEASURE_NATIVE_TOOLBAR_PROBE")){
            auto point=button->mapToGlobal(button->rect().center());const auto dpr=overlay->devicePixelRatio();
            QCOMPARE(QProcess::execute("xdotool",{"mousemove",QString::number(qRound(point.x()*dpr)),QString::number(qRound(point.y()*dpr)),"click","1"}),0);
        }else QTest::mouseClick(button,Qt::LeftButton);
        QTest::qWait(100);
    };
    click(arrow);QCOMPARE(overlay->property("tool").toInt(),4);QVERIFY(arrow->isChecked());
    drag({300,100},{400,150});QCOMPARE(annotations.marks().size(),2);QCOMPARE(overlay->property("selectedId").toInt(),0);
    const auto marks=annotations.marks();click(copy);QCOMPARE(capture.copiedMarks,marks);QVERIFY(!copy->isDown());QVERIFY(overlay->isVisible());QVERIFY(annotations.canUndo());QCOMPARE(capture.captures,captures);
    QVERIFY(QApplication::overrideCursor()==nullptr);
    for(int i=0;i<10;++i){QEnterEvent enter(QPointF(1,1),QPointF(1,1),QPointF(1,1));QApplication::sendEvent(arrow,&enter);QEvent leave(QEvent::Leave);QApplication::sendEvent(arrow,&leave);}
    QVERIFY(QApplication::overrideCursor()==nullptr);
    const auto directory=qEnvironmentVariable("MEASURE_TEST_ARTIFACTS");
    if(!directory.isEmpty()){QDir().mkpath(directory);const QString theme=qEnvironmentVariableIsSet("MEASURE_TEST_DARK")?"dark":"light";QVERIFY(bar->grab().save(directory+"/production-toolbar-"+theme+".png"));if(qEnvironmentVariableIsSet("MEASURE_NATIVE_TOOLBAR_PROBE"))QVERIFY(overlay->screen()->grabWindow(0).save(directory+"/production-integration-"+theme+".png"));}
 }
 void nativeToolbarTooltips(){
    if(!qEnvironmentVariableIsSet("MEASURE_NATIVE_TOOLBAR_PROBE"))QSKIP("Requires native X11 pointer events");
    QMetaObject::invokeMethod(overlay,"continueInspection");QTest::qWait(150);
    auto bar=toolbar.widget();auto button=bar->findChild<ToolButton*>("inspectionTool5");QVERIFY(button);
    const auto dpr=overlay->devicePixelRatio();auto move=[&](QPoint p){QCOMPARE(QProcess::execute("xdotool",{"mousemove",QString::number(qRound(p.x()*dpr)),QString::number(qRound(p.y()*dpr))}),0);};
    move(button->mapToGlobal(button->rect().center()));QTRY_VERIFY_WITH_TIMEOUT(QToolTip::isVisible(),3000);QCOMPARE(QToolTip::text(),QString("文字"));
    const auto dir=qEnvironmentVariable("MEASURE_TEST_ARTIFACTS");if(!dir.isEmpty()){QDir().mkpath(dir);QVERIFY(overlay->screen()->grabWindow(0).save(dir+"/tooltip-"+(qEnvironmentVariableIsSet("MEASURE_TEST_DARK")?"dark":"light")+".png"));}
    move(overlay->position()+QPoint(20,20));QTRY_VERIFY_WITH_TIMEOUT(!QToolTip::isVisible(),3000);
    QVERIFY(overlay->isVisible());
 }
 void nativeToolbarProperties(){
    QMetaObject::invokeMethod(overlay,"continueInspection");QTest::qWait(100);
    auto bar=toolbar.widget();
    auto properties=toolbar.propertyWidget();QVERIFY(properties);
    QVERIFY(properties->isWindow());QVERIFY(!QRect(properties->mapToGlobal(properties->contentsRect().topLeft()),properties->contentsRect().size()).intersects(QRect(bar->mapToGlobal(bar->contentsRect().topLeft()),bar->contentsRect().size())));
    QMetaObject::invokeMethod(overlay,"chooseTool",Q_ARG(QVariant,QVariant(0)));QTest::qWait(60);
    QVERIFY(!properties->isVisible());const int compactHeight=bar->height();const int top=bar->y();
    QMetaObject::invokeMethod(overlay,"chooseTool",Q_ARG(QVariant,QVariant(1)));QTest::qWait(60);
    QVERIFY(properties->isVisible());QCOMPARE(bar->height(),compactHeight);QVERIFY(!QRect(properties->mapToGlobal(properties->contentsRect().topLeft()),properties->contentsRect().size()).intersects(QRect(bar->mapToGlobal(bar->contentsRect().topLeft()),bar->contentsRect().size())));QVERIFY(overlay->screen()->availableGeometry().contains(properties->geometry()));QCOMPARE(bar->y(),top);
    auto click=[&](const QString &name){auto b=bar->findChild<ToolButton*>(name);if(!b)b=toolbar.propertyWidget()->findChild<ToolButton*>(name);QVERIFY(b);QVERIFY(b->isVisible());QTest::mouseClick(b,Qt::LeftButton);QTest::qWait(40);};
    auto save=[&](const QString &name){const auto dir=qEnvironmentVariable("MEASURE_TEST_ARTIFACTS");if(!dir.isEmpty()){QDir().mkpath(dir);QTest::qWait(80);QVERIFY(bar->grab().save(dir+"/"+name+(qEnvironmentVariableIsSet("MEASURE_TEST_DARK")?"-dark.png":"-light.png")));QVERIFY(properties->grab().save(dir+"/"+name+"-strip"+(qEnvironmentVariableIsSet("MEASURE_TEST_DARK")?"-dark.png":"-light.png")));}};
    click("inspectionTool1");click("Red_button");click("strokeWidth4");
    auto line=toolbar.propertyWidget()->findChild<QComboBox*>("rectangleLineStyle");QVERIFY(line);line->setCurrentIndex(0);QMetaObject::invokeMethod(line,"activated",Q_ARG(int,0));
    drag({100,100},{200,150});auto m=annotations.marks().last().toMap();QCOMPARE(m["strokeWidth"].toInt(),4);QCOMPARE(m["strokeColor"].value<QColor>(),QColor("#F82A2A"));QCOMPARE(m["strokeStyle"].toString(),QString("solid"));save("rectangle-properties");
    auto imageUnit=root->findChild<QObject*>("imageMeasurementUnit");auto logicalUnit=root->findChild<QObject*>("logicalMeasurementUnit");
    QVERIFY(imageUnit);QVERIFY(logicalUnit);
    const auto beforeUnits=annotations.marks().last().toMap();
    QMetaObject::invokeMethod(imageUnit,"triggered");QVERIFY(!service.p["logical"].toBool());QVERIFY(!annotations.marks().last().toMap()["logical"].toBool());
    QCOMPARE(annotations.marks().last().toMap()["ax"],beforeUnits["ax"]);
    QMetaObject::invokeMethod(logicalUnit,"triggered");QVERIFY(service.p["logical"].toBool());QVERIFY(annotations.marks().last().toMap()["logical"].toBool());
    click("inspectionTool0");QTest::mouseClick(overlay,Qt::LeftButton,{},QPoint(150,125));QTest::qWait(50);QVERIFY(overlay->property("selectedId").toInt());click("strokeWidth2");QCOMPARE(annotations.marks().last().toMap()["strokeWidth"].toInt(),2);
    click("undo");QCOMPARE(annotations.marks().last().toMap()["strokeWidth"].toInt(),4);
    click("inspectionTool4");click("Blue_button");click("strokeWidth4");drag({300,100},{400,150});m=annotations.marks().last().toMap();QCOMPARE(m["mode"].toInt(),3);QCOMPARE(m["strokeWidth"].toInt(),4);QCOMPARE(m["strokeColor"].value<QColor>(),QColor("#0089F7"));save("arrow-properties");
    click("inspectionTool5");auto font=toolbar.propertyWidget()->findChild<Dtk::Widget::DSlider*>("annotationFontSize");QVERIFY(font);font->setValue(4);QTest::qWait(30);click("Red_button");
    QTest::mouseClick(overlay,Qt::LeftButton,{},QPoint(250,220));auto input=findVisual(overlay->contentItem(),"annotationTextInput");QVERIFY(input);QTRY_VERIFY(input->hasActiveFocus());input->setProperty("text",QString("检查间距"));save("text-properties");
    QTest::mouseClick(overlay,Qt::LeftButton,{},QPoint(600,350));m=annotations.marks().last().toMap();QCOMPARE(m["mode"].toInt(),4);QCOMPARE(m["fontPixels"].toInt(),18);QCOMPARE(m["color"].value<QColor>(),QColor("#F82A2A"));
    click("inspectionTool6");click("copyValue");QVERIFY(capture.copied.contains("123456"));save("picker-properties");
    service.colorVisible=true;emit service.colorDialogVisibleChanged();QTest::qWait(40);
    QVERIFY(!overlay->property("canvasKeys").toBool());QTRY_VERIFY(!bar->isVisible());QTest::keyClick(overlay,Qt::Key_Escape);QVERIFY(!service.discardVisible);
    service.colorVisible=false;emit service.colorDialogVisibleChanged();QTRY_VERIFY(bar->isVisible());
    overlay->setProperty("invalidated",true);QTest::qWait(40);
    QVERIFY(!bar->findChild<ToolButton*>("copyInspectionImage")->isEnabled());QVERIFY(bar->findChild<ToolButton*>("finishInspection")->isEnabled());
    click("finishInspection");QVERIFY(service.discardVisible);QTRY_VERIFY(!bar->isVisible());service.resolveDiscard(false);QTRY_VERIFY(bar->isVisible());
 }
 void inspectionMigrationAndDrawing(){
    const int captures=capture.captures;
    drag({100,100},{200,150});QMetaObject::invokeMethod(overlay,"keep");drag({300,100},{400,150});
    QMetaObject::invokeMethod(overlay,"continueInspection");QVERIFY(overlay->property("inspection").toBool());QCOMPARE(capture.captures,captures);QCOMPARE(annotations.marks().size(),2);QCOMPARE(overlay->property("selectedId").toInt(),0);
    drag({120,110},{180,140});QCOMPARE(annotations.marks().size(),3);QCOMPARE(annotations.marks()[0].toMap()["ax"].toDouble(),100.0);QCOMPARE(overlay->property("selectedId").toInt(),0);
    QTest::mouseClick(overlay,Qt::LeftButton,{},QPoint(130,120));QCOMPARE(annotations.marks().size(),3);QVERIFY(!overlay->property("hasResult").toBool());
    QMetaObject::invokeMethod(overlay,"chooseTool",Q_ARG(QVariant,QVariant(0)));QTest::mouseClick(overlay,Qt::LeftButton,{},QPoint(150,125));QCOMPARE(overlay->property("selectedId").toInt(),annotations.marks().last().toMap()["id"].toInt());
    QMetaObject::invokeMethod(overlay,"cycleSelection",Q_ARG(QVariant,QVariant(false)));QCOMPARE(overlay->property("selectedId").toInt(),annotations.marks().first().toMap()["id"].toInt());
    QTest::mouseClick(overlay,Qt::LeftButton,{},QPoint(600,100));QTest::keyClick(overlay,Qt::Key_Right);QCOMPARE(annotations.marks()[0].toMap()["ax"].toDouble(),100.0);
 }
 void rectangleStyleEditing(){
    QMetaObject::invokeMethod(overlay,"continueInspection");
    auto style=[this](QString key,QVariant value){QVERIFY(QMetaObject::invokeMethod(overlay,"setRectangleStyle",Q_ARG(QVariant,QVariant(key)),Q_ARG(QVariant,value)));};
    style("strokeStyle","solid");style("strokeWidth",4);style("strokeColor","#e02020");
    drag({100,100},{200,150});drag({300,100},{400,150});QCOMPARE(annotations.marks().size(),2);
    QCOMPARE(annotations.marks()[0].toMap()["strokeWidth"].toInt(),4);QCOMPARE(overlay->property("selectedId").toInt(),0);
    QMetaObject::invokeMethod(overlay,"chooseTool",Q_ARG(QVariant,QVariant(0)));QTest::mouseClick(overlay,Qt::LeftButton,{},QPoint(150,125));
    style("strokeWidth",2);style("strokeStyle","dashed");
    QCOMPARE(annotations.marks()[0].toMap()["strokeWidth"].toInt(),2);QCOMPARE(annotations.marks()[1].toMap()["strokeWidth"].toInt(),4);
    annotations.undo();QCOMPARE(annotations.marks()[0].toMap()["strokeStyle"].toString(),QString("solid"));annotations.redo();
    QMetaObject::invokeMethod(overlay,"copyImage");QCOMPARE(capture.copiedMarks[0].toMap()["strokeStyle"].toString(),QString("dashed"));
    QMetaObject::invokeMethod(overlay,"chooseTool",Q_ARG(QVariant,QVariant(1)));drag({100,250},{200,300});
    QCOMPARE(annotations.marks().last().toMap()["strokeWidth"].toInt(),4);
    const QString dir=qEnvironmentVariable("MEASURE_TEST_ARTIFACTS");if(!dir.isEmpty()){QDir().mkpath(dir);QTest::qWait(100);QVERIFY(overlay->grabWindow().save(dir+"/rectangle-styles.png"));}
 }
 void rectangleStyleExport(){
    if(qEnvironmentVariableIsEmpty("DISPLAY"))QSKIP("Requires screen capture");
    SnapshotProvider provider;Capture real(&provider);QSignalSpy captured(&real,&Capture::captured);real.begin();QTRY_COMPARE(captured.size(),1);
    provider.image.fill(Qt::white);
    QVariantMap m{{"ax",100},{"ay",150},{"bx",300},{"by",250},{"mode",0},{"id",1},{"logical",true},{"strokeStyle","solid"},{"strokeWidth",4},{"strokeColor","#e02020"}};
    const auto solid=real.annotatedImage({m},false,true);QVERIFY(!solid.isNull());
    double sx=double(solid.width())/real.geometry().width(),sy=double(solid.height())/real.geometry().height();
    QCOMPARE(solid.pixelColor(qRound(200*sx),qRound(150*sy)),QColor("#e02020"));
    QCOMPARE(solid.pixelColor(qRound(200*sx),qRound(160*sy)),QColor(Qt::white));
    m["strokeStyle"]="dashed";const auto dashed=real.annotatedImage({m},false,true);int gaps=0,ink=0;
    for(int x=qRound(150*sx);x<qRound(250*sx);++x){auto c=dashed.pixelColor(x,qRound(150*sy));if(c==QColor(Qt::white))++gaps;if(c==QColor("#e02020"))++ink;}
    QVERIFY(gaps>0);QVERIFY(ink>0);
    const QString dir=qEnvironmentVariable("MEASURE_TEST_ARTIFACTS");if(!dir.isEmpty()){QDir().mkpath(dir);solid.save(dir+"/rectangle-solid-export.png");dashed.save(dir+"/rectangle-dashed-export.png");}
 }
 void inspectionMoveUndoAndCopy(){
    drag({100,100},{200,150});QMetaObject::invokeMethod(overlay,"continueInspection");QMetaObject::invokeMethod(overlay,"chooseTool",Q_ARG(QVariant,QVariant(0)));
    drag({150,125},{180,145});QCOMPARE(annotations.marks()[0].toMap()["ax"].toDouble(),130.0);QCOMPARE(annotations.marks()[0].toMap()["bx"].toDouble(),230.0);
    annotations.undo();QCOMPARE(annotations.marks()[0].toMap()["ax"].toDouble(),100.0);QVERIFY(!annotations.canUndo());annotations.redo();
    capture.exportSuccess=false;QMetaObject::invokeMethod(overlay,"copyImage");QVERIFY(overlay->isVisible());QVERIFY(annotations.dirty());QVERIFY(overlay->property("selectedId").toInt());
    capture.exportSuccess=true;QMetaObject::invokeMethod(overlay,"copyImage");QVERIFY(overlay->isVisible());QVERIFY(!annotations.dirty());QVERIFY(annotations.canUndo());
    QMetaObject::invokeMethod(overlay,"deleteSelected");QVERIFY(annotations.marks().isEmpty());annotations.undo();QCOMPARE(annotations.marks().size(),1);
 }
 void upstreamSaveMenuPreferences(){
    QWidget parent;QVariantMap stored;
    SaveMenuManager menu(&parent,{},[&](const QVariantMap &value){stored=value;return true;});
    QCOMPARE(menu.getCurrentSaveOption(),SaveOption::AskEachTime);
    auto action=[&](const QString &text)->QAction*{for(auto a:menu.getMenu()->findChildren<QAction*>())if(a->text()==text)return a;return nullptr;};
    auto desktop=action("桌面");QVERIFY(desktop);desktop->trigger();
    QCOMPARE(menu.getCurrentLocationState(),LocationState::Desktop);QCOMPARE(stored["save_ways"].toInt(),1);
    SaveMenuManager restored(&parent,stored);QCOMPARE(restored.getCurrentLocationState(),LocationState::Desktop);
    auto choose=action("保存时选择位置");QVERIFY(choose);choose->trigger();
    QCOMPARE(menu.getCurrentLocationState(),LocationState::ChooseOnSave);
    menu.updateCustomPath(QDir::tempPath());QCOMPARE(menu.getCurrentLocationState(),LocationState::CustomPath);
    auto ask=action("每次询问");QVERIFY(ask);ask->trigger();
    menu.updateCustomPath(QDir::tempPath());QCOMPARE(menu.getCurrentSaveOption(),SaveOption::AskEachTime);
    QCOMPARE(stored["save_ask_dir"].toString(),QDir::tempPath());
 }
 void shortcutAfterCopyClearsPaint(){
    const auto clean=overlay->grabWindow().copy(90,90,130,80);
    drag({100,100},{200,150});QTest::qWait(80);
    QVERIFY(overlay->grabWindow().copy(90,90,130,80)!=clean);
    QMetaObject::invokeMethod(overlay,"copyValue");QVERIFY(!overlay->isVisible());
    const int before=capture.captures;
    QMetaObject::invokeMethod(root,"startMeasurement",Q_ARG(QVariant,true));
    QTRY_COMPARE(capture.captures,before+1);QTRY_VERIFY(overlay->isVisible());
    QTest::mouseMove(overlay,{10,10});QMetaObject::invokeMethod(overlay,"clearHover");
    QTRY_COMPARE(overlay->grabWindow().copy(90,90,130,80),clean);
    QVERIFY(!overlay->property("hasResult").toBool());
 }
 void inspectionSavePreservesSession(){
    drag({100,100},{200,150});QMetaObject::invokeMethod(overlay,"continueInspection");QTest::qWait(80);
    const auto marks=annotations.marks();const int captures=capture.captures;
    service.chosenImagePath.clear();QMetaObject::invokeMethod(overlay,"saveImage");
    QVERIFY(overlay->isVisible());QVERIFY(annotations.dirty());QCOMPARE(annotations.marks(),marks);
    service.chosenImagePath="/tmp/measurement-test.png";capture.exportSuccess=false;
    QMetaObject::invokeMethod(overlay,"saveImage");QVERIFY(annotations.dirty());QCOMPARE(annotations.marks(),marks);
    QVERIFY(overlay->property("saveRetry").toBool());QCOMPARE(overlay->property("noticeAction").toString(),QString("retrySaveImage"));
    service.chosenImagePath.clear();QMetaObject::invokeMethod(overlay,"saveImageTo",Q_ARG(QVariant,true));
    QCOMPARE(service.requestedSaveDirectory,QString());QVERIFY(annotations.dirty());QCOMPARE(annotations.marks(),marks);
    service.chosenImagePath="/tmp/measurement-test.png";
    capture.exportSuccess=true;auto save=toolbar.widget()->findChild<ToolButton*>("saveInspectionImage");QVERIFY(save);
    QTest::mouseClick(save,Qt::LeftButton,{},QPoint(16,18));QTRY_VERIFY(!annotations.dirty());
    QVERIFY(!save->isDown());QVERIFY(overlay->isVisible());QCOMPARE(capture.captures,captures);QCOMPARE(annotations.marks(),marks);
    QCOMPARE(service.p["lastSavedImage"].toString(),service.chosenImagePath);QVERIFY(!overlay->property("saveRetry").toBool());
    QCOMPARE(overlay->property("noticeAction").toString(),QString("openSavedLocation"));
    QMetaObject::invokeMethod(overlay,"openSavedLocation");QVERIFY(!overlay->isVisible());QCOMPARE(service.locationOpened,service.chosenImagePath);
    QMetaObject::invokeMethod(root,"startMeasurement",Q_ARG(QVariant,false));QTRY_VERIFY(overlay->isVisible());
    QCOMPARE(capture.captures,captures);QCOMPARE(annotations.marks(),marks);
    service.openLocationError="目录已删除";QMetaObject::invokeMethod(overlay,"openSavedLocation");QVERIFY(overlay->isVisible());QVERIFY(overlay->property("saveRetry").toBool());service.openLocationError.clear();
    QMetaObject::invokeMethod(overlay,"chooseTool",Q_ARG(QVariant,QVariant(1)));drag({300,100},{400,150});
    QVERIFY(annotations.dirty());QVERIFY(annotations.canUndo());annotations.undo();QCOMPARE(annotations.marks(),marks);QVERIFY(!annotations.dirty());
    service.chosenImagePath.clear();
 }
 void inspectionToolbarCopyAndFinish(){
    drag({100,100},{200,150});QMetaObject::invokeMethod(overlay,"continueInspection");QTest::qWait(80);
    auto bar=toolbar.widget();QVERIFY(bar->isVisible());QVERIFY(overlay->screen()->availableGeometry().contains(bar->geometry()));
    for(int tool:{4,5,6,0}){
        auto button=bar->findChild<ToolButton*>("inspectionTool"+QString::number(tool));QVERIFY(button);QVERIFY(button->isVisible());
        QTest::mouseClick(button,Qt::LeftButton);QTest::qWait(30);QCOMPARE(overlay->property("tool").toInt(),tool);QVERIFY(button->isChecked());QCOMPARE(service.pickingCursor,tool==6);
    }
    auto copy=bar->findChild<ToolButton*>("copyInspectionImage");QVERIFY(copy);QTest::mouseClick(copy,Qt::LeftButton);QTest::qWait(30);
    QVERIFY(!copy->isDown());QVERIFY(!annotations.dirty());QVERIFY(overlay->isVisible());
    auto finish=bar->findChild<ToolButton*>("finishInspection");QVERIFY(finish);QTest::mouseClick(finish,Qt::LeftButton);
    QTRY_VERIFY(!overlay->isVisible());QTRY_VERIFY(!bar->isVisible());
 }
 void selectedTextStyleIsIsolated(){
    QMetaObject::invokeMethod(overlay,"continueInspection");
    QMetaObject::invokeMethod(overlay,"chooseTool",Q_ARG(QVariant,5));
    auto action=[&](QString key,QVariant value){QMetaObject::invokeMethod(overlay,"nativeAction",Q_ARG(QVariant,key),Q_ARG(QVariant,value));};
    action("fontPixels",14);action("bold",false);action("color",QString("#123456"));
    QTest::mouseClick(overlay,Qt::LeftButton,{},QPoint(200,200));
    auto input=findVisual(overlay->contentItem(),"annotationTextInput");QVERIFY(input);
    input->setProperty("text",QString("style test"));QMetaObject::invokeMethod(overlay,"saveText");
    const auto original=annotations.marks();const int id=original.first().toMap()["id"].toInt();
    QMetaObject::invokeMethod(overlay,"selectMark",Q_ARG(QVariant,id),Q_ARG(QVariant,QString("move")));
    action("bold",true);QVERIFY(annotations.marks().first().toMap()["bold"].toBool());
    annotations.undo();QCOMPARE(annotations.marks(),original);annotations.redo();
    action("fontPixels",24);action("color",QString("#ff0000"));
    auto changed=annotations.marks().first().toMap();QCOMPARE(changed["fontPixels"].toInt(),24);QCOMPARE(changed["color"].value<QColor>(),QColor("#ff0000"));
    QMetaObject::invokeMethod(overlay,"clearSelection");
    auto state=overlay->property("toolbarState").toMap();QCOMPARE(state["fontPixels"].toInt(),14);QVERIFY(!state["bold"].toBool());
    QTest::mouseClick(overlay,Qt::LeftButton,{},QPoint(400,300));
    input->setProperty("text",QString("new text"));QMetaObject::invokeMethod(overlay,"saveText");
    QCOMPARE(annotations.marks().size(),2);QCOMPARE(annotations.marks().first().toMap(),changed);
    auto added=annotations.marks().last().toMap();QCOMPARE(added["fontPixels"].toInt(),14);QVERIFY(!added["bold"].toBool());QCOMPARE(added["color"].value<QColor>(),QColor("#123456"));
 }
 void textToolMovesAndReopens(){
    QMetaObject::invokeMethod(overlay,"continueInspection");
    QMetaObject::invokeMethod(overlay,"chooseTool",Q_ARG(QVariant,5));
    QTest::mouseClick(overlay,Qt::LeftButton,{},QPoint(200,200));
    auto input=findVisual(overlay->contentItem(),"annotationTextInput");QVERIFY(input);
    input->setProperty("text",QString("editable text"));
    QMetaObject::invokeMethod(overlay,"saveText");
    const auto original=annotations.marks();QCOMPARE(original.size(),1);
    const auto mark=original.first().toMap();
    QPoint point(mark["ax"].toInt()+5,mark["ay"].toInt()+5);
    QTest::mouseMove(overlay,point);QTest::qWait(50);
    auto pointer=findVisual(overlay->contentItem(),"measurementPointer");QVERIFY(pointer);
    QCOMPARE(pointer->property("canvasCursorShape").toInt(),int(Qt::OpenHandCursor));
    drag(point,point+QPoint(50,30));QCOMPARE(annotations.marks().size(),1);
    QCOMPARE(annotations.marks().first().toMap()["ax"].toDouble(),mark["ax"].toDouble()+50);
    annotations.undo();QCOMPARE(annotations.marks(),original);
    QTest::mouseDClick(overlay,Qt::LeftButton,{},point);QTRY_VERIFY(input->hasActiveFocus());
    QCOMPARE(input->property("text").toString(),QString("editable text"));
    input->setProperty("text",QString("revised"));QMetaObject::invokeMethod(overlay,"saveText");
    QCOMPARE(annotations.marks().size(),1);QCOMPARE(annotations.marks().first().toMap()["text"].toString(),QString("revised"));
 }
 void inspectionTextArrowAndColor(){
    QMetaObject::invokeMethod(overlay,"continueInspection");QMetaObject::invokeMethod(overlay,"chooseTool",Q_ARG(QVariant,QVariant(4)));drag({100,100},{200,150});QCOMPARE(annotations.marks().size(),1);QCOMPARE(annotations.marks().last().toMap()["mode"].toInt(),3);
    QMetaObject::invokeMethod(overlay,"chooseTool",Q_ARG(QVariant,QVariant(5)));QTest::mouseClick(overlay,Qt::LeftButton,{},QPoint(250,100));
    auto input=findVisual(overlay->contentItem(),"annotationTextInput");QVERIFY(input);QTRY_VERIFY(input->hasActiveFocus());input->setProperty("text",QString("间距过大，请调整"));QTest::qWait(30);QTest::mouseClick(overlay,Qt::LeftButton,{},QPoint(600,300));QCOMPARE(annotations.marks().size(),2);QCOMPARE(annotations.marks().last().toMap()["text"].toString(),QString("间距过大，请调整"));
    QMetaObject::invokeMethod(overlay,"chooseTool",Q_ARG(QVariant,QVariant(6)));QTest::mouseClick(overlay,Qt::LeftButton,{},QPoint(450,150));QCOMPARE(annotations.marks().size(),3);QCOMPARE(annotations.marks().last().toMap()["color"].value<QColor>(),QColor("#123456"));
    const QString directory=qEnvironmentVariable("MEASURE_TEST_ARTIFACTS");if(!directory.isEmpty()){QDir().mkpath(directory);QTest::qWait(100);QVERIFY(overlay->grabWindow().save(directory+(qEnvironmentVariableIsSet("MEASURE_TEST_DARK")?"/inspection-dark.png":"/inspection-light.png")));}
 }
 void nativeCaptureAndExport(){
    if(QGuiApplication::platformName()=="offscreen")QSKIP("Requires a real X11 screen; run in the native integration pass.");
    SnapshotProvider pixels;Capture real(&pixels);QSignalSpy captured(&real,&Capture::captured);real.begin();QTRY_COMPARE(captured.size(),1);
    QVERIFY(!pixels.image.isNull());const auto original=pixels.image;const double sx=double(real.pixels().width())/real.geometry().width();
    QCOMPARE(real.sample(20,30),original.pixelColor(int(std::floor(20*sx)),int(std::floor(30*double(real.pixels().height())/real.geometry().height()))));
    QVariantMap m{{"id",1},{"ax",100},{"ay",100},{"bx",200},{"by",150},{"mode",0},{"logical",true}};
    auto output=real.annotatedImage({m},false,true);QVERIFY(!output.isNull());QCOMPARE(output.size(),original.size());QCOMPARE(pixels.image,original);
    QVERIFY(real.inspectionText(m).startsWith("100 × "));QVERIFY(!real.inspectionText(m).contains("缩放"));m["logical"]=false;QVERIFY(real.inspectionText(m).contains(QString::number(qRound(100*sx))+" × "));
    QVERIFY(real.copyInspection({m},false));QCOMPARE(QGuiApplication::clipboard()->image().size(),original.size());
    // Fractional scaling must not wrap away the final word on export.
    pixels.image.fill(Qt::white);QFont font=QGuiApplication::font();font.setPixelSize(14);font.setBold(true);QFontMetricsF metrics(font);
    const double textWidth=std::ceil(metrics.horizontalAdvance("Check spacing"))+2;
    QVariantMap note{{"id",2},{"mode",4},{"ax",20},{"ay",20},{"bx",20+textWidth},{"by",20+std::ceil(metrics.height())+2},{"text","Check spacing"},{"fontPixels",14},{"fontFamily",font.family()},{"bold",true},{"color",QColor(Qt::black)}};
    const auto textImage=real.annotatedImage({note},false,true);QVERIFY(!textImage.isNull());bool finalWordVisible=false;
    for(int y=qRound(20*sx);y<qRound((20+metrics.height()+2)*sx);++y)for(int x=qRound((20+textWidth*.7)*sx);x<qRound((20+textWidth)*sx);++x)if(textImage.pixelColor(x,y).lightness()<128)finalWordVisible=true;
    QVERIFY(finalWordVisible);real.release();QVERIFY(pixels.image.isNull());
 }
 void inspectionExitProtection(){
    drag({100,100},{200,150});QMetaObject::invokeMethod(overlay,"continueInspection");QMetaObject::invokeMethod(overlay,"requestLeave",Q_ARG(QVariant,QVariant("")));
    QVERIFY(service.discardVisible);QVERIFY(overlay->isVisible());service.resolveDiscard(false);QVERIFY(overlay->isVisible());QCOMPARE(annotations.marks().size(),1);
    QMetaObject::invokeMethod(overlay,"requestLeave",Q_ARG(QVariant,QVariant("")));QVERIFY(service.discardVisible);service.resolveDiscard(true);QVERIFY(!overlay->isVisible());
 }
 void busyShortcutDoesNotReset(){drag({100,100},{200,150});auto before=overlay->property("result");QMetaObject::invokeMethod(root,"startMeasurement",Q_ARG(QVariant,QVariant(true)));QCOMPARE(overlay->property("result"),before);}
};
int main(int argc,char **argv){QApplication app(argc,argv);QTranslator translator;if(translator.load(QLocale(),"dtkdeclarative","_","/usr/share/dtk6/DDeclarative/translations"))app.installTranslator(&translator);using Dtk::Gui::DGuiApplicationHelper;DGuiApplicationHelper::instance()->setPaletteType(qEnvironmentVariableIsSet("MEASURE_TEST_DARK")?DGuiApplicationHelper::DarkType:DGuiApplicationHelper::LightType);Review review;return QTest::qExec(&review,argc,argv);}
#include "InteractionTests.moc"
