// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef MESHLAB_NATIVE_CONTROLS_SMOKE_H
#define MESHLAB_NATIVE_CONTROLS_SMOKE_H
#include <QApplication>
#include <QFile>
#include <QFileInfo>
#include <QStyle>
#include <QEventLoop>
#include <QElapsedTimer>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPushButton>
#include <QSpinBox>
#include <QScrollBar>
#include <QToolButton>
#include <QTimer>
#include "mainwindow.h"
#include <common/mlapplication.h>
#include "layerDialog.h"
#include "stable_layer_tree.h"

inline void runNativeControlsSmoke(MainWindow* window) {
    const QString report=qEnvironmentVariable("MESHLAB_NATIVE_SELF_TEST");
    if(report.isEmpty()) return;
    QTimer::singleShot(1400,window,[window,report](){
        QJsonObject checks;
        QJsonObject metrics;
        if(qApp->property("meshlabPortable").toBool()) {
            QSettings settings;
            const QString root=QCoreApplication::applicationDirPath();
            checks["portable_settings_use_ini"]=QSettings::defaultFormat()==QSettings::IniFormat && settings.format()==QSettings::IniFormat;
            checks["portable_settings_stay_inside_copied_folder"]=QFileInfo(settings.fileName()).absoluteFilePath().startsWith(root+"/Settings/",Qt::CaseInsensitive);
            checks["portable_ui_defaults_loaded"]=settings.value("Portable/schema").toInt()==1 && settings.value("StableLayers/initialized").toBool();
            checks["portable_style_restored"]=qApp->style()->objectName()==settings.value("Portable/style").toString();
            checks["portable_extra_plugins_stay_inside_copied_folder"]=MeshLabApplication::extraPluginsLocation().startsWith(root+"/Extras/",Qt::CaseInsensitive);
            checks["portable_extra_shaders_stay_inside_copied_folder"]=MeshLabApplication::extraShadersLocation().startsWith(root+"/Extras/",Qt::CaseInsensitive);
        }

        auto* view=window->GLA();
        auto* layers=window->findChild<LayerDialog*>();
        auto* tree=window->findChild<StableLayerTree*>("meshTreeWidget");
        auto* show=window->findChild<QPushButton*>("showAllMeshLayers");
        auto* hide=window->findChild<QPushButton*>("hideAllMeshLayers");
        auto* speed=view?window->findChild<QSpinBox*>("nativeRotationSpeed"):nullptr;
        checks["native_controls_present"]=view && layers && tree && show && hide && speed;
        checks["meshes_loaded"]=window->meshDoc()->meshNumber()>=2;
        if(view && layers && tree && show && hide && speed) {
            auto allVisible=[window,view](bool expected){
                for(MeshModel& mesh:window->meshDoc()->meshIterator())
                    if(mesh.isVisible()!=expected || view->meshVisibilityMap.value(mesh.id())!=expected) return false;
                return true;
            };
            const int count=window->meshDoc()->meshNumber();
            tree->clearSelection(); tree->topLevelItem(1)->setSelected(true);
            auto selected=tree->selectedItems(); const int scroll=tree->verticalScrollBar()->value();
            hide->click(); checks["hide_all_updates_document_and_renderer"]=allVisible(false);
            hide->click(); checks["hide_all_is_idempotent"]=allVisible(false);
            show->click(); checks["show_all_updates_document_and_renderer"]=allVisible(true);
            show->click(); checks["show_all_is_idempotent"]=allVisible(true);
            auto* eyes=window->findChild<QCheckBox*>("allLayerEyes");
            checks["all_eyes_switch_present"]=eyes != nullptr;
            if(eyes) {
                checks["all_eyes_checked_when_visible"]=eyes->checkState()==Qt::Checked;
                eyes->click(); checks["one_click_closes_all_eyes"]=allVisible(false) && eyes->checkState()==Qt::Unchecked;
                eyes->click(); checks["second_click_opens_all_eyes"]=allVisible(true) && eyes->checkState()==Qt::Checked;
                layers->meshItemClicked(tree->topLevelItem(0),0);
                checks["mixed_eyes_shows_dash"]=eyes->checkState()==Qt::PartiallyChecked;
                eyes->click(); checks["mixed_eyes_click_opens_every_eye"]=allVisible(true) && eyes->checkState()==Qt::Checked;
                eyes->click(); checks["next_click_closes_every_eye"]=allVisible(false) && eyes->checkState()==Qt::Unchecked;
                show->click();
            }

            layers->meshItemClicked(tree->topLevelItem(0),0);
            bool hasHidden=false;for(MeshModel& mesh:window->meshDoc()->meshIterator())hasHidden=hasHidden || !mesh.isVisible();
            checks["individual_eye_still_toggles"]=hasHidden;
            hide->click(); checks["mixed_to_hidden"]=allVisible(false);
            show->click(); checks["hidden_to_visible"]=allVisible(true);
            checks["layer_count_unchanged"]=window->meshDoc()->meshNumber()==count;
            checks["selection_preserved"]=tree->selectedItems()==selected;
            checks["scroll_preserved"]=tree->verticalScrollBar()->value()==scroll;
            const float scale=view->trackball.track.sca;
            const auto translation=view->trackball.track.tra;
            const auto original=view->trackball.track.rot;
            auto angle=[view,original](){
                double dot=0;for(int i=0;i<4;i++)dot+=double(original[i])*view->trackball.track.rot[i];
                return 2.0*acos(qMin(1.0,fabs(dot)))*180.0/M_PI;
            };
            auto* east=window->findChild<QToolButton*>("rotateE");
            if(east) {
                speed->setValue(1);east->click();checks["speed_1_has_fine_first_frame"]=fabs(angle()-0.096)<0.03;
                view->trackball.track.rot=original;
                speed->setValue(10);east->click();checks["speed_10_has_proportional_first_frame"]=fabs(angle()-0.96)<0.03;
                speed->setValue(1);
                for(const char* name:{"NW","N","NE","W","E","SW","S","SE"})
                    for(int i=0;i<4;i++)window->findChild<QToolButton*>(QString("rotate%1").arg(name))->click();
                checks["rotation_preserves_scale"]=view->trackball.track.sca==scale;
                checks["rotation_preserves_translation"]=view->trackball.track.tra==translation;
                view->trackball.track.rot=original;
                QKeyEvent press(QEvent::KeyPress,Qt::Key_Right,Qt::NoModifier);
                QKeyEvent release(QEvent::KeyRelease,Qt::Key_Right,Qt::NoModifier);
                QApplication::sendEvent(view,&press);QApplication::sendEvent(view,&release);
                checks["arrow_key_rotates_internally"]=fabs(angle()-0.096)<0.03;
                view->trackball.track.rot=original;
                int frames=0; double maxJump=0, previousAngle=0;
                QTimer sampler; sampler.setTimerType(Qt::PreciseTimer); sampler.setInterval(16);
                QObject::connect(&sampler,&QTimer::timeout,window,[&](){
                    double current=angle();maxJump=qMax(maxJump,fabs(current-previousAngle));previousAngle=current;frames++;
                });
                QMetaObject::invokeMethod(east,"pressed",Qt::DirectConnection);
                sampler.start();
                QEventLoop hold;QTimer::singleShot(500,&hold,&QEventLoop::quit);hold.exec();
                sampler.stop();QMetaObject::invokeMethod(east,"released",Qt::DirectConnection);
                const double slowAngle=angle();
                checks["smooth_hold_has_many_intermediate_frames"]=frames>=12;
                checks["smooth_hold_avoids_large_jumps"]=maxJump<0.7;
                checks["speed_1_hold_keeps_previous_angular_velocity"]=slowAngle>2.0 && slowAngle<4.2;
                const auto stopped=view->trackball.track.rot;
                QEventLoop pause;QTimer::singleShot(80,&pause,&QEventLoop::quit);pause.exec();
                checks["release_stops_rotation_immediately"]=view->trackball.track.rot==stopped;
                speed->setValue(10);view->trackball.track.rot=original;
                QMetaObject::invokeMethod(east,"pressed",Qt::DirectConnection);
                QEventLoop fast;QTimer::singleShot(500,&fast,&QEventLoop::quit);fast.exec();
                QMetaObject::invokeMethod(east,"released",Qt::DirectConnection);
                const double fastAngle=angle();
                metrics["frames_in_half_second"]=frames;
                metrics["largest_slow_step_degrees"]=maxJump;
                metrics["slow_hold_degrees"]=slowAngle;
                metrics["fast_hold_degrees"]=fastAngle;
                checks["smooth_speed_10_is_ten_times_speed_1"]=fastAngle/slowAngle>8.0 && fastAngle/slowAngle<12.0;
                checks["smooth_hold_preserves_scale"]=view->trackball.track.sca==scale;
                checks["smooth_hold_preserves_translation"]=view->trackball.track.tra==translation;
                speed->setValue(1);view->trackball.track.rot=original;
                const int digitKeys[]={Qt::Key_1,Qt::Key_2,Qt::Key_3,Qt::Key_4,Qt::Key_6,Qt::Key_7,Qt::Key_8,Qt::Key_9};
                const char* mappedButtons[]={"SW","S","SE","W","E","NW","N","NE"};
                for(int index=0;index<8;index++) {
                    view->trackball.track.rot=original;
                    window->findChild<QToolButton*>(QString("rotate%1").arg(mappedButtons[index]))->click();
                    const auto expected=view->trackball.track.rot;
                    for(Qt::KeyboardModifiers modifiers:{Qt::KeyboardModifiers(Qt::NoModifier),Qt::KeyboardModifiers(Qt::KeypadModifier)}) {
                        view->trackball.track.rot=original;
                        QKeyEvent override(QEvent::ShortcutOverride,digitKeys[index],modifiers);override.setAccepted(false);
                        QApplication::sendEvent(view,&override);
                        QKeyEvent down(QEvent::KeyPress,digitKeys[index],modifiers);
                        QApplication::sendEvent(view,&down);
                        const auto first=view->trackball.track.rot;
                        QKeyEvent autorepeat(QEvent::KeyPress,digitKeys[index],modifiers,QString(),true,5);
                        QApplication::sendEvent(view,&autorepeat);
                        QKeyEvent up(QEvent::KeyRelease,digitKeys[index],modifiers);
                        QApplication::sendEvent(view,&up);
                        checks[QString("%1_%2_uses_smooth_direction").arg(modifiers==Qt::NoModifier?"digit":"keypad").arg(index<4?index+1:index+2)]
                            =override.isAccepted() && view->trackball.track.rot==expected && first==expected;
                    }
                }
                const int keypadAliases[]={Qt::Key_End,Qt::Key_Home,Qt::Key_PageUp,Qt::Key_PageDown};
                const char* aliasButtons[]={"SW","NW","NE","SE"};
                for(int index=0;index<4;index++) {
                    view->trackball.track.rot=original;
                    window->findChild<QToolButton*>(QString("rotate%1").arg(aliasButtons[index]))->click();
                    const auto expected=view->trackball.track.rot;view->trackball.track.rot=original;
                    QKeyEvent down(QEvent::KeyPress,keypadAliases[index],Qt::KeypadModifier);
                    QKeyEvent up(QEvent::KeyRelease,keypadAliases[index],Qt::NoModifier);
                    QApplication::sendEvent(view,&down);QApplication::sendEvent(view,&up);
                    checks[QString("num_lock_off_diagonal_%1").arg(index)]=view->trackball.track.rot==expected;
                }
                auto holdKeypad=[&](int value){
                    speed->setValue(value);view->trackball.track.rot=original;
                    QKeyEvent down(QEvent::KeyPress,Qt::Key_6,Qt::KeypadModifier);
                    QApplication::sendEvent(view,&down);
                    QTimer repeatKeys;repeatKeys.setInterval(30);
                    QObject::connect(&repeatKeys,&QTimer::timeout,window,[&](){
                        QKeyEvent autorepeat(QEvent::KeyPress,Qt::Key_6,Qt::KeypadModifier,QString(),true,1);
                        QApplication::sendEvent(view,&autorepeat);
                    });
                    repeatKeys.start();QEventLoop loop;QTimer::singleShot(500,&loop,&QEventLoop::quit);loop.exec();repeatKeys.stop();
                    QKeyEvent up(QEvent::KeyRelease,Qt::Key_6,Qt::KeypadModifier);QApplication::sendEvent(view,&up);
                    return angle();
                };
                const double keypadSlow=holdKeypad(1),keypadFast=holdKeypad(10);
                metrics["keypad_speed_1_hold_degrees"]=keypadSlow;metrics["keypad_speed_10_hold_degrees"]=keypadFast;
                checks["keypad_hold_matches_button_speed"]=keypadSlow/slowAngle>0.8 && keypadSlow/slowAngle<1.2;
                checks["keypad_hold_obeys_speed_setting"]=keypadFast/keypadSlow>8.0 && keypadFast/keypadSlow<12.0;
                checks["keypad_preserves_zoom_and_translation"]=view->trackball.track.sca==scale && view->trackball.track.tra==translation;
                speed->setValue(1);view->trackball.track.rot=original;
            }
        }
        bool passed=true;for(auto i=checks.begin();i!=checks.end();++i)passed=passed && i.value().toBool();
        QJsonObject result;result["passed"]=passed;result["checks"]=checks;result["metrics"]=metrics;
        QFile file(report);if(file.open(QIODevice::WriteOnly))file.write(QJsonDocument(result).toJson());
        if(qEnvironmentVariable("MESHLAB_NATIVE_PREVIEW").isEmpty()) QApplication::exit(passed?0:1);
    });
}
#endif
