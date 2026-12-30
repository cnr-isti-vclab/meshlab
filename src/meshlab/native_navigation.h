// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef MESHLAB_NATIVE_NAVIGATION_H
#define MESHLAB_NATIVE_NAVIGATION_H

#include <QCheckBox>
#include <QFrame>
#include <QElapsedTimer>
#include <QGridLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QSet>
#include <QSettings>
#include <QSpinBox>
#include <QTimer>
#include <QToolButton>
#include "glarea.h"

// Native child widget: changes only the trackball quaternion. No system input,
// cursor movement, clipboard access, mouse simulation or image recognition.
class NativeNavigation : public QFrame
{
    GLArea* view;
    QSpinBox* speed;
    QCheckBox* arrowKeys;
    QTimer repeat;
    QElapsedTimer frameClock;
    QSet<int> keys;
    int buttonX = 0, buttonY = 0;
    bool embedded = false;

    void place() { if(embedded) return; move(view->mapTo(parentWidget(), QPoint(12, qMax(12, view->height() - height() - 95)))); raise(); }
    void stop() { repeat.stop(); keys.clear(); buttonX = buttonY = 0; }
    static QPoint direction(int key) {
        switch(key) {
        case Qt::Key_Left: case Qt::Key_4: return QPoint(-1,0);
        case Qt::Key_Right: case Qt::Key_6: return QPoint(1,0);
        case Qt::Key_Up: case Qt::Key_8: return QPoint(0,-1);
        case Qt::Key_Down: case Qt::Key_2: return QPoint(0,1);
        case Qt::Key_7: case Qt::Key_Home: return QPoint(-1,-1);
        case Qt::Key_9: case Qt::Key_PageUp: return QPoint(1,-1);
        case Qt::Key_1: case Qt::Key_End: return QPoint(-1,1);
        case Qt::Key_3: case Qt::Key_PageDown: return QPoint(1,1);
        default: return QPoint();
        }
    }
    static bool navigationKey(int key, Qt::KeyboardModifiers modifiers) {
        if(direction(key).isNull()) return false;
        // With Num Lock off, the keypad diagonals arrive as navigation keys.
        if(key==Qt::Key_Home || key==Qt::Key_End || key==Qt::Key_PageUp || key==Qt::Key_PageDown)
            return modifiers.testFlag(Qt::KeypadModifier);
        return true;
    }
    void step(qint64 elapsedMs = 16) {
        int dx = buttonX, dy = buttonY;
        if (!dx && !dy) {
            for(int key : keys) { const QPoint d=direction(key); dx+=d.x(); dy+=d.y(); }
        }
        if (!dx && !dy) return;
        vcg::Point3f axis(float(dy), float(dx), 0.0f);
        axis.Normalize();
        // Keep the previous angular velocity (6 degrees/second at speed 1),
        // but distribute it over precise animation frames instead of 250 ms jumps.
        const float degrees = float(speed->value()) * 6.0f * float(elapsedMs) / 1000.0f;
        const float radians = degrees * float(M_PI / 180.0);
        view->trackball.track.rot = vcg::Quaternionf(radians, axis) * view->trackball.track.rot;
        view->trackball.track.rot.Normalize();
        view->update();
    }

protected:
    bool eventFilter(QObject* obj, QEvent* event) override {
        if (obj != view) return false;
        if (event->type() == QEvent::Resize || event->type() == QEvent::Show) { show(); place(); }
        if (event->type() == QEvent::FocusOut || event->type() == QEvent::Hide) stop();
        if (event->type() == QEvent::Hide) hide();
        if (event->type() == QEvent::ShortcutOverride || event->type() == QEvent::KeyPress || event->type() == QEvent::KeyRelease) {
            auto* key = static_cast<QKeyEvent*>(event);
            const bool plain=(key->modifiers() & ~Qt::KeypadModifier)==Qt::NoModifier;
            const bool navigation=navigationKey(key->key(),key->modifiers()) || keys.contains(key->key());
            if (navigation && arrowKeys->isChecked() && (plain || keys.contains(key->key()))) {
                if(event->type()==QEvent::ShortcutOverride) {
                    // Prevent MeshLab's fixed 15-degree keypad QAction from
                    // consuming the key before our smooth movement handler.
                    event->accept(); return true;
                }
                if (!key->isAutoRepeat()) {
                    if (event->type() == QEvent::KeyPress) {
                        keys.insert(key->key());
                        if (!repeat.isActive()) { frameClock.start(); step(); repeat.start(); }
                    } else {
                        keys.remove(key->key());
                        if (keys.isEmpty()) repeat.stop();
                    }
                }
                event->accept();
                return true;
            }
        }
        return false;
    }

public:
    explicit NativeNavigation(GLArea* parent) : QFrame(parent), view(parent) {
        setObjectName("nativeRotationPanel");
        setParent(view->window());
        setAttribute(Qt::WA_NativeWindow);
        connect(view, &QObject::destroyed, this, &QObject::deleteLater);
        setFrameShape(QFrame::StyledPanel);
        setAutoFillBackground(true);
        auto* grid = new QGridLayout(this);
        grid->setContentsMargins(7,7,7,7);
        grid->setSpacing(3);
        grid->addWidget(new QLabel(tr("Rotate 360 degrees"), this), 0,0,1,4);
        const char* names[] = {"NW", "N", "NE", "W", "Stop", "E", "SW", "S", "SE"};
        const ushort symbols[] = {0x2196,0x2191,0x2197,0x2190,0x25a0,0x2192,0x2199,0x2193,0x2198};
        for (int i = 0; i < 9; ++i) {
            auto* button = new QToolButton(this);
            button->setObjectName(QString("rotate%1").arg(names[i]));
            button->setText(QString(QChar(symbols[i])));
            button->setFixedSize(32,30);
            button->setFocusPolicy(Qt::NoFocus);
            grid->addWidget(button,1+i/3,i%3);
            const int dx = i%3-1, dy = i/3-1;
            if (i == 4) connect(button,&QToolButton::pressed,this,[this](){stop();});
            else {
                connect(button,&QToolButton::pressed,this,[this,dx,dy](){
                    stop(); buttonX=dx; buttonY=dy; frameClock.start(); step(); repeat.start();
                });
                connect(button,&QToolButton::released,this,[this](){stop();});
            }
        }
        auto* side = new QVBoxLayout();
        side->addWidget(new QLabel(tr("Speed"),this));
        speed = new QSpinBox(this);
        speed->setObjectName("nativeRotationSpeed");
        speed->setRange(1,10);
        speed->setValue(QSettings().value("NativeNavigation/speed",1).toInt());
        speed->setToolTip(tr("Smooth rotation: 1 = 6 degrees/second; 10 = 60 degrees/second"));
        side->addWidget(speed);
        arrowKeys = new QCheckBox(tr("Keyboard"),this);
        arrowKeys->setObjectName("nativeRotationArrowKeys");
        arrowKeys->setToolTip(tr("Use arrows or 1/2/3/4/6/7/8/9 to rotate at the selected speed. Hold to move smoothly. Ctrl/Alt/Shift shortcuts are unchanged."));
        arrowKeys->setChecked(QSettings().value("NativeNavigation/arrows",true).toBool());
        side->addWidget(arrowKeys);
        side->addStretch();
        grid->addLayout(side,1,3,3,1);
        grid->addWidget(new QLabel(tr("1 = fine   10 = normal"),this),4,0,1,4);
        repeat.setTimerType(Qt::PreciseTimer);
        repeat.setInterval(16);
        connect(&repeat,&QTimer::timeout,this,[this](){
            // Do not turn a stalled render into a large catch-up jump.
            const qint64 elapsed=qBound<qint64>(1,frameClock.restart(),50);
            step(elapsed);
        });
        connect(speed, QOverload<int>::of(&QSpinBox::valueChanged),this,[](int value){QSettings().setValue("NativeNavigation/speed",value);});
        connect(arrowKeys,&QCheckBox::toggled,this,[this](bool value){stop();QSettings().setValue("NativeNavigation/arrows",value);});
        view->installEventFilter(this);
        adjustSize();
        QTimer::singleShot(0,this,[this](){
            // Wait until the viewer belongs to its main window before making
            // the controls a native sibling of the OpenGL viewport.
            setParent(view->window());
            embedded=false;
            adjustSize();
            place(); show(); raise();
        });
    }
};
#endif
