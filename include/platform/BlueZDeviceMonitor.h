#pragma once

#include "core/Types.h"

#include <QObject>
#include <vector>

namespace dualheadsets {

class BlueZDeviceMonitor : public QObject {
    Q_OBJECT

public:
    explicit BlueZDeviceMonitor(QObject *parent = nullptr);

    std::vector<DeviceSnapshot> snapshot() const;
    void start();
    void connectDevice(const DeviceId &id);

signals:
    void devicesChanged(const std::vector<DeviceSnapshot> &devices);
    void operationFailed(const QString &errorCode, const QString &detail);

private:
    std::vector<DeviceSnapshot> devices_;

    void refreshDevices();
};

} // namespace dualheadsets
