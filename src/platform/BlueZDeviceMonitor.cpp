#include "platform/BlueZDeviceMonitor.h"

#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusObjectPath>
#include <QDBusReply>
#include <QMap>
#include <QVariant>

namespace dualheadsets {

BlueZDeviceMonitor::BlueZDeviceMonitor(QObject *parent)
    : QObject(parent) {}

std::vector<DeviceSnapshot> BlueZDeviceMonitor::snapshot() const {
    return devices_;
}

void BlueZDeviceMonitor::start() {
    refreshDevices();
    QDBusConnection::systemBus().connect(
        "org.bluez", QString(), "org.freedesktop.DBus.Properties",
        "PropertiesChanged", this,
        SLOT(refreshDevices()));
}

void BlueZDeviceMonitor::connectDevice(const DeviceId &id) {
    QDBusInterface device("org.bluez",
                          QString::fromStdString(id),
                          "org.bluez.Device1",
                          QDBusConnection::systemBus());
    if (!device.isValid()) {
        emit operationFailed("DEVICE_UNAVAILABLE", "BlueZ Device1 is unavailable");
        return;
    }
    QDBusReply<void> reply = device.call("Connect");
    if (!reply.isValid()) {
        emit operationFailed("CONNECT_FAILED", reply.error().message());
    }
    refreshDevices();
}

void BlueZDeviceMonitor::refreshDevices() {
    devices_.clear();

    QDBusInterface manager("org.bluez", "/", "org.freedesktop.DBus.ObjectManager",
                           QDBusConnection::systemBus());
    QDBusReply<QMap<QDBusObjectPath, QMap<QString, QVariantMap>>> reply =
        manager.call("GetManagedObjects");
    if (!reply.isValid()) {
        emit operationFailed("BLUEZ_UNAVAILABLE", reply.error().message());
        return;
    }

    const auto objects = reply.value();
    for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
        const auto deviceIt = it->constFind("org.bluez.Device1");
        if (deviceIt == it->cend()) {
            continue;
        }
        const QVariantMap properties = deviceIt.value();
        DeviceSnapshot device;
        device.id = it.key().path().toStdString();
        device.displayName = properties.value("Alias").toString().toStdString();
        device.address = properties.value("Address").toString().toStdString();
        device.paired = properties.value("Paired").toBool();
        device.aclConnected = properties.value("Connected").toBool();
        device.servicesResolved = properties.value("ServicesResolved").toBool();
        if (device.paired) {
            devices_.push_back(device);
        }
    }
    emit devicesChanged(devices_);
}

} // namespace dualheadsets
