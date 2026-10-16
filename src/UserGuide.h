#pragma once
#include <QFile>
#include <QSaveFile>
#include <QDir>
#include <QStandardPaths>
#include <QUrl>
class UserGuide {
public:
    static QString text(const QString &shortcut){
        QFile file(":/docs/help.html");if(!file.open(QIODevice::ReadOnly))return {};
        return QString::fromUtf8(file.readAll()).replace("%SHORTCUT%",shortcut.toHtmlEscaped());
    }
    static QUrl document(const QString &shortcut){
        const QByteArray data=text(shortcut).toUtf8();if(data.isEmpty())return {};
        const QString directory=QStandardPaths::writableLocation(QStandardPaths::CacheLocation)+"/help";
        if(!QDir().mkpath(directory))return {};
        const QString path=directory+"/index.html";QFile current(path);
        if(current.open(QIODevice::ReadOnly)&&current.readAll()==data)return QUrl::fromLocalFile(path);
        current.close();QSaveFile file(path);
        if(!file.open(QIODevice::WriteOnly)||file.write(data)!=data.size()||!file.commit())return {};
        return QUrl::fromLocalFile(path);
    }
};
