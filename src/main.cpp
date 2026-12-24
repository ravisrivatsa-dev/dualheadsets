#include "core/CallOrchestrator.h"
#include "platform/BlueZDeviceMonitor.h"
#include "platform/PipeWireAudioBackend.h"
#include "ui/HeadsetChooser.h"

#include <QApplication>

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setApplicationName("dualheadsets");
    app.setOrganizationName("dualheadsets");

    dualheadsets::BlueZDeviceMonitor monitor;
    dualheadsets::PipeWireAudioBackend audio;
    dualheadsets::CallOrchestrator orchestrator;

    QObject::connect(&monitor, &dualheadsets::BlueZDeviceMonitor::devicesChanged,
                     &orchestrator, [&orchestrator](const std::vector<dualheadsets::DeviceSnapshot> &devices) {
                         orchestrator.updateDevices(devices);
                     });

    QObject::connect(&orchestrator, &dualheadsets::CallOrchestrator::selectionRequested,
                     [](const std::vector<dualheadsets::DeviceSnapshot> &devices) {
                         auto *chooser = new dualheadsets::HeadsetChooser(devices);
                         chooser->setAttribute(Qt::WA_DeleteOnClose);
                         chooser->show();
                     });

    orchestrator.start();
    monitor.start();
    return app.exec();
}
