#pragma once
#include <QSettings>
#include <QVariantMap>
#include <memory>
class PreferenceStore {
    QString fileName;
    std::unique_ptr<QSettings> settings;
    std::unique_ptr<QSettings> open()const{return std::unique_ptr<QSettings>(fileName.isEmpty()?new QSettings:new QSettings(fileName,QSettings::IniFormat));}
public:
    explicit PreferenceStore(const QString &file=QString()):fileName(file),settings(open()){}
    static QVariantMap defaults(){return {{"shortcut","Ctrl+Alt+M"},{"mode",0},{"logical",true},{"zoom",4},{"magnifier",false},{"autoMagnifier",true},{"stay",true},{"startup",false},{"theme",0},{"colorFormat","HEX"},{"saveOptions",QVariantMap{}},{"lastSavedImage",QString()}};}
    static bool valid(const QString &key,const QVariant &v){
        if(!defaults().contains(key))return false;
        if(key=="lastSavedImage")return v.metaType().id()==QMetaType::QString;
        if(key=="saveOptions"){
            if(v.metaType().id()!=QMetaType::QVariantMap)return false;
            const auto map=v.toMap();
            for(auto i=map.begin();i!=map.end();++i){
                if(i.key()=="save_dir" || i.key()=="save_ask_dir"){if(i.value().metaType().id()!=QMetaType::QString)return false;}
                else if(i.key()=="save_dir_change"){if(i.value().metaType().id()!=QMetaType::Bool)return false;}
                else if(i.key()=="save_ways" || i.key()=="save_op" || i.key()=="location_state"){
                    bool ok=false;const int n=i.value().toInt(&ok);if(!ok || n<0 || n>(i.key()=="save_ways"?1:3))return false;
                }else return false;
            }return true;
        }
        if(key=="colorFormat")return v.toString()=="HEX"||v.toString()=="RGB";
        if(key=="shortcut")return v.metaType().id()==QMetaType::QString&&!v.toString().isEmpty();
        if(key=="logical"||key=="autoMagnifier"||key=="magnifier"||key=="stay"||key=="startup")return v.metaType().id()==QMetaType::Bool;
        bool ok=false;const int n=v.toInt(&ok);if(!ok)return false;
        if(key=="mode")return n==0;
        if(key=="zoom")return n==2||n==4||n==8;
        return n>=0&&n<=2;
    }
    QVariantMap values()const{
        auto result=defaults();for(auto i=result.begin();i!=result.end();++i){auto v=settings->value(i.key(),i.value());
            if(i.value().metaType().id()==QMetaType::Bool && v.metaType().id()==QMetaType::QString){
                if(v.toString()=="true")v=true;else if(v.toString()=="false")v=false;
            }
            if(valid(i.key(),v))i.value()=v;}return result;
    }
    bool set(const QString &key,const QVariant &value){
        if(!valid(key,value))return false;
        if(settings->status()!=QSettings::NoError)settings=open();
        const auto previous=settings->value(key);const bool existed=settings->contains(key);
        settings->setValue(key,value);settings->sync();
        if(settings->status()==QSettings::NoError)return true;
        // Roll back the in-memory value too: a failed write must not report a new setting.
        if(existed)settings->setValue(key,previous);else settings->remove(key);
        settings->sync();return false;
    }
};
