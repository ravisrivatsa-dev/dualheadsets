#pragma once

#include "core/Types.h"

#include <QObject>
#include <QString>

namespace dualheadsets {

class CallProviderAdapter : public QObject {
    Q_OBJECT

public:
    explicit CallProviderAdapter(QObject *parent = nullptr);

    virtual void routeCall(const QString &callId,
                           const NodeId &playbackNode,
                           const NodeId &captureNode);
    virtual void releaseCallRoute(const QString &callId);

signals:
    void callEvent(const QString &callId, CallEvent event);
};

} // namespace dualheadsets
