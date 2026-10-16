#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include "Capture.h"
#include "AnnotationSession.h"
#include "InspectionToolbar.h"
#include <DGuiApplicationHelper>
#include "DesktopShortcut.h"
#include "AppService.h"
#include <QApplication>
#include <QLockFile>
#include <QLocalServer>
#include <QLocalSocket>
#include <QTranslator>
#include <QLocale>
#include <QLibraryInfo>
int main(int argc,char **argv){
    for(int i=1;i<argc;++i)if(QString::fromLocal8Bit(argv[i])=="--self-test"){
        qCritical("Self-tests are isolated: use scripts/validate.sh.");return 2;
    }
    if(qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))qputenv("QT_QPA_PLATFORM", "dxcb");
    QApplication app(argc,argv);
    app.setQuitOnLastWindowClosed(false);
    app.setApplicationName("uos-measure");
    app.setApplicationDisplayName("界面测量助手");
    app.setApplicationVersion(UOS_MEASURE_VERSION);
    QTranslator qtTranslator;
    if(qtTranslator.load(QLocale(),"qtbase","_",QLibraryInfo::path(QLibraryInfo::TranslationsPath)))app.installTranslator(&qtTranslator);
    QTranslator dtkTranslator;
    if(dtkTranslator.load(QLocale(),"dtkdeclarative","_","/usr/share/dtk6/DDeclarative/translations"))app.installTranslator(&dtkTranslator);
    QTranslator widgetTranslator;
    if(widgetTranslator.load(QLocale(),"dtkwidget","_","/usr/share/dtk6/DWidget/translations"))app.installTranslator(&widgetTranslator);
    app.setWindowIcon(QIcon(":/assets/logo.png"));
    app.setDesktopFileName("uos-measure");
    app.setOrganizationName("UosMeasure");
    QLockFile lock(QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation)+"/uos-measure.lock");
    QLocalServer server;const QString socketName="uos-measure-desktop";
    const bool testing=app.arguments().contains("--self-test");
    if(!testing){
        if(!lock.tryLock(0)){QLocalSocket socket;socket.connectToServer(socketName);if(socket.waitForConnected(1000)){socket.write(app.arguments().contains("--settings")?"settings":"show");socket.waitForBytesWritten(500);}return 0;}
        QLocalServer::removeServer(socketName);server.listen(socketName);
    }
    using Dtk::Gui::DGuiApplicationHelper;
    if(app.arguments().contains("--dark")) DGuiApplicationHelper::instance()->setPaletteType(DGuiApplicationHelper::DarkType);
    if(app.arguments().contains("--light")) DGuiApplicationHelper::instance()->setPaletteType(DGuiApplicationHelper::LightType);
    auto provider=new SnapshotProvider;
    Capture capture(provider);
    AnnotationSession annotations;
    DesktopShortcut shortcut;
    AppService service(&shortcut);
    InspectionToolbar inspectionToolbar(nullptr,service.preferences().value("saveOptions").toMap(),[&](const QVariantMap &options){return service.set("saveOptions",options);});
    QObject::connect(&service,&AppService::preferencesChanged,&inspectionToolbar,[&]{QTimer::singleShot(0,&inspectionToolbar,[&]{inspectionToolbar.reloadSaveOptions(service.preferences().value("saveOptions").toMap());});});
    QObject::connect(&capture,&Capture::captured,&inspectionToolbar,[&]{inspectionToolbar.setBackground(provider->image,capture.geometry());});
    QObject::connect(&capture,&Capture::ready,&inspectionToolbar,[&]{if(capture.pixels().isEmpty())inspectionToolbar.setBackground({},{});});
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("inspectionToolbar",&inspectionToolbar);
    engine.addImageProvider("snapshot",provider);
    engine.rootContext()->setContextProperty("capture",&capture);
    engine.rootContext()->setContextProperty("annotations",&annotations);
    engine.rootContext()->setContextProperty("desktopShortcut",&shortcut);
    engine.rootContext()->setContextProperty("appService",&service);
    QObject::connect(&engine,&QQmlApplicationEngine::objectCreationFailed,&app,[]{QGuiApplication::exit(1);},Qt::QueuedConnection);
    engine.load(QUrl("qrc:/qml/Main.qml"));
    QObject::connect(&server,&QLocalServer::newConnection,&engine,[&]{auto socket=server.nextPendingConnection();QObject::connect(socket,&QLocalSocket::readyRead,&engine,[&,socket]{auto message=socket->readAll();if(!engine.rootObjects().isEmpty())QMetaObject::invokeMethod(engine.rootObjects().first(),message=="settings"?"openSettings":"showMain");socket->disconnectFromServer();});QObject::connect(socket,&QLocalSocket::disconnected,socket,&QObject::deleteLater);});
    if(app.arguments().contains("--settings")&&!engine.rootObjects().isEmpty())QTimer::singleShot(150,&engine,[&]{QMetaObject::invokeMethod(engine.rootObjects().first(),"openSettings");});
    return app.exec();
}
