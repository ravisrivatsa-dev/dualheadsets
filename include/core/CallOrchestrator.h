#pragma once

#include "core/Types.h"

#include <QObject>
#include <QString>
#include <vector>

namespace dualheadsets {

class CallOrchestrator : public QObject {
    Q_OBJECT

public:
    explicit CallOrchestrator(QObject *parent = nullptr);

    State state() const;
    std::vector<DeviceSnapshot> devices() const;

    void start();
    void updateDevices(const std::vector<DeviceSnapshot> &devices);
    void enterCallSelection();
    void selectCallHeadset(const DeviceId &id);
    void cancelSelection();
    void retry();

signals:
    void stateChanged(State state);
    void selectionRequested(const std::vector<DeviceSnapshot> &devices);
    void operationFailed(const QString &errorCode, bool recoverable);
    void devicesChanged(const std::vector<DeviceSnapshot> &devices);

private:
    State state_ = State::Disconnected;
    std::vector<DeviceSnapshot> devices_;
    std::uint64_t transitionSequence_ = 0;
    QString selectedCallHeadset_;

    void setState(State state);
};

} // namespace dualheadsets
