#pragma once

#include <QCheckBox>
#include <QCoreApplication>
#include <QFocusEvent>
#include <QKeyEvent>
#include <QQuickItem>
#include <QQuickWindow>
#include <QStyleOptionButton>
#include <DGuiApplicationHelper>

// The file manager's Display Preview uses QWidget QCheckBox. DTK's QML
// CheckBox has a different indicator. Host the actual system widget without
// replacing its painting, system colors, font, hit testing or mouse states.
class NativeCheckBox : public QQuickItem {
    Q_OBJECT
    Q_PROPERTY(QString text READ text WRITE setText NOTIFY textChanged)
    Q_PROPERTY(bool checked READ checked WRITE setChecked NOTIFY checkedChanged)
public:
    explicit NativeCheckBox(QQuickItem *parent = nullptr) : QQuickItem(parent) {
        setActiveFocusOnTab(true);
        box.setAttribute(Qt::WA_NativeWindow);
        box.setAttribute(Qt::WA_ShowWithoutActivating);
        box.setObjectName(QStringLiteral("systemLogicalCheckBox"));
        box.installEventFilter(this);
        box.winId();
        auto theme = Dtk::Gui::DGuiApplicationHelper::instance();
        auto applyPalette = [this, theme] { box.setPalette(theme->applicationPalette()); };
        connect(theme, &Dtk::Gui::DGuiApplicationHelper::applicationPaletteChanged, this, applyPalette);
        applyPalette();
        connect(&box, &QCheckBox::toggled, this, &NativeCheckBox::checkedChanged);
        connect(&box, &QCheckBox::clicked, this, &NativeCheckBox::clicked);
        connect(this, &QQuickItem::windowChanged, this, [this](QQuickWindow *window) {
            if (frameConnection) disconnect(frameConnection);
            if (visibilityConnection) disconnect(visibilityConnection);
            if (activationConnection) disconnect(activationConnection);
            box.hide();
            box.windowHandle()->setParent(window);
            if (window) {
                frameConnection = connect(window, &QQuickWindow::afterAnimating, this, &NativeCheckBox::sync);
                visibilityConnection = connect(window, &QWindow::visibleChanged, this, &NativeCheckBox::sync);
                activationConnection = connect(window, &QWindow::activeChanged, this, &NativeCheckBox::syncActivation);
            }
            sync();
            syncActivation();
        });
        connect(this, &QQuickItem::visibleChanged, this, &NativeCheckBox::sync);
        connect(this, &QQuickItem::enabledChanged, this, &NativeCheckBox::sync);
        updateSize();
    }
    ~NativeCheckBox() override {
        disconnect(this, nullptr, this, nullptr);
        disconnect(frameConnection); disconnect(visibilityConnection); disconnect(activationConnection);
        box.hide(); box.windowHandle()->setParent(nullptr);
    }
    QString text() const { return box.text(); }
    void setText(const QString &value) {
        if (box.text() == value) return;
        box.setText(value); updateSize(); emit textChanged();
    }
    bool checked() const { return box.isChecked(); }
    void setChecked(bool value) { box.setChecked(value); }
    QCheckBox *widget() { return &box; }
signals:
    void textChanged();
    void checkedChanged();
    void clicked();
protected:
    void geometryChange(const QRectF &now, const QRectF &before) override {
        QQuickItem::geometryChange(now, before); sync();
    }
    void focusInEvent(QFocusEvent *event) override {
        QQuickItem::focusInEvent(event);
        box.setFocus(event->reason());
        box.update();
    }
    void focusOutEvent(QFocusEvent *event) override {
        QQuickItem::focusOutEvent(event);
        box.clearFocus(); box.update();
    }
    void keyPressEvent(QKeyEvent *event) override {
        if (event->key() == Qt::Key_Space) QCoreApplication::sendEvent(&box, event);
        else QQuickItem::keyPressEvent(event);
    }
    void keyReleaseEvent(QKeyEvent *event) override {
        if (event->key() == Qt::Key_Space) QCoreApplication::sendEvent(&box, event);
        else QQuickItem::keyReleaseEvent(event);
    }
    bool eventFilter(QObject *watched, QEvent *event) override {
        if (watched == &box) {
            if (event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange)
                updateSize();
            if (event->type() == QEvent::KeyPress) {
                auto key = static_cast<QKeyEvent *>(event);
                if (key->key() == Qt::Key_Tab || key->key() == Qt::Key_Backtab) {
                    const bool forward = key->key() == Qt::Key_Tab && !(key->modifiers() & Qt::ShiftModifier);
                    if (auto next = nextItemInFocusChain(forward); next && next != this) {
                        box.clearFocus();
                        if (window()) window()->requestActivate();
                        next->forceActiveFocus(forward ? Qt::TabFocusReason : Qt::BacktabFocusReason);
                        return true;
                    }
                }
            }
        }
        return QQuickItem::eventFilter(watched, event);
    }
private:
    void updateSize() {
        const QSize size = box.sizeHint();
        setImplicitSize(size.width(), size.height());
    }
    void sync() {
        box.setEnabled(isEnabled());
        if (!window() || !window()->isVisible() || !isVisible() || width() <= 0 || height() <= 0) {
            box.hide(); return;
        }
        box.setGeometry(QRect(mapToScene(QPointF()).toPoint(), QSize(qRound(width()), qRound(height()))));
        box.show();
    }
    void syncActivation() {
        box.update();
    }
    class EmbeddedCheckBox : public QCheckBox {
    public:
        explicit EmbeddedCheckBox(NativeCheckBox *owner) : owner(owner) {}
    protected:
        void initStyleOption(QStyleOptionButton *option) const override {
            QCheckBox::initStyleOption(option);
            // QWidget has no QWidget parent in this QQuickWindow. Supply the
            // host activation to the stock style without changing application
            // focus, system colors, indicator drawing or pointer states.
            auto host = owner->window();
            if (host) {
                option->state.setFlag(QStyle::State_Active, host->isActive());
                option->state.setFlag(QStyle::State_HasFocus, hasFocus() || owner->hasActiveFocus());
                option->palette.setCurrentColorGroup(!isEnabled() ? QPalette::Disabled
                    : host->isActive() ? QPalette::Active : QPalette::Inactive);
            }
        }
    private:
        NativeCheckBox *owner;
    } box{this};
    QMetaObject::Connection frameConnection;
    QMetaObject::Connection visibilityConnection;
    QMetaObject::Connection activationConnection;
};
