#pragma once

#include "core/Types.h"

#include <QDialog>
#include <QDialogButtonBox>
#include <QLabel>
#include <QListWidget>
#include <vector>

namespace dualheadsets {

class HeadsetChooser : public QDialog {
    Q_OBJECT

public:
    explicit HeadsetChooser(const std::vector<DeviceSnapshot> &devices,
                            QWidget *parent = nullptr);

signals:
    void headsetSelected(const QString &deviceId);
    void selectionCancelled();

private:
    QListWidget *list_ = nullptr;
    QDialogButtonBox *buttons_ = nullptr;
};

} // namespace dualheadsets
