// uos-design: allow-icon-rasterization — inspect native bitmap cursor pixels and hotspot; no action icon rasterization.
#include <QtTest>
#include <QTemporaryDir>
#include <QScreen>
#include <QAbstractButton>
#include <QTranslator>
#include <QLibraryInfo>
#include <DSettingsOption>
#include <QComboBox>
#include "PreferenceStore.h"
#include "AnnotationLayout.h"
#include "Capture.h"
#include "AppService.h"
class BackendTests : public QObject {
    Q_OBJECT
    QMenu *applicationMenu(){for(auto widget:QApplication::topLevelWidgets())if(widget->objectName()=="applicationMenu")return qobject_cast<QMenu*>(widget);return nullptr;}
private slots:
    void initTestCase(){QVERIFY(!qEnvironmentVariable("XDG_CONFIG_HOME").isEmpty());QCoreApplication::setOrganizationName("MeasureIsolatedTests");QCoreApplication::setApplicationName("backend");}
    void saveImageAtomicAndFormats(){
        QTemporaryDir dir;QVERIFY(dir.isValid());SnapshotProvider provider;
        provider.image=QImage(120,80,QImage::Format_RGB32);provider.image.fill(QColor("#31567a"));Capture capture(&provider);
        const auto original=provider.image;
        for(const QString &extension:{QString("png"),QString("jpg"),QString("bmp")}){
            const QString path=dir.filePath("中文标注."+extension);
            QCOMPARE(capture.saveInspection(path,{},false),QString());QImage output(path);QCOMPARE(output.size(),original.size());
            if(extension=="png")QCOMPARE(output,original);
        }
        const auto path=dir.filePath("中文标注.png");QFile file(path);QVERIFY(file.open(QIODevice::ReadOnly));const auto bytes=file.readAll();file.close();
        provider.image={};QVERIFY(!capture.saveInspection(path,{},false).isEmpty());QVERIFY(file.open(QIODevice::ReadOnly));QCOMPARE(file.readAll(),bytes);file.close();
        provider.image=original;QVERIFY(!capture.saveInspection(dir.filePath("missing/test.png"),{},false).isEmpty());
        QVERIFY(!capture.saveInspection(dir.filePath("unsupported.svg"),{},false).isEmpty());QVERIFY(!QFileInfo::exists(dir.filePath("unsupported.svg")));
        QCOMPARE(provider.image,original);
    }
    void savedLocationUnavailable(){
        DesktopShortcut shortcut;AppService service(&shortcut);QTemporaryDir dir;
        QVERIFY(!service.openImageLocation(QString()).isEmpty());
        QVERIFY(!service.openImageLocation(dir.filePath("removed/image.png")).isEmpty());
        QCOMPARE(service.savedImageMessage(dir.filePath("图片.png")),QString("已保存至 ")+QFileInfo(dir.path()).fileName()+"/图片.png");
    }
    void saveLocationPreferences(){
        QTemporaryDir dir;const auto file=dir.filePath("prefs.ini");
        const QVariantMap options{{"save_ways",1},{"location_state",3},{"save_dir",QString("/tmp/中文路径")},{"save_dir_change",false}};
        {PreferenceStore store(file);QVERIFY(store.set("saveOptions",options));QVERIFY(store.set("lastSavedImage",QString("/tmp/中文路径/测量.png")));}
        PreferenceStore restored(file);QCOMPARE(restored.values()["saveOptions"].toMap(),options);QCOMPARE(restored.values()["lastSavedImage"].toString(),QString("/tmp/中文路径/测量.png"));
        QVERIFY(!restored.set("saveOptions",QVariantMap{{"save_ways",42}}));QCOMPARE(restored.values()["saveOptions"].toMap(),options);
    }
    void closeActionPersistence(){
        QTemporaryDir dir;const QString path=dir.filePath("close.ini");
        {QSettings old(path,QSettings::IniFormat);old.setValue("stay",true);}
        PreferenceStore store(path);QCOMPARE(store.values()["closeAction"].toInt(),0);
        QVERIFY(store.set("closeAction",2));PreferenceStore restored(path);QCOMPARE(restored.values()["closeAction"].toInt(),2);
        QVERIFY(!restored.set("closeAction",3));QCOMPARE(restored.values()["closeAction"].toInt(),2);
    }
    void nativeSettingsRoundTrip(){
        DesktopShortcut shortcut;AppService service(&shortcut);service.set("theme",qEnvironmentVariableIsSet("MEASURE_TEST_DARK")?2:1);QQuickWindow parent;parent.resize(800,600);
        service.showSettings(&parent);
        auto model=service.findChild<Dtk::Core::DSettings*>();QVERIFY(model);
        Dtk::Widget::DSettingsDialog *dialog=nullptr;
        for(auto widget:QApplication::topLevelWidgets())if(widget->objectName()=="settingsWindow")dialog=qobject_cast<Dtk::Widget::DSettingsDialog*>(widget);
        QVERIFY(dialog);QVERIFY(dialog->isVisible());QVERIFY(dialog->styleSheet().isEmpty());
        QVERIFY(dialog->findChild<QWidget*>("OptionShortcutEdit"));
        model->setOption("general.behavior.closeAction",2);QCOMPARE(service.preferences()["closeAction"].toInt(),2);service.set("closeAction",0);QCOMPARE(model->value("general.behavior.closeAction").toInt(),0);
        model->setOption("measurement.lens.zoom",2);QCOMPARE(service.preferences()["zoom"].toInt(),8);
        service.set("zoom",2);QCOMPARE(model->value("measurement.lens.zoom").toInt(),0);
        model->setOption("measurement.units.logical",0);QCOMPARE(service.preferences()["logical"].toBool(),false);
        model->setOption("shortcuts.global.shortcut","invalid");QCOMPARE(model->value("shortcuts.global.shortcut").toString(),service.preferences()["shortcut"].toString());
        const QString dir=qEnvironmentVariable("MEASURE_TEST_ARTIFACTS");
        if(!dir.isEmpty()){QDir().mkpath(dir);QTest::qWait(150);dialog->grab().save(dir+"/native-settings.png");dialog->scrollToGroup("shortcuts");QTest::qWait(150);dialog->grab().save(dir+"/native-shortcuts.png");}
        service.hideSettings();QVERIFY(!dialog->isVisible());service.showSettings(&parent);QTest::keyClick(dialog,Qt::Key_Escape);QVERIFY(!dialog->isVisible());
    }
    void rectangleColorDialog(){
        DesktopShortcut shortcut;AppService service(&shortcut);QQuickWindow parent;
        QSignalSpy requested(&service,&AppService::rectangleColorRequested);
        QSignalSpy picked(&service,&AppService::rectangleColorSelected);
        service.chooseRectangleColor(nullptr,QColor("#e02020"),7);QCOMPARE(requested.size(),0);
        service.chooseRectangleColor(&parent,QColor("#e02020"),7);
        QVERIFY(service.colorDialogVisible());QCOMPARE(requested.size(),1);
        QCOMPARE(requested[0][0].value<QColor>(),QColor("#e02020"));
        service.chooseRectangleColor(&parent,QColor("#ffffff"),99);QCOMPARE(requested.size(),1);
        service.finishRectangleColor(false,QColor("#3060c0"));QVERIFY(!service.colorDialogVisible());QCOMPARE(picked.size(),0);
        service.chooseRectangleColor(&parent,QColor("#e02020"),8);service.finishRectangleColor(true,QColor("#3060c0"));
        QCOMPARE(picked.size(),1);QCOMPARE(picked[0][0].toInt(),8);QCOMPARE(picked[0][1].value<QColor>(),QColor("#3060c0"));
        service.finishRectangleColor(true,QColor("#ffffff"));QCOMPARE(picked.size(),1);
    }
    void nativePickerCursor(){
        if(qEnvironmentVariableIsEmpty("DISPLAY"))QSKIP("Requires desktop cursor theme");
        DesktopShortcut shortcut;AppService service(&shortcut);QQuickWindow window;QQuickItem item(window.contentItem());
        service.setCanvasCursor(&item,true,Qt::CrossCursor);
        QCOMPARE(item.cursor().shape(),Qt::BitmapCursor);QVERIFY(!item.cursor().pixmap().isNull());
        const auto hotspot=item.cursor().hotSpot();QVERIFY(hotspot.x()>=0 && hotspot.y()>=0);
        QVERIFY(hotspot.x()<item.cursor().pixmap().width());QVERIFY(hotspot.y()<item.cursor().pixmap().height());
        const QString dir=qEnvironmentVariable("MEASURE_TEST_ARTIFACTS");if(!dir.isEmpty()){QDir().mkpath(dir);item.cursor().pixmap().save(dir+"/native-picker-cursor.png");}
        service.setCanvasCursor(&item,false,Qt::CrossCursor);QCOMPARE(item.cursor().shape(),Qt::CrossCursor);
        service.setCanvasCursor(&item,false,Qt::IBeamCursor);QCOMPARE(item.cursor().shape(),Qt::IBeamCursor);
        service.setCanvasCursor(&item,false,Qt::ArrowCursor);QCOMPARE(item.cursor().shape(),Qt::ArrowCursor);
    }
    void nativeDiscardDialog(){
        DesktopShortcut shortcut;AppService service(&shortcut);service.set("theme",qEnvironmentVariableIsSet("MEASURE_TEST_DARK")?2:1);QQuickWindow overlay;overlay.resize(800,600);overlay.show();
        QSignalSpy decision(&service,&AppService::discardDecision);service.confirmDiscard(&overlay);QTRY_VERIFY(service.discardDialogVisible());
        Dtk::Widget::DDialog *dialog=nullptr;for(auto widget:QApplication::topLevelWidgets())if(widget->objectName()=="inspectionExitDialog")dialog=qobject_cast<Dtk::Widget::DDialog*>(widget);
        QVERIFY(dialog);QCOMPARE(dialog->buttonCount(),2);QCOMPARE(dialog->contentCount(),0);QVERIFY(dialog->styleSheet().isEmpty());
        QCOMPARE(QString(dialog->getButton(0)->text()).remove(QChar(0x00a0)),QString("取消"));QCOMPARE(dialog->getButton(1)->text(),QString("退出并丢弃"));
        const QString dir=qEnvironmentVariable("MEASURE_TEST_ARTIFACTS");if(!dir.isEmpty()){QDir().mkpath(dir);QTest::qWait(150);QVERIFY(dialog->grab().save(dir+"/native-discard.png"));}
        QTest::mouseClick(dialog->getButton(0),Qt::LeftButton);QTRY_COMPARE(decision.size(),1);QVERIFY(!decision.last()[0].toBool());QVERIFY(!service.discardDialogVisible());
        service.confirmDiscard(&overlay);QTest::mouseClick(dialog->getButton(1),Qt::LeftButton);QTRY_COMPARE(decision.size(),2);QVERIFY(decision.last()[0].toBool());
        service.confirmDiscard(&overlay);QTest::keyClick(dialog,Qt::Key_Escape);QTRY_COMPARE(decision.size(),3);QVERIFY(!decision.last()[0].toBool());
    }
    void nativeMenuActionsAndTheme(){
        DesktopShortcut shortcut;AppService service(&shortcut);auto menu=applicationMenu();QVERIFY(menu);
        QStringList labels;int separators=0;for(auto action:menu->actions()){if(action->isSeparator()){++separators;labels<<"|";}else labels<<action->text();}
        QCOMPARE(labels,QStringList({"设置","主题","|","帮助","关于","退出"}));QCOMPARE(separators,1);
        QSignalSpy settings(&service,&AppService::settingsRequested),help(&service,&AppService::helpRequested),about(&service,&AppService::aboutRequested);
        menu->actions()[0]->trigger();menu->actions()[3]->trigger();menu->actions()[4]->trigger();QCOMPARE(settings.size(),1);QCOMPARE(help.size(),1);QCOMPARE(about.size(),1);
        auto theme=menu->actions()[1]->menu();QVERIFY(theme);QCOMPARE(theme->actions().size(),3);
        for(int i=0;i<3;++i){auto action=theme->actions()[i];action->trigger();const int expected=i==2?0:i+1;QCOMPARE(service.preferences()["theme"].toInt(),expected);QSettings reloaded;QCOMPARE(reloaded.value("theme").toInt(),expected);for(auto other:theme->actions())QCOMPARE(other->isChecked(),other==action);}
    }
    void nativeMenuPopupGeometry_data(){QTest::addColumn<bool>("screenEdge");QTest::addColumn<bool>("bottomEdge");QTest::newRow("room-on-right")<<false<<false;QTest::newRow("right-screen-edge")<<true<<false;QTest::newRow("bottom-screen-edge")<<false<<true;QTest::newRow("bottom-right-corner")<<true<<true;}
    void nativeMenuPopupGeometry(){
        QFETCH(bool,screenEdge);QFETCH(bool,bottomEdge);
        DesktopShortcut shortcut;AppService service(&shortcut);service.set("theme",qEnvironmentVariableIsSet("MEASURE_TEST_DARK")?2:1);
        QQuickWindow window;const auto screen=QGuiApplication::primaryScreen()->availableGeometry();
        window.resize(420,230);window.setPosition(screenEdge?screen.right()-419:screen.left()+100,bottomEdge?screen.bottom()-229:screen.top()+100);window.show();QTest::qWait(100);
        auto menu=applicationMenu();QVERIFY(menu);auto theme=menu->actions()[1]->menu();QVERIFY(theme);
        for(int pass=0;pass<2;++pass){
            service.showApplicationMenu(window.contentItem(),QPointF(240,40));QTRY_VERIFY(service.applicationMenuVisible());
            QVERIFY(screen.contains(menu->geometry()));QVERIFY(menu->rect().contains(menu->actionGeometry(menu->actions().last())));
            if(pass==0)QTest::mouseMove(menu,menu->actionGeometry(menu->actions()[1]).center(),30);
            else {QTest::keyClick(menu,Qt::Key_Down);QTest::keyClick(menu,Qt::Key_Down);QTest::keyClick(menu,Qt::Key_Right);}
            QTRY_VERIFY_WITH_TIMEOUT(theme->isVisible(),2000);
            QVERIFY(screen.contains(theme->geometry()));
            if(screenEdge)QVERIFY(theme->x()<menu->x());else QVERIFY(theme->x()>menu->x());
            qInfo()<<"Native menu geometry"<<menu->geometry()<<theme->geometry();
            const QString directory=qEnvironmentVariable("MEASURE_TEST_ARTIFACTS");
            if(!directory.isEmpty()&&pass==0){QDir().mkpath(directory);QTest::qWait(300);QVERIFY(QGuiApplication::primaryScreen()->grabWindow(0).save(directory+"/"+(qEnvironmentVariableIsSet("MEASURE_TEST_DARK")?"dark":"light")+"-native-menu-"+QTest::currentDataTag()+".png"));}
            QTest::keyClick(theme,Qt::Key_Escape);QTRY_VERIFY(!theme->isVisible());QVERIFY(menu->isVisible());
            QTest::keyClick(menu,Qt::Key_Escape);QTRY_VERIFY(!service.applicationMenuVisible());
            window.setPosition(window.position()+QPoint(screenEdge?-1:1,0));
        }
    }
    void nativeAboutUsesDtkAndReopens(){
        DesktopShortcut shortcut;AppService service(&shortcut);QQuickWindow parent;parent.resize(420,240);parent.show();
        service.showAbout(&parent);Dtk::Widget::DAboutDialog *about=nullptr;
        for(auto widget:QApplication::topLevelWidgets())if(widget->objectName()=="aboutWindow")about=qobject_cast<Dtk::Widget::DAboutDialog*>(widget);
        QVERIFY(about);QTRY_VERIFY(about->isVisible());QCOMPARE(about->version(),service.version());
        QCOMPARE(about->productName(),QGuiApplication::applicationDisplayName());QVERIFY(about->windowTitle().isEmpty());
        QCOMPARE(about->windowHandle()->transientParent(),&parent);QCOMPARE(about->websiteLink(),service.helpDocumentUrl().toString());
        QTest::keyClick(about,Qt::Key_Escape);QTRY_VERIFY(!about->isVisible());
        service.showAbout(&parent);QTRY_VERIFY(about->isVisible());int count=0;for(auto widget:QApplication::topLevelWidgets())if(widget->objectName()=="aboutWindow")++count;QCOMPARE(count,1);about->close();
    }
    void startupFileRoundTrip(){QSettings settings;settings.clear();settings.sync();DesktopShortcut shortcut;AppService service(&shortcut);QVERIFY(service.set("startup",true));const QString path=QStandardPaths::writableLocation(QStandardPaths::ConfigLocation)+"/autostart/uos-measure.desktop";QFile file(path);QVERIFY(file.open(QIODevice::ReadOnly));QVERIFY(file.readAll().contains("--background"));file.close();QVERIFY(service.set("startup",false));QVERIFY(!QFile::exists(path));}
    void startupRollsBackIfPreferencesFail(){QString settingsPath;{QSettings settings;settings.clear();settings.sync();settingsPath=settings.fileName();}QVERIFY(QFile::remove(settingsPath));QVERIFY(QDir().mkpath(settingsPath));{DesktopShortcut shortcut;AppService service(&shortcut);QSignalSpy errors(&service,&AppService::saveFailed);QVERIFY(!service.set("startup",true));QVERIFY(!service.preferences()["startup"].toBool());QVERIFY(errors.size()>0);QVERIFY(!QFile::exists(QStandardPaths::writableLocation(QStandardPaths::ConfigLocation)+"/autostart/uos-measure.desktop"));}QVERIFY(QDir().rmdir(settingsPath));}
    void nativeThemeChangeIsPersisted(){QSettings settings;settings.clear();settings.sync();DesktopShortcut shortcut;AppService service(&shortcut);Dtk::Gui::DGuiApplicationHelper::instance()->setPaletteType(Dtk::Gui::DGuiApplicationHelper::DarkType);QCOMPARE(service.preferences()["theme"].toInt(),2);QSettings reloaded;QCOMPARE(reloaded.value("theme").toInt(),2);}
    void nativeThemeFailureRestoresAppearance(){QString path;{QSettings settings;settings.clear();settings.sync();path=settings.fileName();}QVERIFY(QFile::remove(path));QVERIFY(QDir().mkpath(path));{DesktopShortcut shortcut;AppService service(&shortcut);QSignalSpy errors(&service,&AppService::saveFailed);Dtk::Gui::DGuiApplicationHelper::instance()->setPaletteType(Dtk::Gui::DGuiApplicationHelper::DarkType);QCOMPARE(service.preferences()["theme"].toInt(),0);QCOMPARE(int(Dtk::Gui::DGuiApplicationHelper::instance()->paletteType()),0);QVERIFY(errors.size()>0);}QVERIFY(QDir().rmdir(path));}
    void helpDocumentContainsRealInstructions(){auto text=UserGuide::text("Ctrl+Alt+J");QVERIFY(text.contains("Ctrl+Alt+J"));QVERIFY(text.contains("125%"));QVERIFY(text.contains("Wayland"));QVERIFY(!text.contains("%SHORTCUT%"));const auto url=UserGuide::document("Ctrl+Alt+J");QVERIFY(url.isLocalFile());QFile file(url.toLocalFile());QVERIFY(file.open(QIODevice::ReadOnly));QVERIFY(file.readAll().contains("Ctrl+Alt+J"));}
    void helpEscapesShortcutMarkup(){auto text=UserGuide::text("<test>");QVERIFY(text.contains("&lt;test&gt;"));QVERIFY(!text.contains("<test>"));}
    void labelsAtBottom(){QList<QRect> used;QSize canvas(640,480);for(int i=0;i<8;++i){auto r=AnnotationLayout::place({600,479},{200,28},canvas,used);QVERIFY(!r.isEmpty());QVERIFY(QRect(QPoint(),canvas).contains(r));for(const auto &other:used)QVERIFY(!r.intersects(other));used<<r;}}
    void fullCanvasFails(){QList<QRect> used{QRect(0,0,100,100)};QVERIFY(AnnotationLayout::place({0,0},{50,20},{100,100},used).isEmpty());}
    void oversizedFails(){QVERIFY(AnnotationLayout::place({0,0},{101,20},{100,100},{}).isEmpty());}
    void persistAndReload(){QTemporaryDir dir;QString path=dir.filePath("settings.ini");{PreferenceStore store(path);QVERIFY(store.values()["logical"].toBool());QVERIFY(store.set("zoom",8));QVERIFY(store.set("logical",false));}PreferenceStore reloaded(path);QCOMPARE(reloaded.values()["zoom"].toInt(),8);QCOMPARE(reloaded.values()["logical"].toBool(),false);}
    void retiredMeasurementModes(){
        QTemporaryDir dir;const auto path=dir.filePath("s.ini");{QSettings old(path,QSettings::IniFormat);old.setValue("mode",2);old.sync();}
        PreferenceStore store(path);QCOMPARE(store.values()["mode"].toInt(),0);QVERIFY(!store.set("mode",1));QVERIFY(!store.set("mode",2));
    }
    void rejectInvalidSettings(){QTemporaryDir dir;PreferenceStore store(dir.filePath("s.ini"));QVERIFY(!store.set("mode",99));QVERIFY(!store.set("theme",-1));QVERIFY(!store.set("zoom",0));QVERIFY(!store.set("logical",QString("false")));QVERIFY(!store.set("unknown",true));QCOMPARE(store.values(),PreferenceStore::defaults());}
    void damagedSettingsUseDefaults(){QTemporaryDir dir;QString path=dir.filePath("s.ini");QSettings file(path,QSettings::IniFormat);file.setValue("zoom",100);file.setValue("theme",-3);file.sync();PreferenceStore store(path);QCOMPARE(store.values()["zoom"].toInt(),4);QCOMPARE(store.values()["theme"].toInt(),0);}
    void failedWritePreservesValues(){QTemporaryDir dir;const QString path=dir.filePath("directory");QDir().mkpath(path);PreferenceStore store(path);QVERIFY(!store.set("zoom",8));QCOMPARE(store.values()["zoom"].toInt(),4);}
    void repairedStorageCanBeRetried(){QTemporaryDir dir;const QString path=dir.filePath("directory");QDir().mkpath(path);PreferenceStore store(path);QVERIFY(!store.set("zoom",8));QVERIFY(QDir().rmdir(path));QVERIFY(store.set("zoom",8));QCOMPARE(store.values()["zoom"].toInt(),8);}
    void unsupportedCaptureFailsSafely(){SnapshotProvider provider;Capture capture(&provider);QSignalSpy failed(&capture,&Capture::failed);capture.begin();QCOMPARE(failed.size(),1);QVERIFY(provider.image.isNull());capture.finish();}
    void iniBooleansSurviveReload(){QTemporaryDir dir;const QString path=dir.filePath("s.ini");QFile file(path);QVERIFY(file.open(QIODevice::WriteOnly));file.write("[General]\nlogical=true\nstartup=false\n");file.close();PreferenceStore store(path);QVERIFY(store.values()["logical"].toBool());QVERIFY(!store.values()["startup"].toBool());}
    void pixelConversions(){QCOMPARE(Capture::formatMeasurement(200,150,100,100,0,false,{800,800},{1000,1000}),QString("宽 125 px × 高 63 px"));QCOMPARE(Capture::formatMeasurement(100,100,200,150,0,true,{800,800},{1600,1600}),QString("宽 100 px × 高 50 px"));QCOMPARE(Capture::formatMeasurement(100,100,200,150,1,false,{800,800},{1600,1600}),QString("水平间距 200 px"));QCOMPARE(Capture::formatMeasurement(100,100,200,150,2,false,{800,800},{1600,1600}),QString("垂直间距 100 px"));}
    void bottomExportsRemainComplete(){SnapshotProvider provider;provider.image=QImage(640,480,QImage::Format_RGB32);provider.image.fill(Qt::gray);Capture capture(&provider);QVariantList marks;for(int i=0;i<5;++i)marks<<QVariantMap{{"ax",0.1},{"ay",0.99},{"bx",0.4},{"by",0.99},{"mode",1},{"logical",false}};QVERIFY(!capture.annotatedImage(marks).isNull());QVERIFY(!capture.annotatedImage(marks,true).isNull());}
    void crowdedExportFailsInsteadOfClipping(){SnapshotProvider provider;provider.image=QImage(320,80,QImage::Format_RGB32);Capture capture(&provider);QVariantList marks;for(int i=0;i<20;++i)marks<<QVariantMap{{"ax",0.1},{"ay",0.99},{"bx",0.4},{"by",0.99},{"mode",1},{"logical",false}};QVERIFY(capture.annotatedImage(marks).isNull());}
    void clipboardUsesLosslessPng(){
        QImage image(64,48,QImage::Format_ARGB32);image.fill(QColor(12,34,56,78));
        image.setPixelColor(17,23,QColor(255,128,0,255));
        QVERIFY(Capture::publishImage(image));
        const auto mime=QGuiApplication::clipboard()->mimeData();
        QCOMPARE(mime->formats(),QStringList{"image/png"});
        const auto encoded=mime->data("image/png");
        QCOMPARE(QImage::fromData(encoded,"PNG").convertToFormat(image.format()),image);
        QCOMPARE(QGuiApplication::clipboard()->image().convertToFormat(image.format()),image);
        QVERIFY(!Capture::publishImage({}));
        QCOMPARE(QGuiApplication::clipboard()->mimeData()->data("image/png"),encoded);
    }
    void emptyExportDoesNotTouchClipboard(){SnapshotProvider provider;Capture capture(&provider);QVERIFY(!capture.copyAnnotated({}));}
};
int main(int argc,char **argv){
    // Test themes must not persist through DTK DConfig into the desktop session.
    Dtk::Gui::DGuiApplicationHelper::setAttribute(Dtk::Gui::DGuiApplicationHelper::DontSaveApplicationTheme,true);
    QApplication app(argc,argv);BackendTests tests;return QTest::qExec(&tests,argc,argv);
}
#include "BackendTests.moc"
