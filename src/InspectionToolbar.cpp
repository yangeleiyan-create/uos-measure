// Property-strip assembly adapted from deepin-screen-recorder 6.6.33 ShotToolWidget.
// SPDX-FileCopyrightText: 2022 UnionTech Software Technology Co., Ltd.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "InspectionToolbar.h"
#include "../third_party/deepin-screen-recorder/src/widgets/toolbutton.h"
#include "../third_party/deepin-screen-recorder/src/widgets/colortoolwidget.h"
#include <DFloatingWidget>
#include <DBlurEffectWidget>
#include <DFloatingMessage>
#include <DComboBox>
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


using namespace Dtk::Widget;
using Dtk::Gui::DGuiApplicationHelper;
using Dtk::Gui::DIconTheme::findQIcon;
namespace {
// Upstream ShotToolWidget::initTextLabel and initThicknessLabel (6.6.33).
const QList<int> fontSizes{9,10,12,14,18,24,36,48,64,72,96};
const QList<int> lineWidths{1,2,4}; // Preserve measurement model semantics.
}
struct InspectionToolbar::Ui {
    DFloatingWidget panel,propertyPanel;
    QImage background;QRect backgroundGeometry;
    QHash<QWidget*,QRect> backgroundAreas;
    QButtonGroup tools,thickness;
    QHash<QString,ToolButton*> actions;
    QWidget *properties=nullptr,*stroke=nullptr,*text=nullptr,*picker=nullptr;
    DComboBox *lineStyle=nullptr,*format=nullptr;
    DSlider *fontSize=nullptr;
    DCheckBox *bold=nullptr;
    ColorToolWidget *colors=nullptr;
    DLabel *sample=nullptr;
    SaveMenuManager *saveMenu=nullptr;
    std::unique_ptr<DFloatingMessage> feedback;
    QString lastNotice;
    DPushButton *feedbackAction=nullptr;
    QAction *openSavedLocation=nullptr,*retrySave=nullptr;
    QVBoxLayout *layout=nullptr;
    int reservedHeight=0;
    bool showProperties=false;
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
        // Upstream ToolBarWidget / SideBarWidget blur configuration. Our surfaces
        // use the existing frozen capture as source for DTK InWidgetBlend.
        surface->setBlurBackgroundEnabled(true);
        surface->blurBackground()->setRadius(30);
        surface->blurBackground()->setMode(DBlurEffectWidget::GaussianBlur);
        surface->blurBackground()->setBlurEnabled(true);
        surface->blurBackground()->setBlendMode(DBlurEffectWidget::InWidgetBlend);
    }
    u.layout=new QVBoxLayout(&u.panel);
    auto row=new QHBoxLayout;
    u.layout->addLayout(row);
    auto button=[&](QString name,QString icon,QString tip,bool checked=false,bool upstream=true){
        auto b=new ToolButton(&u.panel);b->setObjectName(name);b->setAccessibleName(tip);b->setToolTip(tip);
        b->setFixedSize(36,36);b->setIconSize(upstream?QSize(30,30):QSize(16,16));
        b->setIcon(findQIcon(icon));b->setCheckable(checked);row->addWidget(b);u.actions[name]=b;return b;
    };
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
    save->setSaveIcon(findQIcon("save"));save->setListIcon(findQIcon("dropdown"));
    save->setOptionsMenu(u.saveMenu->getMenu());row->addWidget(save);u.actions["saveInspectionImage"]=save;
    // Let the upstream release handler clear its pressed state before opening a dialog.
    connect(save,&SaveButton::saveAction,this,[this]{send("saveImage");},Qt::QueuedConnection);
    connect(u.saveMenu,&SaveMenuManager::persistenceFailed,this,[this]{emit action("savePreferenceFailed",{});});
    auto copy=button("copyInspectionImage","confirm","复制图片，继续编辑");
    connect(copy,&QAbstractButton::clicked,this,[this]{send("copyImage");});
    auto finish=button("finishInspection","close","结束标注");
    connect(finish,&QAbstractButton::clicked,this,[this]{send("finish");});

    u.properties=&u.propertyPanel;auto props=new QHBoxLayout(u.properties);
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
    connect(DGuiApplicationHelper::instance(),&DGuiApplicationHelper::applicationPaletteChanged,this,[this]{if(canvas)setState(canvas,current);});
}
InspectionToolbar::~InspectionToolbar()=default;
void InspectionToolbar::setBackground(const QImage &image,const QRect &geometry){
    ui->background=image;ui->backgroundGeometry=geometry;ui->backgroundAreas.clear();
}
QRect InspectionToolbar::geometry()const{return ui->showProperties?ui->panel.geometry().united(ui->propertyPanel.geometry()):ui->panel.geometry();}
QWidget *InspectionToolbar::propertyWidget()const{return &ui->propertyPanel;}
QWidget *InspectionToolbar::widget()const{return &ui->panel;}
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
    if(!canvas || !canvas->isVisible() || !state.value("visible").toBool()){u.lastNotice.clear();u.feedback->hide();u.panel.hide();u.propertyPanel.hide();return;}
    syncing=true;
    auto palette=DGuiApplicationHelper::instance()->applicationPalette();
    for(int role=0;role<QPalette::NColorRoles;++role)palette.setBrush(QPalette::Inactive,static_cast<QPalette::ColorRole>(role),palette.brush(QPalette::Active,static_cast<QPalette::ColorRole>(role)));
    const bool dark=palette.color(QPalette::Window).lightness()<128;
    for(auto surface:{&u.panel,&u.propertyPanel}){
        surface->setPalette(palette);
        surface->blurBackground()->setMaskColor(dark?QColor(0,0,0,76):QColor(0xF7,0xF7,0xF7,153));
    }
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
    u.actions["copyValue"]->setToolTip(tool==6?"复制色值":"复制选中内容");
    u.stroke->setVisible(mode==0||mode==3);u.lineStyle->setVisible(mode==0);u.text->setVisible(mode==4);
    u.colors->setVisible(mode==0||mode==3||mode==4);u.actions["customColor"]->setVisible(mode==0);
    u.showProperties=mode==0 || mode==3 || mode==4 || tool==6;u.picker->setVisible(tool==6);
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
        auto blur=surface->blurBackground();const int radius=blur->radius();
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
