#include "core/CallOrchestrator.h"

#include <QSignalSpy>
#include <QtTest>

class CallOrchestratorTest : public QObject {
    Q_OBJECT

private slots:
    void startUsesConnectingState();
    void cancelReturnsToMusic();
};

void CallOrchestratorTest::startUsesConnectingState() {
    dualheadsets::CallOrchestrator orchestrator;
    QSignalSpy spy(&orchestrator, &dualheadsets::CallOrchestrator::stateChanged);

    orchestrator.start();

    QCOMPARE(orchestrator.state(), dualheadsets::State::ConnectingBoth);
    QCOMPARE(spy.count(), 1);
}

void CallOrchestratorTest::cancelReturnsToMusic() {
    dualheadsets::CallOrchestrator orchestrator;
    orchestrator.updateDevices({});
    orchestrator.start();
    orchestrator.enterCallSelection();
    orchestrator.cancelSelection();

    QCOMPARE(orchestrator.state(), dualheadsets::State::A2dpBoth);
}

QTEST_MAIN(CallOrchestratorTest)
#include "CallOrchestratorTest.moc"
