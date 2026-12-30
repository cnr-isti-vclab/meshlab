// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef STABLE_LAYER_TREE_H
#define STABLE_LAYER_TREE_H

#include <QTreeWidget>

// Selecting a layer must not silently move the list under the pointer.
// Wheel/scrollbar navigation still works normally. Following the current
// selection is available explicitly through the Auto-scroll checkbox.
class StableLayerTree : public QTreeWidget
{
public:
    explicit StableLayerTree(QWidget* parent = nullptr) : QTreeWidget(parent) {}
    void setFollowSelection(bool enabled) { followSelection = enabled; }
    void scrollTo(const QModelIndex& index, ScrollHint hint = EnsureVisible) override
    {
        if (followSelection)
            QTreeWidget::scrollTo(index, hint);
    }
private:
    bool followSelection = false;
};

#endif
