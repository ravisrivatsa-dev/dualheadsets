#include "platform/PipeWireAudioBackend.h"

#include <QProcess>
#include <QStringList>

namespace dualheadsets {

PipeWireAudioBackend::PipeWireAudioBackend(QObject *parent)
    : QObject(parent) {}

PipeWireAudioBackend::~PipeWireAudioBackend() {
    destroyA2dpFanout();
}

void PipeWireAudioBackend::createA2dpFanout(const std::vector<NodeId> &sinkNames) {
    if (sinkNames.size() != 2) {
        emit operationCompleted(0, false, "Exactly two A2DP sinks are required");
        return;
    }

    QStringList arguments;
    arguments << "load-module"
              << "module-combine-sink"
              << "sink_name=dualheadsets"
              << "slaves=" + QString::fromStdString(sinkNames[0] + "," + sinkNames[1]);

    QProcess process;
    process.start("pactl", arguments);
    process.waitForFinished();
    if (process.exitCode() != 0) {
        emit operationCompleted(0, false, process.readAllStandardError().trimmed());
        return;
    }

    fanoutModuleId_ = process.readAllStandardOutput().trimmed().toUInt();
    emit operationCompleted(0, true, "A2DP fan-out loaded");
}

void PipeWireAudioBackend::destroyA2dpFanout() {
    if (fanoutModuleId_ == 0) {
        return;
    }
    QProcess::execute("pactl",
                      {"unload-module", QString::number(fanoutModuleId_)});
    fanoutModuleId_ = 0;
}

void PipeWireAudioBackend::routeCall(const DeviceId &,
                                     const NodeId &playbackNode,
                                     const NodeId &captureNode) {
    if (playbackNode.empty() || captureNode.empty()) {
        emit operationCompleted(0, false, "HFP playback and capture nodes are required");
        return;
    }
    emit operationCompleted(
        0, false,
        "Call route not confirmed: no provider-specific routing implementation is configured");
}

bool PipeWireAudioBackend::fanoutIsLive() const {
    if (fanoutModuleId_ == 0) {
        return false;
    }
    QProcess process;
    process.start("pactl", {"list", "short", "modules"});
    process.waitForFinished();
    return process.readAllStandardOutput().contains(
        QByteArray::number(fanoutModuleId_));
}

} // namespace dualheadsets
