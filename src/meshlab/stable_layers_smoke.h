// SPDX-License-Identifier: GPL-2.0-or-later
// Opt-in integration checks for the standalone custom build only.
#ifndef STABLE_LAYERS_SMOKE_H
#define STABLE_LAYERS_SMOKE_H
#include <QApplication>
#include <QCheckBox>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMouseEvent>
#include <QScrollBar>
#include <QSettings>
#include <QSplitter>
#include <QTimer>
#include <QPushButton>
#include "mainwindow.h"
#include "stable_layer_tree.h"
#include "layerDialog.h"

inline void runStableLayersSmoke(QWidget* window)
{
    const QString report = qEnvironmentVariable("MESHLAB_STABLE_SELF_TEST");
    if (report.isEmpty())
        return;
    QTimer::singleShot(0, window, [window, report]() {
        QJsonObject checks;
        QTreeWidget* baseTree = window->findChild<QTreeWidget*>("meshTreeWidget");
        auto* tree = static_cast<StableLayerTree*>(baseTree);
        auto* details = window->findChild<QCheckBox*>("showLayerDetails");
        auto* follow = window->findChild<QCheckBox*>("autoScrollLayers");
        auto* splitter = window->findChild<QSplitter*>("stableLayersPanelSplitter");
        auto* layers = window->findChild<LayerDialog*>();
        const bool widgets = tree && details && follow && splitter && layers;
        checks["widgets_present"] = widgets;
        if (widgets) {
            const bool secondRun = qEnvironmentVariable("MESHLAB_STABLE_SELF_TEST_PHASE") == "restore";
            checks["meshes_loaded"] = tree->topLevelItemCount() >= 20;
            if (secondRun) {
                QSettings settings;
                checks["details_preference_restored"] = details->isChecked();
                checks["auto_scroll_preference_restored"] = !follow->isChecked();
                checks["list_position_restored"] = tree->verticalScrollBar()->value() == settings.value("StableLayers/testScroll").toInt();
                checks["splitter_sizes_restored"] = splitter->saveState() == settings.value("StableLayers/testSplitter").toByteArray();
                checks["window_size_restored"] = window->size() == settings.value("StableLayers/testWindowSize").toSize();
                auto* selectAll = window->findChild<QPushButton*>("selectAllMeshLayers");
                auto* deleteSelected = window->findChild<QPushButton*>("deleteSelectedMeshLayers");
                auto* deleteAll = window->findChild<QPushButton*>("deleteAllMeshLayers");
                checks["layer_action_buttons_present"] = selectAll && deleteSelected && deleteAll;
                if (selectAll && deleteSelected && deleteAll) {
                    const int originalCount = tree->topLevelItemCount();
                    selectAll->click();
                    checks["select_all_selects_all_meshes"] = tree->selectedItems().size() == originalCount;
                    details->setChecked(false);
                    checks["multi_selection_survives_rebuild"] = tree->selectedItems().size() == originalCount;
                    follow->setChecked(false);
                    tree->verticalScrollBar()->setValue(0);
                    tree->clearSelection();
                    auto clickRow = [tree](int row, Qt::KeyboardModifiers modifiers) {
                        const QPoint position = tree->visualRect(tree->model()->index(row, 2)).center();
                        QMouseEvent press(QEvent::MouseButtonPress, position, Qt::LeftButton, Qt::LeftButton, modifiers);
                        QMouseEvent release(QEvent::MouseButtonRelease, position, Qt::LeftButton, Qt::NoButton, modifiers);
                        QApplication::sendEvent(tree->viewport(), &press);
                        QApplication::sendEvent(tree->viewport(), &release);
                    };
                    clickRow(0, Qt::NoModifier);
                    clickRow(2, Qt::ControlModifier);
                    checks["ctrl_click_selects_multiple_meshes"] = tree->selectedItems().size() == 2;
                    clickRow(4, Qt::ShiftModifier);
                    checks["shift_click_selects_range"] = tree->selectedItems().size() >= 3;
                    const int subset = tree->selectedItems().size();
                    deleteSelected->click();
                    checks["delete_selected_removes_only_subset"] = subset > 0 && subset < originalCount
                        && tree->topLevelItemCount() == originalCount-subset;
                    selectAll->click();
                    deleteSelected->click();
                    checks["select_all_then_delete_selected_clears_meshes"] = tree->topLevelItemCount() == 0;
                    MainWindow* main = qobject_cast<MainWindow*>(window);
                    main->importMeshWithLayerManagement(QApplication::arguments().at(1));
                    main->importMeshWithLayerManagement(QApplication::arguments().at(2));
                    checks["can_import_again_after_clearing"] = tree->topLevelItemCount() == 2;
                    tree->clearSelection();
                    deleteAll->click();
                    checks["delete_all_works_without_selection"] = tree->topLevelItemCount() == 0;
                    checks["delete_buttons_disabled_when_empty"] = !deleteSelected->isEnabled() && !deleteAll->isEnabled();
                    bool filesExist = true;
                    for (const QString& file : QApplication::arguments().mid(1))
                        filesExist = filesExist && QFile::exists(file);
                    checks["deletion_keeps_source_files"] = filesExist;
                    checks["resize_handles_are_visible_and_draggable"] = splitter->handleWidth() >= 12
                        && !splitter->handle(1)->toolTip().isEmpty();
                    const int beforeHeight = splitter->sizes()[0];
                    QSplitterHandle* handle = splitter->handle(1);
                    const QPoint local(handle->width()/2, handle->height()/2);
                    const QPoint global = handle->mapToGlobal(local);
                    QMouseEvent press(QEvent::MouseButtonPress, local, global, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                    QMouseEvent move(QEvent::MouseMove, local+QPoint(0,30), global+QPoint(0,30), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
                    QMouseEvent release(QEvent::MouseButtonRelease, local+QPoint(0,30), global+QPoint(0,30), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
                    QApplication::sendEvent(handle,&press);
                    QApplication::sendEvent(handle,&move);
                    QApplication::sendEvent(handle,&release);
                    checks["dragging_divider_changes_list_height"] = splitter->sizes()[0] != beforeHeight;
                }
            } else {
                checks["details_off_by_default"] = !details->isChecked();
                checks["auto_scroll_off_by_default"] = !follow->isChecked();
                bool noChildren = true;
                for (int i = 0; i < tree->topLevelItemCount(); ++i)
                    noChildren = noChildren && tree->topLevelItem(i)->childCount() == 0;
                checks["details_hidden"] = noChildren;
                tree->verticalScrollBar()->setValue(0);
                tree->setCurrentItem(tree->topLevelItem(tree->topLevelItemCount()-1));
                checks["selection_does_not_scroll"] = tree->verticalScrollBar()->value() == 0;
                follow->setChecked(true);
                checks["opt_in_auto_scroll_works"] = tree->verticalScrollBar()->value() > 0;
                follow->setChecked(false);
                tree->verticalScrollBar()->setValue(0);
                details->setChecked(true);
                checks["details_can_be_enabled"] = tree->topLevelItem(0)->childCount() > 0;
                QTreeWidgetItem* first = tree->topLevelItem(0);
                const bool wasExpanded = first->isExpanded();
                const QPoint pos = tree->visualItemRect(first).center();
                QMouseEvent dbl(QEvent::MouseButtonDblClick, pos, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                QApplication::sendEvent(tree->viewport(), &dbl);
                checks["double_click_does_not_expand"] = tree->topLevelItem(0)->isExpanded() == wasExpanded;
                details->setChecked(false);
                checks["details_can_be_disabled"] = tree->topLevelItem(0)->childCount() == 0;
                // An actual viewport click triggers MeshLab's document-change
                // signal, full list rebuild and rendering toolbar refresh.
                tree->verticalScrollBar()->setValue(qMin(100, tree->verticalScrollBar()->maximum()));
                const int scroll = tree->verticalScrollBar()->value();
                QTreeWidgetItem* visible = tree->itemAt(QPoint(40, 12));
                if (visible) {
                    const QPoint click(45, tree->visualItemRect(visible).center().y());
                    QMouseEvent press(QEvent::MouseButtonPress, click, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                    QMouseEvent release(QEvent::MouseButtonRelease, click, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
                    QApplication::sendEvent(tree->viewport(), &press);
                    QApplication::sendEvent(tree->viewport(), &release);
                    checks["click_and_rebuild_preserves_scroll"] = tree->verticalScrollBar()->value() == scroll;
                } else {
                    checks["click_and_rebuild_preserves_scroll"] = false;
                }
                details->setChecked(true);
                window->showNormal();
                window->resize(1100, 780);
                QApplication::processEvents();
                splitter->setSizes({280, 210, 110});
                tree->verticalScrollBar()->setValue(qMin(100, tree->verticalScrollBar()->maximum()));
                layers->savePanelPreferences();
                QSettings settings;
                settings.setValue("StableLayers/testScroll", tree->verticalScrollBar()->value());
                settings.setValue("StableLayers/testSplitter", splitter->saveState());
                settings.setValue("StableLayers/testWindowSize", window->size());
                checks["panel_sizes_can_be_changed"] = splitter->sizes().size() == 3 && splitter->sizes()[0] > 0;
            }
        }
        bool success = true;
        for (auto i = checks.constBegin(); i != checks.constEnd(); ++i)
            success = success && i.value().toBool();
        QJsonObject result;
        result["passed"] = success;
        result["checks"] = checks;
        QFile file(report);
        if (file.open(QIODevice::WriteOnly))
            file.write(QJsonDocument(result).toJson());
        QApplication::exit(success ? 0 : 1);
    });
}
#endif
