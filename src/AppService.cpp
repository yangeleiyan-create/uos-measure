#include <DSettingsOption>
#include <DSettingsWidgetFactory>
#include <DLabel>
#include <QApplication>
#include <QPushButton>
#include <QTimer>
#include <QEvent>

#include <DFontSizeManager>
#include <QCheckBox>
#include <QComboBox>
#include "AppService.h"
#include <DFileDialog>
#include <QDateTime>
#include <QFileInfo>
#include <QDesktopServices>
#include <QCursor>
#include <QImage>
#include <QPixmap>
#include <QDBusInterface>
#include <QDBusReply>
#include <X11/Xcursor/Xcursor.h>
#undef CursorShape

void AppService::setCanvasCursor(QQuickItem *item,bool picking,int shape){
    if(!item)return;
    if(!picking){item->setCursor(QCursor(static_cast<Qt::CursorShape>(shape)));return;}
    // Reuse the desktop cursor image and its hotspot, not an action icon.
    QDBusInterface appearance("org.deepin.dde.Appearance1","/org/deepin/dde/Appearance1","org.deepin.dde.Appearance1");
    const QByteArray theme=appearance.property("CursorTheme").toString().toUtf8();
    const qreal ratio=item->window()?item->window()->devicePixelRatio():1;
    Display *display=XOpenDisplay(nullptr);
    const int size=display?XcursorGetDefaultSize(display):24;
    XcursorImage *native=XcursorLibraryLoadImage("color-picker",theme.isEmpty()?nullptr:theme.constData(),qRound(size*ratio));
    if(display)XCloseDisplay(display);
    if(!native){qWarning()<<"System color-picker cursor unavailable";item->setCursor(QCursor(Qt::CrossCursor));return;}
    QImage image(reinterpret_cast<const uchar*>(native->pixels),native->width,native->height,QImage::Format_ARGB32_Premultiplied);
    QPixmap pixmap=QPixmap::fromImage(image.copy());pixmap.setDevicePixelRatio(ratio);
    item->setCursor(QCursor(pixmap,qRound(native->xhot/ratio),qRound(native->yhot/ratio)));
    XcursorImageDestroy(native);
}


void AppService::syncSettings(){
    if(!settingsModel || syncingSettings)return;
    syncingSettings=true;
    for(const auto &option:settingsModel->options()){
        const QString key=option->key().section('.',-1);
        if(!preferences().contains(key))continue;
        QVariant value=preferences().value(key);
        if(key=="logical")value=value.toBool()?1:0;
        if(key=="zoom")value=QList<int>{2,4,8}.indexOf(value.toInt());
        option->setValue(value);
    }
    syncingSettings=false;
}

void AppService::updateShortcutRecording(){
    auto recorder=settingsDialog?settingsDialog->findChild<QWidget*>("OptionShortcutEdit"):nullptr;
    auto focused=QApplication::focusWidget();
    shortcut->setRecording(recorder && settingsDialog->isVisible() && settingsDialog->isActiveWindow()
                          && focused && (focused==recorder || recorder->isAncestorOf(focused)),preferences().value("shortcut").toString());
}

bool AppService::eventFilter(QObject *object,QEvent *event){
    if(object==settingsDialog.get() && (event->type()==QEvent::WindowDeactivate || event->type()==QEvent::Hide))
        shortcut->setRecording(false,preferences().value("shortcut").toString());
    if(object==settingsDialog.get() && event->type()==QEvent::Hide)
        QTimer::singleShot(0,this,[this]{emit settingsClosed();});
    if(object==settingsDialog.get() && event->type()==QEvent::WindowActivate)
        QTimer::singleShot(0,this,&AppService::updateShortcutRecording);
    return QObject::eventFilter(object,event);
}

void AppService::hideSettings(){if(settingsDialog)settingsDialog->hide();}

void AppService::showSettings(QQuickWindow *parent){
    if(!parent)return;
    if(!settingsDialog){
        // Reuse the complete DTK Widgets settings layout and option factory. No custom row painting.
        settingsModel=Dtk::Core::DSettings::fromJson(R"json({
  "groups": [
    {
      "key": "measurement",
      "name": "基础设置",
      "groups": [
        {
          "key": "units",
          "name": "尺寸计算",
          "options": [
            {
              "key": "logical",
              "name": "尺寸计算方式",
              "type": "combobox",
              "items": [
                "屏幕原始像素",
                "按系统缩放换算"
              ],
              "default": 1
            }
          ]
        },
        {
          "key": "lens",
          "name": "放大镜",
          "options": [
            {
              "key": "zoom",
              "name": "放大镜倍率",
              "type": "combobox",
              "items": [
                "2 倍",
                "4 倍",
                "8 倍"
              ],
              "default": 1
            },
            {
              "key": "autoMagnifier",
              "text": "测量时自动显示放大镜",
              "type": "checkbox",
              "default": true
            }
          ]
        }
      ]
    },
    {
      "key": "shortcuts",
      "name": "快捷键",
      "groups": [
        {
          "key": "global",
          "name": "开始测量",
          "options": [
            {
              "key": "shortcut",
              "name": "开始测量",
              "type": "shortcut",
              "default": "Ctrl+Alt+M"
            },
            {
              "key": "status",
              "type": "note",
              "default": ""
            }
          ]
        }
      ]
    },
    {
      "key": "general",
      "name": "通用",
      "groups": [
        {
          "key": "behavior",
          "name": "启动与关闭",
          "options": [
            {
              "key": "closeAction",
              "name": "关闭主窗口时",
              "type": "combobox",
              "items": ["每次询问", "最小化到系统托盘", "退出应用"],
              "default": 0
            },
            {
              "key": "startup",
              "text": "登录后自动启动",
              "type": "checkbox",
              "default": false
            },
            {
              "key": "trayNote",
              "type": "note",
              "default": ""
            }
          ]
        }
      ]
    }
  ]
})json");
        settingsModel->setParent(this);
        settingsDialog=std::make_unique<Dtk::Widget::DSettingsDialog>();
        settingsDialog->setObjectName("settingsWindow");
        settingsDialog->setWindowTitle(QString());
        settingsDialog->setAccessibleName("设置");
        settingsDialog->setIcon(QIcon(":/assets/logo.png"));
        settingsDialog->installEventFilter(this);
        // The stock factory has no wrapping explanatory-text option. Use DLabel, not a new control.
        settingsDialog->widgetFactory()->registerWidget("note",std::function<Dtk::Widget::DSettingsWidgetFactory::ItemCreateHandler>([](QObject *object){
            auto option=qobject_cast<Dtk::Core::DSettingsOption*>(object);
            auto label=new Dtk::Widget::DLabel;
            label->setWordWrap(true);
            label->setTextFormat(Qt::PlainText);
            label->setText(option->value().toString());
            label->setForegroundRole(Dtk::Gui::DPalette::TextTips);
            Dtk::Widget::DFontSizeManager::instance()->bind(label,Dtk::Widget::DFontSizeManager::T7);
            QObject::connect(option,&Dtk::Core::DSettingsOption::valueChanged,label,[label](const QVariant &v){label->setText(v.toString());});
            return qMakePair(static_cast<QWidget*>(label),static_cast<QWidget*>(nullptr));
        }));
        syncSettings();
        settingsModel->setOption("general.behavior.trayNote",trayAvailable()?"可在关闭时选择最小化到托盘或退出；选择“不再询问”后，可在这里修改。":"当前系统托盘不可用，关闭时会提示选择退出。");
        settingsModel->setOption("shortcuts.global.status",shortcut->status());
        settingsDialog->updateSettings(settingsModel);
        for(auto combo:settingsDialog->findChildren<QComboBox*>()){
            if(combo->findText("按系统缩放换算")>=0)combo->setToolTip("界面走查用换算尺寸；检查截图像素用原始像素。");
            if(combo->findText("4 倍")>=0)combo->setToolTip("仅放大局部预览，不影响测量数值。");
        }
        // Keep DTK's reset button, spacing and placement; route its action through transactional preferences.
        if(auto reset=settingsDialog->findChild<QPushButton*>("SettingsContentReset")){
            disconnect(reset,&QPushButton::released,nullptr,nullptr);
            connect(reset,&QPushButton::released,this,&AppService::defaults);
        }
        connect(settingsModel,&Dtk::Core::DSettings::valueChanged,this,[this](const QString &path,const QVariant &input){
            if(syncingSettings)return;
            const QString key=path.section('.',-1);
            if(!preferences().contains(key))return;
            QVariant value=input;
            if(key=="logical")value=input.toInt()==1;
            if(key=="zoom")value=QList<int>{2,4,8}.value(input.toInt(),4);
            set(key,value);
            syncSettings(); // Restore the editor value after validation or persistence failure.
        });
        connect(this,&AppService::preferencesChanged,this,&AppService::syncSettings);
        connect(shortcut,&DesktopShortcut::statusChanged,this,[this]{settingsModel->setOption("shortcuts.global.status",shortcut->status());});
        connect(this,&AppService::saveFailed,this,[this](const QString &message){settingsModel->setOption("shortcuts.global.status",message);});
        connect(qApp,&QApplication::focusChanged,this,[this]{updateShortcutRecording();});
    }
    syncSettings();
    settingsDialog->winId();settingsDialog->windowHandle()->setTransientParent(parent);
    settingsDialog->show();settingsDialog->raise();settingsDialog->activateWindow();
}


QString AppService::chooseImageFile(QQuickWindow *parent,const QString &directory,const QString &initial){
    const QString name=QString("界面测量_%1.png").arg(QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss_zzz"));
    if(!directory.isEmpty()){
        // Fixed locations never silently overwrite an earlier export.
        QDir dir(directory);QString path=dir.filePath(name);int suffix=1;
        while(QFileInfo::exists(path))path=dir.filePath(QFileInfo(name).completeBaseName()+QString("_%1.png").arg(suffix++));
        return path;
    }
    QString folder=initial;
    if(!QFileInfo(folder).isDir())folder=QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    // The native file-manager dialog is a different window. Hide the bypass-WM
    // canvas temporarily so it cannot cover the dialog; keep the same snapshot/model.
    const bool visible=parent && parent->isVisible();
    if(visible)parent->hide();
    QString filter="PNG (*.png)";
    QString path=Dtk::Widget::DFileDialog::getSaveFileName(nullptr,"保存图片",QDir(folder).filePath(name),
                                                       "PNG (*.png);;JPEG (*.jpg *.jpeg);;BMP (*.bmp)",&filter);
    if(!path.isEmpty() && QFileInfo(path).suffix().isEmpty())path+=filter.startsWith("JPEG")?".jpg":filter.startsWith("BMP")?".bmp":".png";
    if(visible && parent){parent->show();parent->raise();parent->requestActivate();}
    return path;
}

QString AppService::savedImageMessage(const QString &path) const {
    const QFileInfo file(path);
    return "已保存至 "+file.dir().dirName()+"/"+file.fileName();
}
QString AppService::openImageLocation(const QString &path){
    if(path.isEmpty())return "还没有已保存的图片。";
    const QFileInfo folder(QFileInfo(path).absolutePath());
    if(!folder.isDir())return "保存文件夹已不存在，请重新选择位置保存。";
    if(!QDesktopServices::openUrl(QUrl::fromLocalFile(folder.absoluteFilePath())))return "无法打开文件管理器，请稍后重试。";
    return {};
}
