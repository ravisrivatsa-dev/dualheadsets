#include "ui/HeadsetChooser.h"

#include <QVBoxLayout>

namespace dualheadsets {

HeadsetChooser::HeadsetChooser(const std::vector<DeviceSnapshot> &devices,
                               QWidget *parent)
    : QDialog(parent) {
    setWindowTitle("Choose headset for calls");
    auto *layout = new QVBoxLayout(this);
    layout->addWidget(new QLabel("Which headset should handle the call?", this));

    list_ = new QListWidget(this);
    for (const auto &device : devices) {
        if (!device.aclConnected) {
            continue;
        }
        auto *item = new QListWidgetItem(
            QString::fromStdString(device.displayName));
        item->setData(Qt::UserRole,
                      QString::fromStdString(device.id));
        list_->addItem(item);
    }
    layout->addWidget(list_);

    buttons_ = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    layout->addWidget(buttons_);

    connect(buttons_, &QDialogButtonBox::accepted, this, [this]() {
        auto *item = list_->currentItem();
        if (item) {
            emit headsetSelected(item->data(Qt::UserRole).toString());
            accept();
        }
    });
    connect(buttons_, &QDialogButtonBox::rejected, this, [this]() {
        emit selectionCancelled();
        reject();
    });
}

} // namespace dualheadsets
