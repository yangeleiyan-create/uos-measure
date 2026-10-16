#pragma once
#include <QObject>
#include <QPointer>
#include <QQuickWindow>
#include <QVariantMap>
#include <QRect>
#include <QImage>
#include <memory>
#include <functional>
class QWidget;
class InspectionToolbar : public QObject {
    Q_OBJECT
    Q_PROPERTY(QRect geometry READ geometry NOTIFY geometryChanged)
public:
    explicit InspectionToolbar(QObject *parent=nullptr,const QVariantMap &saveConfig={},std::function<bool(const QVariantMap &)> persist={});
    Q_INVOKABLE QVariantMap saveOptions() const;
    Q_INVOKABLE void savedTo(const QString &path);
    void reloadSaveOptions(const QVariantMap &config);
    ~InspectionToolbar() override;
    Q_INVOKABLE void setState(QQuickWindow *window,const QVariantMap &state);
    QRect geometry()const;
    QWidget *widget()const;
    QWidget *propertyWidget()const;
    void setBackground(const QImage &image,const QRect &geometry);
signals:
    void action(QString name,QVariant value);
    void geometryChanged();
private:
    struct Ui;
    std::unique_ptr<Ui> ui;
    QPointer<QQuickWindow> canvas;
    QVariantMap current;
    bool syncing=false;
    void send(const QString &name,const QVariant &value={});
    void arrange();
};
