#include "integrations/CallProviderAdapter.h"

namespace dualheadsets {

CallProviderAdapter::CallProviderAdapter(QObject *parent)
    : QObject(parent) {}

void CallProviderAdapter::routeCall(const QString &,
                                    const NodeId &,
                                    const NodeId &) {}

void CallProviderAdapter::releaseCallRoute(const QString &) {}

} // namespace dualheadsets
