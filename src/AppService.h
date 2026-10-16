#pragma once
#include <QObject>
#include "PreferenceStore.h"
#include <QSaveFile>
#include <QSystemTrayIcon>
#include <QMenu>
#include <QActionGroup>
#include <QFile>
#include <QDir>
#include <QStandardPaths>
#include <QCoreApplication>
#include <DGuiApplicationHelper>
#include "DesktopShortcut.h"
#include "UserGuide.h"
#include <QQuickItem>
#include <QQuickWindow>
#include <DAboutDialog>
#include <DDialog>
#include <DColorDialog>
#include <memory>
#include <DSettingsDialog>
#include <DSettings>
class AppService : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool colorDialogVisible READ colorDialogVisible NOTIFY colorDialogVisibleChanged)
    Q_PROPERTY(bool discardDialogVisible READ discardDialogVisible NOTIFY discardDialogVisibleChanged)
    Q_PROPERTY(bool applicationMenuVisible READ applicationMenuVisible NOTIFY applicationMenuVisibleChanged)
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(QString helpText READ helpText NOTIFY preferencesChanged)
    Q_PROPERTY(QUrl helpDocumentUrl READ helpDocumentUrl NOTIFY preferencesChanged)
    Q_PROPERTY(QVariantMap preferences READ preferences NOTIFY preferencesChanged)
    Q_PROPERTY(bool trayAvailable READ trayAvailable CONSTANT)
    PreferenceStore settings;
    bool backgroundNotified=false;
    DesktopShortcut *shortcut;
    QSystemTrayIcon tray;
    QMenu menu;
    QMenu applicationMenu;
    std::unique_ptr<Dtk::Widget::DAboutDialog> aboutDialog;
    std::unique_ptr<Dtk::Widget::DDialog> discardDialog;
    std::unique_ptr<Dtk::Widget::DColorDialog> colorDialog;
    std::unique_ptr<Dtk::Widget::DSettingsDialog> settingsDialog;
    QPointer<Dtk::Core::DSettings> settingsModel;
    bool syncingSettings=false;
    void syncSettings();
    void updateShortcutRecording();
    bool eventFilter(QObject *object,QEvent *event) override;
    int colorObjectId=0;
    QMenu *themeMenu=nullptr;
    QList<QAction*> themes;
public:
    AppService(DesktopShortcut *s):shortcut(s){
        tray.setIcon(QIcon(":/assets/logo.png"));tray.setToolTip("界面测量助手");
        connect(menu.addAction("开始测量"),&QAction::triggered,this,[this]{emit measureRequested();});
        menu.addSeparator();connect(menu.addAction("打开主窗口"),&QAction::triggered,this,&AppService::showRequested);
        applicationMenu.setObjectName("applicationMenu");
        auto settingsAction=applicationMenu.addAction("设置");
        connect(settingsAction,&QAction::triggered,this,&AppService::settingsRequested);
        menu.addAction(settingsAction);
        themeMenu=applicationMenu.addMenu("主题");
        themeMenu->setObjectName("themeMenu");
        auto themeGroup=new QActionGroup(themeMenu);
        for(const auto &entry:{qMakePair(QString("浅色"),1),qMakePair(QString("深色"),2),qMakePair(QString("跟随系统"),0)}){
            auto action=themeMenu->addAction(entry.first);action->setCheckable(true);action->setData(entry.second);
            themeGroup->addAction(action);themes<<action;
            connect(action,&QAction::triggered,this,[this,action]{set("theme",action->data());});
        }
        applicationMenu.addSeparator();menu.addSeparator();
        auto helpAction=applicationMenu.addAction("帮助");
        connect(helpAction,&QAction::triggered,this,&AppService::helpRequested);menu.addAction(helpAction);
        auto aboutAction=applicationMenu.addAction("关于");
        connect(aboutAction,&QAction::triggered,this,&AppService::aboutRequested);menu.addAction(aboutAction);
        auto quitAction=applicationMenu.addAction("退出");
        connect(quitAction,&QAction::triggered,this,&AppService::quitRequested);menu.addSeparator();menu.addAction(quitAction);
        // aboutToShow/Hide are emitted before QWidget's visible state changes.
        connect(&applicationMenu,&QMenu::aboutToShow,this,[this]{QMetaObject::invokeMethod(this,&AppService::applicationMenuVisibleChanged,Qt::QueuedConnection);});
        connect(&applicationMenu,&QMenu::aboutToHide,this,[this]{QMetaObject::invokeMethod(this,&AppService::applicationMenuVisibleChanged,Qt::QueuedConnection);});
        tray.setContextMenu(&menu);
        connect(&tray,&QSystemTrayIcon::activated,this,[this](QSystemTrayIcon::ActivationReason r){if(r==QSystemTrayIcon::Trigger)emit showRequested();});
        refresh();
        connect(Dtk::Gui::DGuiApplicationHelper::instance(),&Dtk::Gui::DGuiApplicationHelper::paletteTypeChanged,this,[this](Dtk::Gui::DGuiApplicationHelper::ColorType type){
            if(preferences().value("theme").toInt()!=int(type))set("theme",int(type));
        });
        if(!QCoreApplication::arguments().contains("--self-test"))tray.show();
    }
    Q_INVOKABLE QString openImageLocation(const QString &path);
    Q_INVOKABLE QString savedImageMessage(const QString &path) const;
    Q_INVOKABLE QString chooseImageFile(QQuickWindow *parent,const QString &directory,const QString &initial);
    Q_INVOKABLE void showSettings(QQuickWindow *parent);
    Q_INVOKABLE void hideSettings();
    Q_INVOKABLE void setCanvasCursor(QQuickItem *item,bool picking,int shape);
    QString version()const{return QCoreApplication::applicationVersion();}
    bool applicationMenuVisible()const{return applicationMenu.isVisible();}
    Q_INVOKABLE void showApplicationMenu(QQuickItem *anchor,const QPointF &position){
        if(!anchor || !anchor->window())return;
        applicationMenu.winId();
        applicationMenu.windowHandle()->setTransientParent(anchor->window());
        applicationMenu.popup(anchor->mapToGlobal(position).toPoint());
    }
    Q_INVOKABLE void closeApplicationMenu(){applicationMenu.close();}
    Q_INVOKABLE void showAbout(QQuickWindow *parent){
        if(!parent)return;
        if(!aboutDialog){
            aboutDialog=std::make_unique<Dtk::Widget::DAboutDialog>();
            aboutDialog->setObjectName("aboutWindow");
            // Keep both title areas empty, as in the calculator's DAboutDialog.
            aboutDialog->setAccessibleName("关于");
            aboutDialog->setProductName(QGuiApplication::applicationDisplayName());
            aboutDialog->setProductIcon(QIcon(":/assets/logo.png"));
            aboutDialog->setVersion(version());
            aboutDialog->setDescription("辅助 UOS 原生界面走查，手动测量尺寸与间距，并复制带标注的截图。");
            aboutDialog->setWebsiteName("本地使用帮助");
            aboutDialog->setWindowModality(Qt::WindowModal);
        }
        aboutDialog->setWebsiteLink(helpDocumentUrl().toString());
        aboutDialog->winId();
        aboutDialog->windowHandle()->setTransientParent(parent);
        aboutDialog->show();
        aboutDialog->raise();
        aboutDialog->activateWindow();
    }
    bool colorDialogVisible()const{return colorDialog && colorDialog->isVisible();}
    Q_INVOKABLE void chooseRectangleColor(QQuickWindow *parent,QColor initial,int objectId){
        if(!parent)return;
        if(!colorDialog){
            colorDialog=std::make_unique<Dtk::Widget::DColorDialog>();
            colorDialog->setObjectName("rectangleColorDialog");
            connect(colorDialog.get(),&QDialog::finished,this,[this]{emit colorDialogVisibleChanged();});
            colorDialog->setWindowTitle("描边颜色");
            colorDialog->setWindowModality(Qt::ApplicationModal);
            colorDialog->setWindowFlags(colorDialog->windowFlags()|Qt::WindowStaysOnTopHint|Qt::BypassWindowManagerHint);
            connect(colorDialog.get(),&QColorDialog::colorSelected,this,[this](QColor color){emit rectangleColorSelected(colorObjectId,color);});
        }
        colorObjectId=objectId;colorDialog->setCurrentColor(initial);
        colorDialog->winId();colorDialog->windowHandle()->setTransientParent(parent);
        colorDialog->show();colorDialog->move(parent->geometry().center()-colorDialog->rect().center());
        colorDialog->raise();colorDialog->activateWindow();emit colorDialogVisibleChanged();
    }
    bool discardDialogVisible()const{return discardDialog && discardDialog->isVisible();}
    Q_INVOKABLE void confirmDiscard(QQuickWindow *parent){
        if(!parent || discardDialogVisible())return;
        if(!discardDialog){
            using Dtk::Widget::DDialog;
            discardDialog=std::make_unique<DDialog>("结束本轮标注？","还有未复制或保存的修改，退出后将丢弃本轮标注。");
            discardDialog->setObjectName("inspectionExitDialog");
            discardDialog->setIcon(QIcon(":/assets/logo.png"));
            discardDialog->addButton("取消",true,DDialog::ButtonNormal);
            discardDialog->addButton("退出并丢弃",false,DDialog::ButtonWarning);
            discardDialog->setWindowModality(Qt::ApplicationModal);
            // The capture overlay bypasses the WM; keep the native dialog above it.
            discardDialog->setWindowFlag(Qt::WindowStaysOnTopHint,true);
            discardDialog->setWindowFlag(Qt::BypassWindowManagerHint,true);
            connect(discardDialog.get(),&DDialog::visibleChanged,this,&AppService::discardDialogVisibleChanged);
            connect(discardDialog.get(),&QDialog::finished,this,[this](int result){emit discardDecision(result==1);});
        }
        discardDialog->winId();discardDialog->windowHandle()->setTransientParent(parent);
        discardDialog->show();discardDialog->move(parent->position()+QPoint((parent->width()-discardDialog->width())/2,(parent->height()-discardDialog->height())/2));
        discardDialog->raise();discardDialog->activateWindow();
    }
    QString helpText()const{return UserGuide::text(preferences().value("shortcut").toString());}
    QUrl helpDocumentUrl()const{return UserGuide::document(preferences().value("shortcut").toString());}
    bool trayAvailable()const{return QSystemTrayIcon::isSystemTrayAvailable();}
    QVariantMap preferences()const{return settings.values();}
    Q_INVOKABLE bool set(const QString &key,const QVariant &value){
        if(!PreferenceStore::valid(key,value)){emit saveFailed("设置值无效。");emit preferencesChanged();return false;}
        const QVariant previous=preferences().value(key);
        if(previous==value)return true;
        if(key=="shortcut"&&!shortcut->configure(value.toString())){emit preferencesChanged();return false;}
        QString path;QByteArray oldContent;bool oldExists=false;
        auto writeFile=[](const QString &path,const QByteArray &data){QSaveFile f(path);return f.open(QIODevice::WriteOnly)&&f.write(data)==data.size()&&f.commit();};
        if(key=="startup"){
            const QString folder=QStandardPaths::writableLocation(QStandardPaths::ConfigLocation)+"/autostart";
            path=folder+"/uos-measure.desktop";QFile old(path);oldExists=old.exists();
            if(oldExists){if(!old.open(QIODevice::ReadOnly)){emit saveFailed("无法读取开机启动配置。");emit preferencesChanged();return false;}oldContent=old.readAll();old.close();}
            bool ok=true;
            if(value.toBool()){
                QString exe=QCoreApplication::applicationFilePath();exe.replace("\\","\\\\");exe.replace("\"","\\\"");exe.replace("%","%%");exe.replace("$","\\$");exe.replace("`","\\`");
                ok=QDir().mkpath(folder)&&writeFile(path,("[Desktop Entry]\nType=Application\nName=界面测量助手\nExec=\""+exe+"\" --background\nX-GNOME-Autostart-enabled=true\n").toUtf8());
            }else if(oldExists)ok=QFile::remove(path);
            if(!ok){emit saveFailed("无法更新开机启动配置。");emit preferencesChanged();return false;}
        }
        if(!settings.set(key,value)){
            bool restored=true;
            if(key=="shortcut")restored=shortcut->configure(previous.toString());
            if(!path.isEmpty())restored=oldExists?writeFile(path,oldContent):(!QFile::exists(path)||QFile::remove(path));
            refresh();
            emit saveFailed(restored?"设置保存失败，已保留原设置。":"设置保存失败，恢复未完成，请检查设置。 ");emit preferencesChanged();return false;
        }
        refresh();emit preferencesChanged();return true;
    }
    Q_INVOKABLE void defaults(){const auto values=PreferenceStore::defaults();for(auto i=values.begin();i!=values.end();++i)if(!set(i.key(),i.value()))break;}
    Q_INVOKABLE void notifyBackground(){tray.showMessage("界面测量助手","已留在托盘，左键单击尺子图标打开主窗口，右键显示菜单。",QSystemTrayIcon::Information,2500);}
    Q_INVOKABLE bool closeToTray(){if(!trayAvailable()||!preferences().value("stay").toBool())return false;if(!backgroundNotified){notifyBackground();backgroundNotified=true;}return true;}
    Q_INVOKABLE bool background()const{return QCoreApplication::arguments().contains("--background");}
    void refresh(){
        using Dtk::Gui::DGuiApplicationHelper;int theme=preferences().value("theme").toInt();
        if(QCoreApplication::arguments().contains("--dark"))theme=2;if(QCoreApplication::arguments().contains("--light"))theme=1;
        for(auto action:themes)action->setChecked(action->data().toInt()==theme);
        auto helper=DGuiApplicationHelper::instance();if(int(helper->paletteType())!=theme)helper->setPaletteType(static_cast<DGuiApplicationHelper::ColorType>(theme));
    }
signals:
    void colorDialogVisibleChanged();
    void discardDialogVisibleChanged();
    void discardDecision(bool discard);
    void rectangleColorSelected(int objectId,QColor color);
    void applicationMenuVisibleChanged();
    void saveFailed(QString message);
    void preferencesChanged();
    void quitRequested();
    void measureRequested();
    void settingsRequested();
    void showRequested();
    void helpRequested();
    void aboutRequested();
};
