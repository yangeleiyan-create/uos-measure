#include "DesktopShortcut.h"
#include <QSocketNotifier>
#include <QDBusInterface>
#include <QVariant>
#include <QDebug>
#include <QKeySequence>
#include <QSettings>
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/keysym.h>
namespace { bool grabFailed=false; int grabError(Display*,XErrorEvent*) {grabFailed=true;return 0;} }
struct DesktopShortcut::Impl {
    Display *display=nullptr;
    Window root=0, previous=0;
    int key=0;
    unsigned modifiers=0;
    bool recording=false;
    QString status;
};
DesktopShortcut::DesktopShortcut():d(std::make_unique<Impl>()) {
    d->display=XOpenDisplay(nullptr);
    if(!d->display){d->status="全局快捷键不可用：无法连接 X11。";return;}
    d->root=DefaultRootWindow(d->display);
    configure(QSettings().value("shortcut","Ctrl+Alt+M").toString());
    auto notifier=new QSocketNotifier(ConnectionNumber(d->display),QSocketNotifier::Read,this);
    connect(notifier,&QSocketNotifier::activated,this,[this]{
        while(XPending(d->display)) {
            XEvent e;XNextEvent(d->display,&e);if(e.type!=KeyPress || d->recording)continue;
            QDBusInterface session("org.deepin.dde.SessionManager1","/org/deepin/dde/SessionManager1","org.deepin.dde.SessionManager1");
            if(session.isValid() && session.property("Locked").toBool())continue;
            qInfo()<<"GLOBAL_SHORTCUT_ACTIVATED";
            emit activated();
        }
    });
}
bool DesktopShortcut::configure(const QString &sequence){
    if(!d->display)return false;
    QKeySequence seq(sequence,QKeySequence::PortableText);
    if(seq.count()!=1){d->status="请设置一个带 Ctrl、Alt 或 Super 的组合键。";emit statusChanged();return false;}
    if(QStringList{"Ctrl+C","Ctrl+Z","Ctrl+Shift+Z"}.contains(seq.toString(QKeySequence::PortableText))){d->status="此快捷键用于复制或撤销，请选择其他开始测量快捷键。";emit statusChanged();return false;}
    auto combination=seq[0];auto qtmods=combination.keyboardModifiers();
    if((qtmods&Qt::ControlModifier)&&(qtmods&Qt::AltModifier)&&combination.key()>=Qt::Key_F1&&combination.key()<=Qt::Key_F35){d->status="Ctrl+Alt+功能键用于系统终端切换，请换用字母组合。";emit statusChanged();return false;}
    if(!(qtmods&(Qt::ControlModifier|Qt::AltModifier|Qt::MetaModifier))){d->status="快捷键需包含 Ctrl、Alt 或 Super。";emit statusChanged();return false;}
    unsigned mods=0;if(qtmods&Qt::ControlModifier)mods|=ControlMask;if(qtmods&Qt::AltModifier)mods|=Mod1Mask;if(qtmods&Qt::MetaModifier)mods|=Mod4Mask;if(qtmods&Qt::ShiftModifier)mods|=ShiftMask;
    const int qtkey=combination.key();QString symbol;
    if(qtkey>=Qt::Key_A&&qtkey<=Qt::Key_Z)symbol=QChar('a'+qtkey-Qt::Key_A);
    else if(qtkey>=Qt::Key_0&&qtkey<=Qt::Key_9)symbol=QChar('0'+qtkey-Qt::Key_0);
    else if(qtkey>=Qt::Key_F1&&qtkey<=Qt::Key_F35)symbol="F"+QString::number(qtkey-Qt::Key_F1+1);
    else {d->status="暂支持字母、数字或 F 功能键组合。";emit statusChanged();return false;}
    const int key=XKeysymToKeycode(d->display,XStringToKeysym(symbol.toLatin1().constData()));
    if(!key){d->status="当前键盘不支持这个按键。";emit statusChanged();return false;}
    if(key==d->key&&mods==d->modifiers){d->status=sequence+"：开始测量；Esc 返回。";emit statusChanged();return true;}
    auto old=XSetErrorHandler(grabError);grabFailed=false;
    for(unsigned locks:{0u,unsigned(LockMask),unsigned(Mod2Mask),unsigned(LockMask|Mod2Mask)})XGrabKey(d->display,key,mods|locks,d->root,False,GrabModeAsync,GrabModeAsync);
    XSync(d->display,False);XSetErrorHandler(old);
    if(grabFailed){for(unsigned locks:{0u,unsigned(LockMask),unsigned(Mod2Mask),unsigned(LockMask|Mod2Mask)})XUngrabKey(d->display,key,mods|locks,d->root);d->status=sequence+" 已被占用，原快捷键保持不变。";emit statusChanged();return false;}
    if(d->key)for(unsigned locks:{0u,unsigned(LockMask),unsigned(Mod2Mask),unsigned(LockMask|Mod2Mask)})XUngrabKey(d->display,d->key,d->modifiers|locks,d->root);
    if(d->recording){for(unsigned locks:{0u,unsigned(LockMask),unsigned(Mod2Mask),unsigned(LockMask|Mod2Mask)})XUngrabKey(d->display,key,mods|locks,d->root);XFlush(d->display);}
    d->key=key;d->modifiers=mods;d->status=sequence+"：开始测量；Esc 返回。";emit statusChanged();return true;
}
DesktopShortcut::~DesktopShortcut(){if(d->display)XCloseDisplay(d->display);}
QString DesktopShortcut::status() const{return d->status;}
void DesktopShortcut::setRecording(bool recording,const QString &sequence){
    if(recording==d->recording)return;
    d->recording=recording;
    if(!d->display)return;
    if(recording){
        if(d->key)for(unsigned locks:{0u,unsigned(LockMask),unsigned(Mod2Mask),unsigned(LockMask|Mod2Mask)})XUngrabKey(d->display,d->key,d->modifiers|locks,d->root);
        XFlush(d->display);
    }else{d->key=0;configure(sequence);}
}
void DesktopShortcut::rememberFocus(){
    d->previous=0;
    if(!d->display)return;
    Atom type;int format;unsigned long count,remaining;unsigned char *data=nullptr;
    if(XGetWindowProperty(d->display,d->root,XInternAtom(d->display,"_NET_ACTIVE_WINDOW",False),0,1,False,XA_WINDOW,&type,&format,&count,&remaining,&data)==Success && data && type==XA_WINDOW && format==32 && count==1)
        d->previous=*reinterpret_cast<Window*>(data);
    if(data)XFree(data);
}
void DesktopShortcut::restoreFocus(){
    const Window target=d->previous;
    d->previous=0;
    if(!d->display||target<=PointerRoot)return;
    XEvent event{};event.xclient.type=ClientMessage;event.xclient.window=target;
    event.xclient.message_type=XInternAtom(d->display,"_NET_ACTIVE_WINDOW",False);
    event.xclient.format=32;event.xclient.data.l[0]=1;event.xclient.data.l[1]=CurrentTime;
    XSendEvent(d->display,d->root,False,SubstructureRedirectMask|SubstructureNotifyMask,&event);XFlush(d->display);
}
