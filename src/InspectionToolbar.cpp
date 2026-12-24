// Property-strip assembly adapted from deepin-screen-recorder 6.6.33 ShotToolWidget.
// SPDX-FileCopyrightText: 2022 UnionTech Software Technology Co., Ltd.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "InspectionToolbar.h"
#include <QElapsedTimer>
#include "../third_party/deepin-screen-recorder/src/widgets/tooltips.h"
#include <QGuiApplication>
#include "../third_party/deepin-screen-recorder/src/widgets/toolbutton.h"
#include "../third_party/deepin-screen-recorder/src/widgets/toolbar.h"
#include "../third_party/deepin-screen-recorder/src/widgets/colortoolwidget.h"
#include <DFloatingWidget>
#include <DBlurEffectWidget>
#include <DFloatingMessage>
#include <DComboBox>
#include <DToolButton>

#include <QMenu>
#include <QActionGroup>
#include <DSlider>
#include <DLabel>
#include <DPushButton>
#include <DVerticalLine>
#include <DGuiApplicationHelper>
#include <DIconTheme>
#include <QApplication>
#include <QButtonGroup>
#include <DCheckBox>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QScreen>
#include <QSlider>
#include <QTimer>
#include <QSignalBlocker>
#include <QFileInfo>
#include <QStandardPaths>
#include "../third_party/deepin-screen-recorder/src/widgets/savebutton.h"
#include "../third_party/deepin-screen-recorder/src/widgets/savemenumanager.h"

#include <X11/Xlib.h>
#include <X11/Xatom.h>
#undef None
#undef Status
#undef Bool
#undef CursorShape
#undef KeyPress
#undef KeyRelease

using namespace Dtk::Widget;
using Dtk::Gui::DGuiApplicationHelper;
using Dtk::Gui::DIconTheme::findQIcon;
namespace {
// Upstream ShotToolWidget::initTextLabel and initThicknessLabel (6.6.33).
const QList<int> fontSizes{9,10,12,14,18,24,36,48,64,72,96};
const QList<int> lineWidths{1,2,4}; // Preserve measurement model semantics.
}
struct InspectionToolbar::Ui {
    ToolBarWidget panel;
    ToolBarWidget propertyPanel{nullptr,true};
    QImage background;QRect backgroundGeometry;
    QHash<QWidget*,QRect> backgroundAreas;
    QButtonGroup tools,thickness,modes;
    QHash<QString,ToolButton*> actions;
    QWidget *content=nullptr;
    QWidget *properties=nullptr,*stroke=nullptr,*text=nullptr,*picker=nullptr;
    DComboBox *lineStyle=nullptr,*format=nullptr;
    ToolButton *units=nullptr;
    QMenu *unitMenu=nullptr,*contextMenu=nullptr;
    QAction *logicalUnit=nullptr,*imageUnit=nullptr;
    DSlider *fontSize=nullptr;
    DCheckBox *bold=nullptr;
    ColorToolWidget *colors=nullptr;
    DLabel *sample=nullptr;
    SaveMenuManager *saveMenu=nullptr;
    std::unique_ptr<DFloatingMessage> feedback;
    QString lastNotice;
    DPushButton *feedbackAction=nullptr;
    QAction *openSavedLocation=nullptr,*retrySave=nullptr;
    QHBoxLayout *layout=nullptr;
    QHBoxLayout *row=nullptr;
    QList<QWidget*> annotationOrder,quickSeparators,annotationSeparators;
    ToolTips *hoverTip=nullptr;
    QTimer hoverDelay;
    QPointer<QWidget> hovered;
    int layoutMode=-1;
    int reservedHeight=0;
    bool showProperties=false;
    bool iconsInitialized=false,iconsDark=false,iconsAnnotation=false;
};
InspectionToolbar::InspectionToolbar(QObject *parent,const QVariantMap &saveConfig,std::function<bool(const QVariantMap &)> persist):QObject(parent),ui(std::make_unique<Ui>()){
    auto &u=*ui;
    u.panel.setObjectName("inspectionToolbar");
    u.propertyPanel.setObjectName("inspectionProperties");
    // Independent native surfaces keep the canvas keyboard focus and native tooltips.
    for(auto surface:{&u.panel,&u.propertyPanel}){
        surface->setWindowFlags(Qt::Tool|Qt::FramelessWindowHint|Qt::WindowStaysOnTopHint|Qt::BypassWindowManagerHint|Qt::WindowDoesNotAcceptFocus);
        surface->setAttribute(Qt::WA_ShowWithoutActivating);
        surface->setAttribute(Qt::WA_AlwaysShowToolTips);
        surface->setAttribute(Qt::WA_TranslucentBackground);
        surface->setCursor(Qt::ArrowCursor);
    }
    u.content=&u.panel;
    u.layout=u.panel.contentLayout();
    auto row=u.layout;u.row=row;
    row->setContentsMargins(6,0,10,0);
    row->setSpacing(0);
    auto button=[&](QString name,QString icon,QString tip,bool checked=false,bool upstream=true){
        auto b=new ToolButton(&u.panel);b->setObjectName(name);b->setAccessibleName(tip);b->setToolTip(tip);
        b->setFixedSize(36,36);b->setIconSize(QSize(16,16));Q_UNUSED(upstream);
        b->setIcon(findQIcon(icon));b->setCheckable(checked);row->addWidget(b);u.actions[name]=b;return b;
    };
    u.unitMenu=new QMenu(&u.panel);u.unitMenu->setObjectName("measurementUnitMenu");
    auto unitsGroup=new QActionGroup(u.unitMenu);
    u.logicalUnit=u.unitMenu->addAction("系统缩放");u.logicalUnit->setObjectName("logicalMeasurementUnit");
    u.imageUnit=u.unitMenu->addAction("屏幕原始像素");u.imageUnit->setObjectName("imageMeasurementUnit");
    for(auto action:{u.logicalUnit,u.imageUnit}){action->setCheckable(true);unitsGroup->addAction(action);}
    connect(u.logicalUnit,&QAction::triggered,this,[this]{send("logical",true);});
    connect(u.imageUnit,&QAction::triggered,this,[this]{send("logical",false);});
    u.units=new ToolButton(&u.panel);u.units->setObjectName("measurementUnits");u.units->setAccessibleName("测量单位");
    u.units->setToolButtonStyle(Qt::ToolButtonTextOnly);u.units->setCheckable(false);
    u.units->setProperty("compactMenuSpacing",true);
    u.units->setPopupMode(QToolButton::MenuButtonPopup);u.units->setMenu(u.unitMenu);u.units->setFixedHeight(36);u.units->setSizePolicy(QSizePolicy::Fixed,QSizePolicy::Fixed);row->addWidget(u.units);
    u.contextMenu=new QMenu(&u.panel);u.contextMenu->setObjectName("quickMeasurementContextMenu");
    for(const auto &entry:QList<QStringList>{{"截图标注","modeAnnotate"},{"保留当前标注继续测量","keep"},{"复制标注截图","copyImage"},{"重新测量当前选框","reset"}}){
        auto action=u.contextMenu->addAction(entry[0]);action->setObjectName(entry[1]);
        connect(action,&QAction::triggered,this,[this,name=entry[1]]{send(name);});
    }
    u.contextMenu->addSeparator();u.contextMenu->addMenu(u.unitMenu);u.contextMenu->addSeparator();
    connect(u.contextMenu->addAction("结束测量"),&QAction::triggered,this,[this]{send("finish");});
    for(auto menu:{u.unitMenu,u.contextMenu}){
        connect(menu,&QMenu::aboutToShow,this,[this]{QTimer::singleShot(0,this,[this]{emit menuVisibleChanged();});});
        connect(menu,&QMenu::aboutToHide,this,[this]{QTimer::singleShot(0,this,[this]{emit menuVisibleChanged();});});
    }
    for(const auto &entry:QList<QStringList>{{"modeQuick","measure","快速测量"},{"modeAnnotate","draw-rectangle","截图标注"}}){
        auto b=button(entry[0],entry[1],entry[2],true,false);u.modes.addButton(b);
        connect(b,&QAbstractButton::clicked,this,[this,key=entry[0]]{send(key);});
    }
    row->addWidget(new DVerticalLine(&u.panel));
    for(const auto &entry:QList<QPair<int,QString>>{{0,"edit-select-symbolic"},{1,"rectangle-normal"},{4,"Arrow-normal"},{5,"text"},{6,"gtk-color-picker"}}){
        const QString tip=QMap<int,QString>{{0,"选择／调整"},{1,"测量"},{4,"箭头"},{5,"文字"},{6,"取色"}}.value(entry.first);
        auto b=button("inspectionTool"+QString::number(entry.first),entry.second,tip,true,true);
        u.tools.addButton(b,entry.first);connect(b,&QAbstractButton::clicked,this,[this,id=entry.first]{send("tool",id);});
    }
    row->addWidget(new DVerticalLine(&u.panel));
    for(const auto &entry:QList<QStringList>{{"undo","edit-undo","撤销"},{"redo","edit-redo","重做"},{"delete","edit-delete","删除选中标注"},{"copyValue","edit-copy","复制选中内容"}}){
        auto b=button(entry[0],entry[1],entry[2],false,false);connect(b,&QAbstractButton::clicked,this,[this,key=entry[0]]{send(key);});
    }
    row->addWidget(new DVerticalLine(&u.panel));
    u.saveMenu=new SaveMenuManager(&u.panel,saveConfig,std::move(persist));
    u.saveMenu->getMenu()->addSeparator();
    u.openSavedLocation=u.saveMenu->getMenu()->addAction("打开上次保存位置");
    u.openSavedLocation->setObjectName("openSavedLocation");
    u.retrySave=u.saveMenu->getMenu()->addAction("重新选择位置并保存…");
    u.retrySave->setObjectName("retrySaveImage");u.retrySave->setVisible(false);
    connect(u.openSavedLocation,&QAction::triggered,this,[this]{send("openSavedLocation");},Qt::QueuedConnection);
    connect(u.retrySave,&QAction::triggered,this,[this]{send("retrySaveImage");},Qt::QueuedConnection);
    auto save=new SaveButton(&u.panel);save->setObjectName("saveInspectionImage");
    save->setCheckable(false);save->setAccessibleName("保存图片");save->setToolTip("保存图片（Ctrl+S），继续编辑");
    save->setSaveIcon(findQIcon("save"));save->setListIcon(QIcon(":/assets/icons/save-dropdown.svg"));
    save->setOptionsMenu(u.saveMenu->getMenu());row->addWidget(save);u.actions["saveInspectionImage"]=save;
    // Let the upstream release handler clear its pressed state before opening a dialog.
    connect(save,&SaveButton::saveAction,this,[this]{send("saveImage");},Qt::QueuedConnection);
    connect(u.saveMenu,&SaveMenuManager::persistenceFailed,this,[this]{emit action("savePreferenceFailed",{});});
    auto copy=button("copyInspectionImage","confirm","复制图片，继续编辑");
    connect(copy,&QAbstractButton::clicked,this,[this]{send("copyImage");});
    auto settings=button("measurementSettings","preferences-system","设置",false,false);
    connect(settings,&QAbstractButton::clicked,this,[this]{send("settings");});
    auto finish=button("finishInspection","close","结束标注");
    connect(finish,&QAbstractButton::clicked,this,[this]{send("finish");});

    for(int i=0;i<row->count();++i)if(auto line=qobject_cast<DVerticalLine*>(row->itemAt(i)->widget()))u.annotationSeparators<<line;
    auto endSeparator=new DVerticalLine(u.content);row->addWidget(endSeparator);u.annotationSeparators<<endSeparator;
    // Native VLine centers its 1px stroke, leaving 6px clear space on each side.
    for(int i=0;i<u.annotationSeparators.size();++i){auto line=qobject_cast<QFrame*>(u.annotationSeparators[i]);line->setObjectName("annotationSeparator"+QString::number(i));line->setFixedSize(13,20);line->setFrameShadow(QFrame::Plain);}
    u.annotationOrder={u.units,u.annotationSeparators[0],u.actions["inspectionTool0"],u.actions["inspectionTool1"],u.actions["inspectionTool5"],u.actions["inspectionTool4"],u.actions["inspectionTool6"],u.annotationSeparators[1],u.actions["undo"],u.actions["redo"],u.actions["delete"],u.annotationSeparators[2],u.actions["modeQuick"],u.actions["measurementSettings"],u.actions["saveInspectionImage"],u.annotationSeparators[3],u.actions["finishInspection"],u.actions["copyInspectionImage"]};
    for(int i=0;i<3;++i){auto line=new DVerticalLine(u.content);line->setObjectName("quickSeparator"+QString::number(i));line->setFixedSize(13,20);line->setFrameShadow(QFrame::Plain);line->hide();row->addWidget(line,0,Qt::AlignVCenter);u.quickSeparators<<line;}


    u.properties=&u.propertyPanel;auto props=u.propertyPanel.contentLayout();
    u.stroke=new QWidget(u.properties);auto stroke=new QHBoxLayout(u.stroke);stroke->setContentsMargins(0,0,0,0);
    // Adapted from upstream ShotToolWidget::initThicknessLabel: keep its actual
    // ToolButton, icon names, dimensions and exclusive group; replace ConfigSettings callback.
    const QStringList names{"small","medium","big"};
    for(int i=0;i<names.size();++i){
        auto b=new ToolButton(u.stroke);b->setObjectName("strokeWidth"+QString::number(lineWidths[i]));
        b->setToolTip(QStringList{"细","中","粗"}[i]);b->setFixedSize(36,36);b->setIconSize(QSize(30,30));
        b->setIcon(findQIcon(QString("brush %1_normal").arg(names[i])));u.thickness.addButton(b,i);stroke->addWidget(b);
        connect(b,&QAbstractButton::clicked,this,[this,i]{send("strokeWidth",lineWidths[i]);});
    }
    u.lineStyle=new DComboBox(u.stroke);u.lineStyle->setObjectName("rectangleLineStyle");u.lineStyle->addItems({"实线","虚线"});u.lineStyle->setFocusPolicy(Qt::NoFocus);stroke->addWidget(u.lineStyle);
    connect(u.lineStyle,&QComboBox::activated,this,[this](int i){send("strokeStyle",i==0?"solid":"dashed");});props->addWidget(u.stroke);

    u.text=new QWidget(u.properties);auto text=new QHBoxLayout(u.text);text->setContentsMargins(0,0,0,0);
    // Upstream text size stops and DSlider assembly; no global-cursor Slider wrapper.
    u.fontSize=new DSlider(Qt::Horizontal,u.text);u.fontSize->setObjectName("annotationFontSize");
    u.fontSize->setMinimum(0);u.fontSize->setMaximum(fontSizes.size()-1);u.fontSize->slider()->setTickInterval(1);
    u.fontSize->setLeftIcon(findQIcon("Aa small_normal"));u.fontSize->setRightIcon(findQIcon("Aa big_normal"));u.fontSize->setIconSize(QSize(30,30));
    // Preserve the native slider's preferred width instead of shrinking it for Bold.
    u.fontSize->slider()->setMinimumWidth(u.fontSize->slider()->sizeHint().width());
    u.fontSize->setMouseWheelEnabled(true);u.fontSize->slider()->setFocusPolicy(Qt::NoFocus);u.fontSize->setToolTip("调整字号");text->addWidget(u.fontSize);
    connect(u.fontSize,&DSlider::valueChanged,this,[this](int i){send("fontPixels",fontSizes.value(i,14));});
    u.bold=new DCheckBox("加粗",u.text);u.bold->setFocusPolicy(Qt::NoFocus);text->addWidget(u.bold);connect(u.bold,&DCheckBox::clicked,this,[this](bool value){send("bold",value);});props->addWidget(u.text);
    u.colors=new ColorToolWidget(u.properties);props->addWidget(u.colors);
    connect(u.colors,&ColorToolWidget::colorChecked,this,[this](QString color){send("color",color);});
    auto custom=new ToolButton(u.properties);custom->setObjectName("rectangleLineColor");custom->setText("更多颜色");custom->setCheckable(false);props->addWidget(custom);
    connect(custom,&QAbstractButton::clicked,this,[this]{send("customColor");});u.actions["customColor"]=custom;
    u.picker=new QWidget(u.properties);auto picker=new QHBoxLayout(u.picker);picker->setContentsMargins(0,0,0,0);
    u.format=new DComboBox(u.picker);u.format->addItems({"HEX","RGB"});u.format->setFocusPolicy(Qt::NoFocus);picker->addWidget(u.format);
    connect(u.format,&QComboBox::activated,this,[this](int i){send("format",i==0?"HEX":"RGB");});
    u.sample=new DLabel(u.picker);picker->addWidget(u.sample);props->addWidget(u.picker);
    u.feedback=std::make_unique<DFloatingMessage>(DFloatingMessage::TransientType);
    u.feedback->setWindowFlags(u.panel.windowFlags());
    u.feedback->setAttribute(Qt::WA_ShowWithoutActivating);
    u.feedback->setAttribute(Qt::WA_TranslucentBackground);
    u.feedback->setFocusPolicy(Qt::NoFocus);
    u.feedback->setDuration(3000);
    u.feedback->setObjectName("inspectionFeedback");
    u.feedbackAction=new DPushButton(u.feedback.get());u.feedbackAction->setObjectName("inspectionFeedbackAction");
    u.feedbackAction->setFocusPolicy(Qt::NoFocus);u.feedback->setWidget(u.feedbackAction);u.feedbackAction->hide();
    connect(u.feedbackAction,&QPushButton::clicked,this,[this]{send(current.value("noticeAction").toString());},Qt::QueuedConnection);
    u.feedback->hide();
    u.units->setToolTip("测量单位");
    u.hoverTip=new ToolTips({}, &u.panel);
    u.hoverTip->setWindowFlags(Qt::Tool | Qt::FramelessWindowHint |
                              Qt::BypassWindowManagerHint | Qt::WindowDoesNotAcceptFocus |
                              Qt::WindowTransparentForInput);
    u.hoverTip->setAttribute(Qt::WA_ShowWithoutActivating);
    u.hoverDelay.setSingleShot(true);
    u.hoverDelay.setInterval(1000);
    for (auto *surface : {&u.panel, &u.propertyPanel}) {
        surface->installEventFilter(this);
        for (auto *child : surface->findChildren<QWidget *>()) {
            if (!child->toolTip().isEmpty())
                child->installEventFilter(this);
        }
    }
    connect(&u.hoverDelay, &QTimer::timeout, this, [this] {
        auto &u=*ui;
        auto *button=u.hovered.data();
        if (!button || !button->isVisible() || !button->isEnabled() ||
            !button->underMouse() || menuVisible())
            return;
        u.hoverTip->setText(button->toolTip());
        // Refresh the recorder's nested layout before sizing a reused tip.
        // Otherwise a shorter label can retain the previous label's minimum width.
        for (auto *child : u.hoverTip->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly)) {
            if (auto *layout=child->layout()) {
                layout->invalidate();
                layout->activate();
            }
        }
        u.hoverTip->layout()->invalidate();
        u.hoverTip->layout()->activate();
        u.hoverTip->adjustSize();
        // Align the floating tip to the button's center and retain the recorder's vertical anchor.
        const QPoint center=button->mapToGlobal(button->rect().center());
        const int left=button->mapToGlobal(QPoint()).x();
        QPoint position(left+qRound((button->width()-u.hoverTip->width())/2.0),
                        center.y()-32-u.hoverTip->height());
        const QRect screen=button->screen()->geometry();
        position.setX(qBound(screen.left(), position.x(),
                             qMax(screen.left(), screen.right()+1-u.hoverTip->width())));
        if (position.y()<screen.top())
            position.setY(center.y()+button->height()-10);
        u.hoverTip->show();
        u.hoverTip->move(position);
        u.hoverTip->raise();
    });
    connect(DGuiApplicationHelper::instance(),&DGuiApplicationHelper::applicationPaletteChanged,this,[this]{if(canvas)setState(canvas,current);});
}
InspectionToolbar::~InspectionToolbar()
{
    for (auto *surface : {&ui->panel, &ui->propertyPanel}) {
        surface->removeEventFilter(this);
        for (auto *child : surface->findChildren<QWidget *>())
            child->removeEventFilter(this);
    }
}
bool InspectionToolbar::eventFilter(QObject *object, QEvent *event)
{
    auto &u=*ui;
    switch (event->type()) {
    case QEvent::ToolTip:
        return true;
    case QEvent::Enter:
        if (auto *widget=qobject_cast<QWidget *>(object); widget && !widget->toolTip().isEmpty()) {
            u.hoverTip->hide();
            u.hovered=widget;
            u.hoverDelay.start();
        }
        break;
    case QEvent::Leave:
    case QEvent::Hide:
    case QEvent::MouseButtonPress:
    case QEvent::EnabledChange:
        if (object==u.hovered || object==&u.panel || object==&u.propertyPanel) {
            u.hoverDelay.stop();
            u.hovered.clear();
            u.hoverTip->hide();
        }
        break;
    default:
        break;
    }
    return QObject::eventFilter(object,event);
}
void InspectionToolbar::setBackground(const QImage &image,const QRect &geometry){
    ui->background=image;ui->backgroundGeometry=geometry;ui->backgroundAreas.clear();
}
QRect InspectionToolbar::geometry()const{return ui->showProperties?ui->panel.geometry().united(ui->propertyPanel.geometry()):ui->panel.geometry();}
QWidget *InspectionToolbar::propertyWidget()const{return &ui->propertyPanel;}
QWidget *InspectionToolbar::widget()const{return &ui->panel;}
bool InspectionToolbar::menuVisible()const{return ui->unitMenu->isVisible() || ui->contextMenu->isVisible();}
void InspectionToolbar::closeMenus(){ui->unitMenu->close();ui->contextMenu->close();}
void InspectionToolbar::showContextMenu(QPointF position){
    if(!canvas || !canvas->isVisible())return;
    ui->contextMenu->popup(canvas->mapToGlobal(position.toPoint()));
}
void InspectionToolbar::send(const QString &name,const QVariant &value){
    if(syncing || (!current.value("enabled").toBool() && name!="finish"))return;
    if(name=="copyImage" || name=="copyValue" || name=="saveImage")ui->lastNotice.clear();
    emit action(name,value);
}
void InspectionToolbar::setState(QQuickWindow *window,const QVariantMap &state){
    if(canvas!=window){
        if(canvas)disconnect(canvas,nullptr,this,nullptr);
        canvas=window;
        if(canvas){
            connect(canvas,&QWindow::visibleChanged,this,[this](bool v){if(!v){ui->feedback->hide();ui->panel.hide();ui->propertyPanel.hide();}});
            connect(canvas,&QObject::destroyed,this,[this]{ui->panel.hide();ui->propertyPanel.hide();canvas=nullptr;});
        }
    }
    current=state;auto &u=*ui;
    if(!canvas || !canvas->isVisible() || !state.value("visible").toBool()){closeMenus();u.lastNotice.clear();u.feedback->hide();u.panel.hide();u.propertyPanel.hide();return;}
    syncing=true;
    auto palette=DGuiApplicationHelper::instance()->applicationPalette();
    for(int role=0;role<QPalette::NColorRoles;++role)palette.setBrush(QPalette::Inactive,static_cast<QPalette::ColorRole>(role),palette.brush(QPalette::Active,static_cast<QPalette::ColorRole>(role)));
    const bool dark=palette.color(QPalette::Window).lightness()<128;
    const bool annotation=state.value("inspection",true).toBool();
    if(!u.iconsInitialized || u.iconsDark!=dark || u.iconsAnnotation!=annotation){
        for(const auto &entry:QList<QPair<QString,QString>>{{"inspectionTool0","annotate-move"},{"inspectionTool1","measurement"},{"inspectionTool5","text"},{"inspectionTool4","annotate-arrow"},{"inspectionTool6","color"},{"undo","annotate-undo"},{"redo","annotate-redo"},{"delete","annotate-delete"},{"modeQuick","annotate-quick"}}){
            auto button=u.actions[entry.first];
            button->setIcon(QIcon(QString(":/assets/icons/%1%2.svg").arg(entry.second,dark?"-dark":"")));
            button->setIconSize(QSize(16,16));
        }
        for(const auto &entry:QList<QStringList>{{"copyValue","quick-copy","edit-copy"},{"modeAnnotate","quick-annotate","draw-rectangle"},{"measurementSettings","quick-settings","preferences-system"},{"finishInspection","quick-finish","close"}}){
            auto button=u.actions[entry[0]];
            button->setIcon(QIcon(QString(":/assets/icons/%1%2.svg").arg(entry[1],dark?"-dark":"")));
            button->setIconSize(QSize(16,16));
        }
        static_cast<SaveButton*>(u.actions["saveInspectionImage"])->setSaveIcon(QIcon(QString(":/assets/icons/annotate-save%1.svg").arg(dark?"-dark":"")));
        static_cast<SaveButton*>(u.actions["saveInspectionImage"])->setListIcon(QIcon(QString(":/assets/icons/save-dropdown%1.svg").arg(dark?"-dark":"")));
        u.actions["copyInspectionImage"]->setIcon(QIcon(QString(":/assets/icons/annotate-copy%1.svg").arg(dark?"-dark":"")));u.actions["copyInspectionImage"]->setIconSize(QSize(16,16));
        u.iconsInitialized=true;u.iconsDark=dark;u.iconsAnnotation=annotation;
    }
    for(auto surface:{&u.panel,&u.propertyPanel}){surface->setPalette(palette);surface->applyTheme(dark);}
    u.actions["modeAnnotate"]->setCheckable(annotation);
    u.actions[annotation?"modeAnnotate":"modeQuick"]->setChecked(true);
    for(auto button:u.actions)if(button->parentWidget()==u.content)
        button->setVisible(annotation?u.annotationOrder.contains(button):(button==u.actions["modeAnnotate"] || button==u.actions["copyValue"] || button==u.actions["measurementSettings"] || button==u.actions["finishInspection"]));

    if(u.layoutMode!=int(annotation)){
        const QList<QWidget*> order=annotation?u.annotationOrder:QList<QWidget*>{u.units,u.quickSeparators[0],u.actions["copyValue"],u.quickSeparators[1],u.actions["modeAnnotate"],u.actions["measurementSettings"],u.quickSeparators[2],u.actions["finishInspection"]};
        for(int i=0;i<order.size();++i){u.row->removeWidget(order[i]);u.row->insertWidget(i,order[i],0,(u.quickSeparators.contains(order[i]) || u.annotationSeparators.contains(order[i]))?Qt::AlignVCenter:Qt::Alignment());}
        for(auto button:u.actions)if(button->parentWidget()==u.content)button->setFixedSize(button==u.actions["saveInspectionImage"]?QSize(50,36):QSize(36,36));

        // Quick mode uses an ordinary action button for entering annotation.
        u.layoutMode=int(annotation);
    }
    for(auto line:u.content->findChildren<DVerticalLine*>(QString(),Qt::FindDirectChildrenOnly)){
        const bool quick=u.quickSeparators.contains(line);line->setVisible(quick?!annotation:annotation);
        auto linePalette=palette;QColor color=dark?Qt::white:Qt::black;color.setAlphaF(0.05);linePalette.setColor(QPalette::WindowText,color);line->setPalette(linePalette);
    }
    const QString logicalLabel=QString("系统缩放(%1%)").arg(qRound(state.value("scale",1.0).toDouble()*100));
    const bool logical=state.value("logical",true).toBool();
    u.logicalUnit->setText(logicalLabel);u.logicalUnit->setChecked(logical);u.imageUnit->setChecked(!logical);
    u.units->setText(logical?logicalLabel:QString("屏幕原始像素"));u.unitMenu->setTitle(u.units->text());
    u.units->setFixedWidth(u.units->fontMetrics().horizontalAdvance(u.units->text())+6+4+16+6);
    u.units->setEnabled(state.value("enabled").toBool());
    for(auto menu:{u.unitMenu,u.contextMenu})menu->setPalette(palette);
    for(auto action:u.contextMenu->actions()){
        if(action->objectName()=="keep" || action->objectName()=="reset")action->setEnabled(state.value("hasResult").toBool());
        if(action->objectName()=="copyImage")action->setEnabled(state.value("hasResult").toBool() || state.value("hasMarks").toBool());
    }
    u.actions["finishInspection"]->setToolTip(annotation?"结束标注":"结束测量");
    const bool enabled=state.value("enabled").toBool();
    for(auto button:u.actions)button->setEnabled(enabled);
    u.properties->setEnabled(enabled);
    const QString savedPath=state.value("lastSavedImage").toString();
    u.openSavedLocation->setEnabled(enabled && !savedPath.isEmpty());u.openSavedLocation->setToolTip(savedPath);
    u.retrySave->setVisible(state.value("saveRetry").toBool());u.retrySave->setEnabled(enabled);
    u.actions["finishInspection"]->setEnabled(true);
    const int tool=state.value("tool").toInt(),mode=state.value("propertyMode",-1).toInt();
    if(auto b=u.tools.button(tool))b->setChecked(true);
    u.actions["undo"]->setEnabled(enabled && state.value("undo").toBool());u.actions["redo"]->setEnabled(enabled && state.value("redo").toBool());
    u.actions["delete"]->setEnabled(enabled && state.value("selected").toBool());u.actions["copyValue"]->setEnabled(enabled && state.value("copyValue").toBool());
    u.actions["copyValue"]->setToolTip(!annotation?"复制数值（Ctrl+C）":tool==6?"复制色值":"复制选中内容");
    u.stroke->setVisible(mode==0||mode==3);u.lineStyle->setVisible(mode==0);u.text->setVisible(mode==4);
    u.colors->setVisible(mode==0||mode==3||mode==4);u.actions["customColor"]->setVisible(mode==0);
    u.showProperties=annotation && (mode==0 || mode==3 || mode==4 || tool==6);u.picker->setVisible(tool==6);
    const auto style=state.value("style").toMap();
    if(auto b=u.thickness.button(lineWidths.indexOf(style.value("strokeWidth",1).toInt())))b->setChecked(true);
    u.lineStyle->setCurrentIndex(style.value("strokeStyle")=="solid"?0:1);
    u.colors->setColor(state.value("color").value<QColor>());
    u.fontSize->setValue(qMax(0,fontSizes.indexOf(state.value("fontPixels",14).toInt())));u.bold->setChecked(state.value("bold").toBool());
    u.format->setCurrentIndex(state.value("format")=="RGB"?1:0);
    u.sample->setText(state.value("sample").toString());
    for(auto surface:{&u.panel,&u.propertyPanel}){surface->winId();surface->windowHandle()->setTransientParent(canvas);}
    const bool appearing=!u.panel.isVisible();
    for(auto combo:{u.lineStyle,u.format}){
        combo->setSizeAdjustPolicy(QComboBox::AdjustToContents);
        int textWidth=0;for(int i=0;i<combo->count();++i)textWidth=qMax(textWidth,combo->fontMetrics().horizontalAdvance(combo->itemText(i)));
        combo->setMinimumWidth(qMax(combo->sizeHint().width(),textWidth+2*combo->sizeHint().height()));
        combo->setSizePolicy(QSizePolicy::Fixed,QSizePolicy::Fixed);
    }
    // Keep the existing annotation toolbar usable on narrow displays. Units also
    // remain in the canvas context menu; settings is always available in quick mode.
    u.units->setVisible(true);
    u.layout->activate();
    const int availableWidth=canvas->screen()->availableGeometry().width();
    if(annotation && u.panel.minimumSizeHint().width()>availableWidth){
        u.units->hide();u.layout->activate();
        if(u.panel.minimumSizeHint().width()>availableWidth)u.actions["measurementSettings"]->hide();
    }
    arrange();u.panel.show();u.propertyPanel.setVisible(u.showProperties);
    // Avoid raising over color dialogs / menus; QML hides this surface while those are open.
    if(appearing)u.panel.raise();
    const auto notice=state.value("notice").toString();
    if(notice!=u.lastNotice){
        u.lastNotice=notice;
        if(!notice.isEmpty() && !notice.startsWith("绘制工具") && !notice.startsWith("直接输入文字")){
            const auto action=state.value("noticeAction").toString();
            u.feedback->hide();u.feedback->setPalette(palette);
            u.feedbackAction->setText(action=="retrySaveImage"?"重新选择位置":"打开所在文件夹");
            u.feedbackAction->setVisible(!action.isEmpty());
            u.feedback->setDuration(action.isEmpty()?3000:8000);
            const int textWidth=qMax(120,canvas->screen()->availableGeometry().width()/2-u.feedbackAction->sizeHint().width());
            u.feedback->setMessage(u.feedback->fontMetrics().elidedText(notice,Qt::ElideMiddle,textWidth));
            u.feedback->setToolTip(action=="openSavedLocation"?savedPath:notice);u.feedback->adjustSize();
            u.feedback->move(u.panel.geometry().center().x()-u.feedback->width()/2,u.panel.y()-u.feedback->height()-u.layout->spacing());
            u.feedback->winId();u.feedback->windowHandle()->setTransientParent(canvas);
            u.feedback->show();u.feedback->raise();
        }
    }
    syncing=false;
}
void InspectionToolbar::arrange(){
    auto &u=*ui;const QRect before=geometry();u.layout->activate();u.panel.adjustSize();
    u.propertyPanel.layout()->activate();u.propertyPanel.adjustSize();
    // deepin-screen-recorder MainWindow::SIDEBAR_Y_SPACING: window bounds
    // include transparent shadow margins, so their two-pixel overlap is intentional.
    constexpr int propertyGap=-2;
    const QRect area=canvas->screen()->availableGeometry();const int gap=qMax(0,u.layout->spacing());
    u.reservedHeight=qMax(u.reservedHeight,u.propertyPanel.height());
    u.panel.move(area.center().x()-u.panel.width()/2,area.bottom()-u.panel.height()-u.reservedHeight-2*gap);
    auto button=u.tools.checkedButton();
    const int anchor=button?button->mapToGlobal(QPoint(0,0)).x():u.panel.x();
    const int x=qBound(area.left(),anchor,qMax(area.left(),area.right()-u.propertyPanel.width()+1));
    int y=u.panel.geometry().bottom()+propertyGap+1;
    if(y+u.propertyPanel.height()>area.bottom()+1)y=u.panel.y()-propertyGap-u.propertyPanel.height();
    u.propertyPanel.move(x,qMax(area.top(),y));
    if(!u.background.isNull() && !u.backgroundGeometry.isEmpty())for(auto surface:{&u.panel,&u.propertyPanel}){
        auto blur=surface->blurBackground();if(!blur)continue;const int radius=blur->radius();
        const QRect region(blur->mapToGlobal(QPoint()),blur->size());
        if(u.backgroundAreas.value(surface)==region)continue;
        const qreal sx=qreal(u.background.width())/u.backgroundGeometry.width(),sy=qreal(u.background.height())/u.backgroundGeometry.height();
        const QRect source=region.translated(-u.backgroundGeometry.topLeft()).adjusted(-radius,-radius,radius,radius);
        auto image=u.background.copy(QRect(qRound(source.x()*sx),qRound(source.y()*sy),qRound(source.width()*sx),qRound(source.height()*sy)));
        image.setDevicePixelRatio(sx);blur->setSourceImage(image,false);blur->update();u.backgroundAreas[surface]=region;
    }
    if(before!=geometry())emit geometryChanged();
}

QVariantMap InspectionToolbar::saveOptions() const {
    auto menu=ui->saveMenu;QString directory;
    if(menu->getCurrentSaveOption()==SaveOption::SpecifiedLocation){
        switch(menu->getCurrentLocationState()){
        case LocationState::Desktop:directory=QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);break;
        case LocationState::Pictures:directory=QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);break;
        case LocationState::CustomPath:directory=menu->getCurrentCustomPath();break;
        default:break;
        }
    }
    const auto config=menu->config();
    return {{"directory",directory},{"initial",config.value(menu->getCurrentSaveOption()==SaveOption::AskEachTime?"save_ask_dir":"save_dir")}};
}
void InspectionToolbar::savedTo(const QString &path){ui->saveMenu->updateCustomPath(QFileInfo(path).absolutePath());}
void InspectionToolbar::reloadSaveOptions(const QVariantMap &config){ui->saveMenu->reloadConfig(config);}

void InspectionToolbar::resumeCanvas(QQuickWindow *launcher,QQuickWindow *window){
    if(!launcher || !window || window->findChild<QTimer*>("canvasResume"))return;
    const auto launcherId=launcher->winId();
    launcher->hide();
    const auto show=[window]{window->showFullScreen();window->raise();window->requestActivate();};
    if(QGuiApplication::platformName()=="offscreen"){show();return;}
    // A bypass-WM canvas must activate after the WM has processed the managed
    // launcher's unmap; otherwise the WM's focus fallback cancels the first drag.
    std::shared_ptr<Display> display(XOpenDisplay(nullptr),[](Display *d){if(d)XCloseDisplay(d);});
    if(!display){show();return;}
    auto timer=new QTimer(window);timer->setObjectName("canvasResume");timer->setInterval(10);
    const Atom active=XInternAtom(display.get(),"_NET_ACTIVE_WINDOW",False);
    QPointer<QQuickWindow> target=window,source=launcher;
    auto elapsed=std::make_shared<QElapsedTimer>();elapsed->start();
    connect(timer,&QTimer::timeout,window,[=]{
        Atom type;int format;unsigned long count,remaining;unsigned char *data=nullptr;
        const int result=XGetWindowProperty(display.get(),DefaultRootWindow(display.get()),active,0,1,False,XA_WINDOW,&type,&format,&count,&remaining,&data);
        const bool pending=result==Success && data && count && *reinterpret_cast<unsigned long*>(data)==launcherId;
        if(data)XFree(data);
        if(pending && elapsed->elapsed()<1000)return;
        timer->stop();timer->deleteLater();
        if(target && source && !source->isVisible())show();
    });
    timer->start();
}
