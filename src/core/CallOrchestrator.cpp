#include "core/CallOrchestrator.h"

namespace dualheadsets {

CallOrchestrator::CallOrchestrator(QObject *parent)
    : QObject(parent) {}

State CallOrchestrator::state() const {
    return state_;
}

std::vector<DeviceSnapshot> CallOrchestrator::devices() const {
    return devices_;
}

void CallOrchestrator::start() {
    setState(State::ConnectingBoth);
}

void CallOrchestrator::enterCallSelection() {
    setState(State::CallSelection);
    emit selectionRequested(devices_);
}

void CallOrchestrator::updateDevices(const std::vector<DeviceSnapshot> &devices) {
    devices_ = devices;
    emit devicesChanged(devices_);
}

void CallOrchestrator::selectCallHeadset(const DeviceId &id) {
    selectedCallHeadset_ = QString::fromStdString(id);
    setState(State::HfpSwitching);
}

void CallOrchestrator::cancelSelection() {
    if (state_ == State::CallSelection) {
        setState(State::A2dpBoth);
    }
}

void CallOrchestrator::retry() {
    setState(State::ConnectingBoth);
}

void CallOrchestrator::setState(State state) {
    state_ = state;
    ++transitionSequence_;
    emit stateChanged(state_);
}

} // namespace dualheadsets
