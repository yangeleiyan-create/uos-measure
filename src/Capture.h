#pragma once
#include <QGuiApplication>
#include <QScreen>
#include <QPointer>
#include <QClipboard>
#include <QQuickImageProvider>
#include <QQuickWindow>
#include <QTimer>
#include <QBuffer>
#include <QMimeData>
#include <QImageWriter>
#include <QSaveFile>
#include <QFileInfo>
#include <QCursor>
#include <QDebug>
#include <QPainter>
#include <QPalette>
#include <QFontMetrics>
#include <QFontInfo>
#include <QTextOption>
#include <DFloatingWidget>
#include <memory>
#include "AnnotationLayout.h"
#include <QVariantList>
#include <cmath>
class SnapshotProvider : public QQuickImageProvider {
public:
    QImage image;
    SnapshotProvider():QQuickImageProvider(QQuickImageProvider::Image){}
    QImage requestImage(const QString&, QSize *size, const QSize&) override { if(size)*size=image.size(); return image; }
};
class Capture : public QObject {
    Q_OBJECT
    Q_PROPERTY(QRect geometry READ geometry NOTIFY ready)
    Q_PROPERTY(QSize pixels READ pixels NOTIFY ready)
    Q_PROPERTY(QRect availableGeometry READ availableGeometry NOTIFY ready)
    SnapshotProvider *provider;
    QRect bounds;
    QPointer<QScreen> capturedScreen;
    int revision=0;
    QTimer captureTimer;
    bool active=false;
    void watchScreen(QScreen *screen){
        auto changed=[this]{if(active){finish();emit failed("屏幕配置已变化，请重新开始测量。");}};
        connect(screen,&QScreen::geometryChanged,this,changed);
        connect(screen,&QScreen::availableGeometryChanged,this,[this]{if(active)emit ready();});
        connect(screen,&QScreen::logicalDotsPerInchChanged,this,changed);
        connect(screen,&QScreen::physicalDotsPerInchChanged,this,changed);
    }
public:
    Capture(SnapshotProvider *p):provider(p){
        captureTimer.setSingleShot(true);
        connect(&captureTimer,&QTimer::timeout,this,[this]{
            QScreen *screen=QGuiApplication::screenAt(QCursor::pos());if(!screen)screen=QGuiApplication::primaryScreen();
            if(!screen){finish();emit failed("没有可用屏幕。");return;}
            capturedScreen=screen;bounds=screen->geometry();provider->image=screen->grabWindow(0).toImage();
            if(provider->image.isNull()){finish();emit failed("无法捕获屏幕，请重试。");return;}
            emit ready();emit captured(QString("image://snapshot/%1").arg(++revision));
        });
        for(auto screen:QGuiApplication::screens())watchScreen(screen);
        connect(qGuiApp,&QGuiApplication::screenAdded,this,[this](QScreen *screen){watchScreen(screen);if(active){finish();emit failed("屏幕配置已变化，请重新开始测量。");}});
        connect(qGuiApp,&QGuiApplication::screenRemoved,this,[this]{if(active){finish();emit failed("屏幕配置已变化，请重新开始测量。");}});
    }
    QRect geometry() const{return bounds;}
    QRect availableGeometry() const{return capturedScreen?capturedScreen->availableGeometry().intersected(bounds):bounds;}
    QSize pixels() const{return provider->image.size();}
    Q_INVOKABLE void finish(){active=false;captureTimer.stop();}
    Q_INVOKABLE void release(){finish();provider->image={};bounds={};capturedScreen=nullptr;emit ready();}
    Q_INVOKABLE int defaultFontPixels()const{return QFontInfo(QGuiApplication::font()).pixelSize();}
    Q_INVOKABLE QColor sample(double x,double y)const{
        if(provider->image.isNull()||bounds.isEmpty()||!std::isfinite(x)||!std::isfinite(y))return {};
        const int px=qBound(0,int(std::floor(x*pixels().width()/bounds.width())),pixels().width()-1);
        const int py=qBound(0,int(std::floor(y*pixels().height()/bounds.height())),pixels().height()-1);
        return provider->image.pixelColor(px,py);
    }
    Q_INVOKABLE QString colorText(QColor color,QString format)const{
        if(!color.isValid())return {};
        return format=="RGB"?QString("RGB(%1, %2, %3)").arg(color.red()).arg(color.green()).arg(color.blue()):color.name().toUpper();
    }
    Q_INVOKABLE QString inspectionText(QVariantMap m){
        const int mode=m["mode"].toInt();
        if(mode==4)return m["text"].toString();
        if(mode==5)return colorText(m["color"].value<QColor>(),m["colorFormat"].toString());
        if(mode==3)return {};
        QString value=measure(m["ax"].toDouble(),m["ay"].toDouble(),m["bx"].toDouble(),m["by"].toDouble(),mode,m["logical"].toBool());
        if(mode==0){value.remove("宽 ");value.remove("高 ");value.replace(" px × "," × ");}
        return value;
    }
    Q_INVOKABLE void begin(){
        if(active)return;
        if(QGuiApplication::platformName()!="xcb" && QGuiApplication::platformName()!="dxcb"){emit failed("当前仅支持 X11 屏幕测量，暂不支持 Wayland。");return;}
        active=true;captureTimer.start(250);
    }
    static QString formatMeasurement(double x1,double y1,double x2,double y2,int mode,bool logical,QSize geometry,QSize pixels,bool compact=false){
        double sx=logical?1.0:double(pixels.width())/qMax(1,geometry.width());
        double sy=logical?1.0:double(pixels.height())/qMax(1,geometry.height());
        auto x=qRound(qAbs(x2-x1)*sx), y=qRound(qAbs(y2-y1)*sy);
        if(compact)return mode==0?QString("%1X%2").arg(x).arg(y):QString::number(mode==1?x:y);
        return mode==0?QString("宽 %1 px × 高 %2 px").arg(x).arg(y):QString("%1间距 %2 px").arg(mode==1?"水平":"垂直").arg(mode==1?x:y);
    }
    Q_INVOKABLE QString measure(double x1,double y1,double x2,double y2,int mode,bool logical){return formatMeasurement(x1,y1,x2,y2,mode,logical,bounds.size(),pixels());}
    Q_INVOKABLE QString measureCompact(double x1,double y1,double x2,double y2,int mode,bool logical){return formatMeasurement(x1,y1,x2,y2,mode,logical,bounds.size(),pixels(),true);}
    Q_INVOKABLE bool copy(const QString &text){auto clipboard=QGuiApplication::clipboard();if(!clipboard)return false;clipboard->setText(text);return true;}
    static QString sequenceText(int number){
        if(number>=1 && number<=20)return QString(QChar(0x2460+number-1));
        if(number<=35 && number>=21)return QString(QChar(0x3251+number-21));
        if(number<=50 && number>=36)return QString(QChar(0x32B1+number-36));
        return QString("(%1)").arg(number);
    }
    static QFont sequenceFont(const QFont &base){
        auto font=base;font.setPixelSize(qMax(1,QFontInfo(base).pixelSize()-2));return font;
    }
    Q_INVOKABLE QVariantList annotationLabels(const QVariantList &marks,int width,int height,const QFont &font){
        QVariantList result;QList<QRect> used;QFontMetricsF metrics(font);int i=0;
        for(const auto &value:marks){const auto m=value.toMap();
            if(m["mode"].toInt()==3 || m["mode"].toInt()==4)continue;
            ++i;const QString label=(m.contains("id")?inspectionText(m):measure(m["ax"].toDouble(),m["ay"].toDouble(),m["bx"].toDouble(),m["by"].toDouble(),m["mode"].toInt(),m["logical"].toBool()));
            const auto prefix=sequenceText(i);const auto prefixFont=sequenceFont(font);
            const int diameter=qCeil(QFontMetricsF(prefixFont).horizontalAdvance(prefix));
            const auto text=m.contains("id")?label:metrics.elidedText(label,Qt::ElideRight,qMax(0,width-diameter-18));
            const QSize size(qCeil(metrics.horizontalAdvance(text))+diameter+18,qMax(diameter,qCeil(metrics.height()))+8);
            auto rect=AnnotationLayout::place(QPoint(qMin(m["ax"].toDouble(),m["bx"].toDouble()),qMin(m["ay"].toDouble(),m["by"].toDouble())),size,QSize(width,height),used);
            if(!rect.isEmpty()){used<<rect;result<<QVariantMap{{"x",rect.x()},{"y",rect.y()},{"width",rect.width()},{"height",rect.height()},{"text",text},{"number",i},{"badgeSize",diameter},{"badge",prefix},{"badgeFont",prefixFont}};}
        }return result;
    }
    QImage annotatedImage(const QVariantList &marks,bool dark=false,bool fullScreen=false){
        if((marks.isEmpty()&&!fullScreen)||provider->image.isNull())return {};
        QImage output=provider->image.copy();output.setDevicePixelRatio(1);
        const double sx=double(output.width())/qMax(1,bounds.width()),sy=double(output.height())/qMax(1,bounds.height());
        QPainter p(&output);QRectF crop;int i=0;QList<QRect> labels;
        std::unique_ptr<Dtk::Widget::DFloatingWidget> labelPanel;
        const auto screenLabels=fullScreen?annotationLabels(marks,bounds.width(),bounds.height(),QGuiApplication::font()):QVariantList();
        if(fullScreen){int expected=0;for(const auto &v:marks){int mode=v.toMap()["mode"].toInt();if(mode!=3&&mode!=4)++expected;}if(screenLabels.size()!=expected)return {};
            auto font=QGuiApplication::font();font.setPixelSize(qMax(1,qRound(defaultFontPixels()*sy)));p.setFont(font);}

        for(const QVariant &v:marks){auto m=v.toMap();QPointF a(m["ax"].toDouble()*sx,m["ay"].toDouble()*sy),b(m["bx"].toDouble()*sx,m["by"].toDouble()*sy);QRectF rect(a,b);rect=rect.normalized();crop=i==0?rect:crop.united(rect);
            const int mode=m["mode"].toInt();
            QPen pen(dark?Qt::white:Qt::black,qMax(sx,sy));pen.setDashPattern({4,3});p.setPen(pen);
            if(mode==4){
                // Layout in the same logical units as QML, then scale the painter.
                // Rounding a 14 px font to 18 physical px at 125% can wrap and lose a word.
                p.save();p.scale(sx,sy);auto font=QGuiApplication::font();
                if(m.contains("fontFamily"))font.setFamily(m["fontFamily"].toString());
                font.setPixelSize(qMax(1,qRound(m["fontPixels"].toDouble())));font.setBold(m["bold"].toBool());p.setFont(font);p.setPen(m["color"].value<QColor>());
                QTextOption option;option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
                p.drawText(QRectF(a.x()/sx,a.y()/sy,rect.width()/sx,rect.height()/sy),m["text"].toString(),option);p.restore();continue;
            }
            if(mode==3){
                const QColor chosen=m.value("strokeColor").value<QColor>();
                if(chosen.isValid())pen.setColor(chosen);
                pen.setWidthF(m.value("strokeWidth",1).toDouble()*qMax(sx,sy));
                pen.setStyle(Qt::SolidLine);p.setPen(pen);p.drawLine(a,b);
                const double angle=std::atan2(b.y()-a.y(),b.x()-a.x()),size=10*qMax(sx,sy);
                p.drawLine(b,b-QPointF(std::cos(angle-0.5)*size,std::sin(angle-0.5)*size));
                p.drawLine(b,b-QPointF(std::cos(angle+0.5)*size,std::sin(angle+0.5)*size));continue;
            }
            if(mode==5){pen.setStyle(Qt::SolidLine);p.setPen(pen);p.drawEllipse(a,3*sx,3*sy);}
            else if(mode==0){
                p.save();p.scale(sx,sy);
                const QColor chosen=m.value("strokeColor").value<QColor>();
                const double width=m.value("strokeWidth",1).toDouble();
                QPen border(chosen.isValid()?chosen:(dark?QColor(Qt::white):QColor(Qt::black)),width);
                border.setCapStyle(Qt::FlatCap);border.setJoinStyle(Qt::MiterJoin);
                if(m.value("strokeStyle").toString()!="solid")border.setDashPattern({4/width,3/width});
                p.setPen(border);p.drawRect(QRectF(QPointF(a.x()/sx,a.y()/sy),QPointF(b.x()/sx,b.y()/sy)).normalized());p.restore();
            }else p.drawLine(a,b);
            ++i;const QString label=(fullScreen?inspectionText(m):measure(m["ax"].toDouble(),m["ay"].toDouble(),m["bx"].toDouble(),m["by"].toDouble(),m["mode"].toInt(),m["logical"].toBool())+(m["logical"].toBool()?"（缩放换算）":"（屏幕像素）"));
            const int diameter=QFontMetrics(sequenceFont(p.font())).horizontalAdvance(sequenceText(i));
            const QSize size(p.fontMetrics().horizontalAdvance(label)+diameter+18,qMax(p.fontMetrics().height(),diameter)+8);
            QRect textRect=AnnotationLayout::place(rect.topLeft().toPoint(),size,output.size(),labels);
            if(fullScreen){const auto layout=screenLabels[i-1].toMap();textRect=QRectF(layout["x"].toDouble()*sx,layout["y"].toDouble()*sy,layout["width"].toDouble()*sx,layout["height"].toDouble()*sy).toAlignedRect();}
            // Never copy a partially annotated image. Preserve the session on failure.
            if(textRect.isEmpty()){p.end();return {};}labels<<textRect;
            // Quick export retains its neutral labels; inspection follows the application palette.
            if(!fullScreen)p.fillRect(textRect,Qt::white);
            const QColor foreground=fullScreen?QGuiApplication::palette().windowText().color():QColor(Qt::black);
            p.save();
            if(fullScreen){
                const auto layout=screenLabels[i-1].toMap();const qreal d=layout["badgeSize"].toDouble();
                p.scale(sx,sy);p.setFont(QGuiApplication::font());
                QRectF logicalRect(layout["x"].toDouble(),layout["y"].toDouble(),layout["width"].toDouble(),layout["height"].toDouble());
                if(!labelPanel){labelPanel=std::make_unique<Dtk::Widget::DFloatingWidget>();labelPanel->setPalette(QGuiApplication::palette());labelPanel->ensurePolished();}
                const auto margins=labelPanel->contentsMargins();
                labelPanel->resize(logicalRect.size().toSize()+QSize(margins.left()+margins.right(),margins.top()+margins.bottom()));
                p.save();p.translate(logicalRect.topLeft()-QPointF(margins.left(),margins.top()));
                labelPanel->render(&p,QPoint(),QRegion(),QWidget::DrawChildren);
                p.restore();
                p.setPen(foreground);p.setFont(sequenceFont(QGuiApplication::font()));
                p.drawText(QRectF(logicalRect.x()+6,logicalRect.y(),d,logicalRect.height()),Qt::AlignCenter,sequenceText(i));
                p.setFont(QGuiApplication::font());
                p.setPen(foreground);p.drawText(logicalRect.adjusted(d+12,0,-6,0),Qt::AlignLeft|Qt::AlignVCenter,label);
            }else{
                const auto baseFont=p.font();p.setFont(sequenceFont(baseFont));p.setPen(foreground);
                p.drawText(QRectF(textRect.x()+6,textRect.y(),diameter,textRect.height()),Qt::AlignCenter,sequenceText(i));p.setFont(baseFont);
                p.setPen(foreground);p.drawText(textRect.adjusted(diameter+12,0,-6,0),Qt::AlignLeft|Qt::AlignVCenter,label);
            }
            p.restore();crop=crop.united(textRect);
        }
        if(fullScreen){
            bool logicalUnit=false,imageUnit=false;
            for(const auto &value:marks){const auto m=value.toMap();if(m["mode"].toInt()>2)continue;
                if(m["logical"].toBool())logicalUnit=true;else imageUnit=true;}
            if(logicalUnit || imageUnit){
                const QString unit=logicalUnit&&imageUnit?"单位：逻辑 / 屏幕原始 px":logicalUnit?"单位：逻辑 px":"单位：屏幕原始 px";
                p.save();p.scale(sx,sy);p.setFont(QGuiApplication::font());
                const QFontMetrics metrics(p.font());const QSize size(metrics.horizontalAdvance(unit)+12,metrics.height()+8);
                QList<QRect> occupied;for(const auto &v:screenLabels){const auto m=v.toMap();occupied<<QRect(m["x"].toInt(),m["y"].toInt(),m["width"].toInt(),m["height"].toInt());}
                const QRect footer=AnnotationLayout::place(QPoint(bounds.width()-size.width()-8,bounds.height()),size,bounds.size(),occupied);
                if(footer.isEmpty()){p.end();return {};}
                p.fillRect(footer,QGuiApplication::palette().window());p.setPen(QGuiApplication::palette().windowText().color());
                p.drawText(footer,Qt::AlignCenter,unit);p.restore();
            }
        }
        p.end();if(fullScreen)return output;QRect area=crop.adjusted(-32,-32,32,32).toAlignedRect().intersected(output.rect());if(area.isEmpty())return {};
        return output.copy(area);
    }
    Q_INVOKABLE QString saveInspection(const QString &path,const QVariantList &marks,bool dark){
        const auto format=QFileInfo(path).suffix().toLower().toLatin1();
        if(format!="png" && format!="jpg" && format!="jpeg" && format!="bmp")return "请使用 PNG、JPEG 或 BMP 文件扩展名。";
        const auto image=annotatedImage(marks,dark,true);
        if(image.isNull())return "无法生成完整标注图片，请减少重叠标注后重试。";
        QSaveFile file(path);
        if(!file.open(QIODevice::WriteOnly))return "无法保存图片："+file.errorString();
        QImageWriter writer(&file,format);if(format=="png")writer.setCompression(1);
        if(!writer.write(image))return "图片写入失败："+writer.errorString();
        if(!file.commit())return "图片保存失败："+file.errorString();
        return {};
    }
    static bool publishImage(const QImage &image){
        auto clipboard=QGuiApplication::clipboard();if(image.isNull() || !clipboard)return false;
        // Publish one lossless representation. setImage advertises every writable
        // image format, allowing clipboard managers to trigger expensive repeated
        // conversions on the GUI thread after the copy action has returned.
        QByteArray png;QBuffer buffer(&png);if(!buffer.open(QIODevice::WriteOnly))return false;
        QImageWriter writer(&buffer,"png");writer.setCompression(1);if(!writer.write(image))return false;
        // Keep Qt's in-process imageData API working without advertising extra
        // native formats to external clipboard managers.
        class PngMimeData final : public QMimeData {
            QImage image;
        public:
            explicit PngMimeData(const QImage &value):image(value){}
        protected:
            QVariant retrieveData(const QString &type,QMetaType preferredType)const override{
                if(type=="application/x-qt-image")return image;
                return QMimeData::retrieveData(type,preferredType);
            }
        };
        auto mime=new PngMimeData(image);mime->setData("image/png",png);clipboard->setMimeData(mime);return true;
    }
    Q_INVOKABLE bool copyAnnotated(const QVariantList &marks,bool dark=false){
        return publishImage(annotatedImage(marks,dark));
    }
    Q_INVOKABLE bool copyInspection(const QVariantList &marks,bool dark){
        return publishImage(annotatedImage(marks,dark,true));
    }

signals:
    void ready();
    void captured(QString source);
    void failed(QString message);
};
