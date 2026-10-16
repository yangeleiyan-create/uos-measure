#pragma once
#include <QObject>
#include <memory>
class DesktopShortcut : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    struct Impl;
    std::unique_ptr<Impl> d;
public:
    DesktopShortcut();
    ~DesktopShortcut();
    QString status() const;
    Q_INVOKABLE void setRecording(bool recording,const QString &sequence);
    Q_INVOKABLE void rememberFocus();
    Q_INVOKABLE void restoreFocus();
    bool configure(const QString &sequence);
signals:
    void activated();
    void statusChanged();
};
