#pragma once

#include "core/Types.h"

#include <QObject>
#include <QString>
#include <vector>

namespace dualheadsets {

class PipeWireAudioBackend : public QObject {
    Q_OBJECT

public:
    explicit PipeWireAudioBackend(QObject *parent = nullptr);
    ~PipeWireAudioBackend() override;

    void createA2dpFanout(const std::vector<NodeId> &sinkNames);
    void destroyA2dpFanout();
    void routeCall(const DeviceId &deviceId,
                   const NodeId &playbackNode,
                   const NodeId &captureNode);
    bool fanoutIsLive() const;

signals:
    void operationCompleted(quint64 transitionId, bool success, const QString &detail);

private:
    quint32 fanoutModuleId_ = 0;
};

} // namespace dualheadsets
