#pragma once
#include <QObject>
#include <QVariantList>
#include <QSize>
#include <QColor>
#include <QUndoStack>
#include <QUndoCommand>
#include <cmath>

// Domain data only. DTK owns all controls; Qt owns undo/redo. Image pixels never
// enter command history. Geometry is stored in the frozen image's pixel space.
class AnnotationSession : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList marks READ marks NOTIFY changed)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY changed)
    Q_PROPERTY(bool dirty READ dirty NOTIFY changed)
    QVariantList objects, exported;
    QSize viewSize, imageSize;
    QUndoStack history;
    int nextId=1;
    bool logical=true, exportedLogical=true;
    QString format="HEX", exportedFormat="HEX";
    class Edit : public QUndoCommand {
        AnnotationSession *session;
        QVariantList before, after;
    public:
        Edit(AnnotationSession *s,const QVariantList &a):session(s),before(s->objects),after(a){}
        void undo()override{session->objects=before;emit session->changed();}
        void redo()override{session->objects=after;emit session->changed();}
    };
    QVariantMap transform(QVariantMap m,bool toPixels)const{
        const double sx=double(imageSize.width())/qMax(1,viewSize.width());
        const double sy=double(imageSize.height())/qMax(1,viewSize.height());
        for(const auto &key:{"ax","bx"})m[key]=m.value(key).toDouble()*(toPixels?sx:1/sx);
        for(const auto &key:{"ay","by"})m[key]=m.value(key).toDouble()*(toPixels?sy:1/sy);
        if(!toPixels){m["logical"]=logical;m["colorFormat"]=format;}
        else {m.remove("logical");m.remove("colorFormat");}
        return m;
    }
    bool valid(const QVariantMap &m)const{
        const int mode=m.value("mode",-1).toInt();
        if(mode<0 || mode>5 || imageSize.isEmpty() || viewSize.isEmpty())return false;
        for(const auto &key:{"ax","ay","bx","by"})if(!m.contains(key)||!std::isfinite(m.value(key).toDouble()))return false;
        const double ax=m["ax"].toDouble(),ay=m["ay"].toDouble(),bx=m["bx"].toDouble(),by=m["by"].toDouble();
        if(qMin(ax,bx)<0||qMin(ay,by)<0||qMax(ax,bx)>viewSize.width()||qMax(ay,by)>viewSize.height())return false;
        if(mode==0 || mode==3){
            if(m.contains("strokeWidth") && !QList<double>{1,2,4}.contains(m["strokeWidth"].toDouble()))return false;
            if(m.contains("strokeStyle") && m["strokeStyle"]!="solid" && m["strokeStyle"]!="dashed")return false;
            if(m.contains("strokeColor") && !m["strokeColor"].toString().isEmpty() && !m["strokeColor"].value<QColor>().isValid())return false;
        }
        if(mode==4)return !m.value("text").toString().trimmed().isEmpty();
        if(mode==5)return m.value("color").canConvert<QColor>() && m.value("color").value<QColor>().isValid();
        if(mode==1)return qAbs(bx-ax)>=1 && ay==by;
        if(mode==2)return qAbs(by-ay)>=1 && ax==bx;
        return mode==0 ? qAbs(bx-ax)>=1 && qAbs(by-ay)>=1 : std::hypot(bx-ax,by-ay)>=1;
    }
    void push(const QVariantList &after){if(after!=objects){history.push(new Edit(this,after));emit changed();}}
public:
    explicit AnnotationSession(QObject *parent=nullptr):QObject(parent){
        connect(&history,&QUndoStack::indexChanged,this,&AnnotationSession::changed);
    }
    QVariantList marks()const{QVariantList result;for(const auto &m:objects)result<<transform(m.toMap(),false);return result;}
    bool canUndo()const{return history.canUndo();}
    bool canRedo()const{return history.canRedo();}
    bool dirty()const{return objects!=exported || (!objects.isEmpty() && (logical!=exportedLogical || format!=exportedFormat));}
    Q_INVOKABLE void begin(QSize view,QSize pixels,const QVariantList &existing,bool useLogical,QString colorFormat){
        clear();viewSize=view;imageSize=pixels;logical=exportedLogical=useLogical;format=exportedFormat=colorFormat;
        for(const auto &v:existing){auto m=v.toMap();if(!valid(m))continue;m["id"]=nextId++;objects<<transform(m,true);}
        emit changed();
    }
    Q_INVOKABLE void clear(){history.clear();objects.clear();exported.clear();nextId=1;viewSize={};imageSize={};emit changed();}
    Q_INVOKABLE int add(QVariantMap m){if(!valid(m))return 0;const int id=nextId++;m["id"]=id;auto after=objects;after<<transform(m,true);push(after);return id;}
    Q_INVOKABLE bool update(int id,QVariantMap m){if(!valid(m))return false;auto after=objects;for(auto &v:after)if(v.toMap()["id"].toInt()==id){m["id"]=id;auto converted=transform(m,true);const auto previous=v.toMap();for(const auto &key:{"ax","ay","bx","by"})if(qAbs(converted[key].toDouble()-previous[key].toDouble())<1e-9)converted[key]=previous[key];v=converted;push(after);return true;}return false;}
    Q_INVOKABLE void remove(int id){auto after=objects;for(int i=0;i<after.size();++i)if(after[i].toMap()["id"].toInt()==id){after.removeAt(i);push(after);return;}}
    Q_INVOKABLE void undo(){history.undo();}
    Q_INVOKABLE void redo(){history.redo();}
    Q_INVOKABLE void setUnits(bool value){if(logical!=value){logical=value;emit changed();}}
    Q_INVOKABLE void setColorFormat(QString value){if((value=="HEX"||value=="RGB")&&format!=value){format=value;emit changed();}}
    Q_INVOKABLE void markExported(){exported=objects;exportedLogical=logical;exportedFormat=format;emit changed();}
signals:
    void changed();
};
