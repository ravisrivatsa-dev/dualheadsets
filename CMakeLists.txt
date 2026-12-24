cmake_minimum_required(VERSION 3.16)
project(dualheadsets VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core DBus Widgets Test)

add_executable(dualheadsets
    src/main.cpp
    src/core/CallOrchestrator.cpp
    src/platform/BlueZDeviceMonitor.cpp
    src/platform/PipeWireAudioBackend.cpp
    src/integrations/CallProviderAdapter.cpp
    src/ui/HeadsetChooser.cpp
    include/core/CallOrchestrator.h
    include/platform/BlueZDeviceMonitor.h
    include/platform/PipeWireAudioBackend.h
    include/integrations/CallProviderAdapter.h
    include/ui/HeadsetChooser.h
)

target_include_directories(dualheadsets PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(dualheadsets PRIVATE
    Qt6::Core
    Qt6::DBus
    Qt6::Widgets
)

enable_testing()

add_executable(CallOrchestratorTest
    tests/CallOrchestratorTest.cpp
    src/core/CallOrchestrator.cpp
    include/core/CallOrchestrator.h
)
target_include_directories(CallOrchestratorTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(CallOrchestratorTest PRIVATE Qt6::Core Qt6::Test)
add_test(NAME CallOrchestratorTest COMMAND CallOrchestratorTest)
