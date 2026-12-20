cmake_minimum_required(VERSION 3.20)
project(DeadlockStudio VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Threads REQUIRED)
find_package(Qt6 6.2 REQUIRED COMPONENTS Core Widgets Charts)

add_library(graph_core
    member1_graph_detection/src/graph_model.cpp
    member1_graph_detection/src/graph_validator.cpp
    member1_graph_detection/src/deadlock_detector.cpp
    member1_graph_detection/src/scenario_library.cpp
    member1_graph_detection/src/graph_json.cpp
    member1_graph_detection/src/incident_recorder.cpp
)
target_include_directories(graph_core PUBLIC member1_graph_detection/include shared/include)
target_link_libraries(graph_core PUBLIC Qt6::Core)
target_compile_options(graph_core PRIVATE -Wall -Wextra -Wpedantic)

add_executable(graph_engine_worker member1_graph_detection/processes/graph_engine_worker.cpp)
target_link_libraries(graph_engine_worker PRIVATE graph_posix graph_core Qt6::Core Threads::Threads)
target_compile_options(graph_engine_worker PRIVATE -Wall -Wextra -Wpedantic)

add_library(graph_posix
    member1_graph_detection/src/posix_runtime.cpp
    member1_graph_detection/src/graph_worker_client.cpp
    member1_graph_detection/src/graph_service_client.cpp
    member1_graph_detection/src/fifo_manager.cpp
    member1_graph_detection/src/signal_bridge.cpp
    member1_graph_detection/include/signal_bridge.h
)
target_include_directories(graph_posix PUBLIC member1_graph_detection/include shared/include)
target_link_libraries(graph_posix PUBLIC graph_core Threads::Threads Qt6::Core)
target_compile_options(graph_posix PRIVATE -Wall -Wextra -Wpedantic)

add_library(graph_module STATIC
    member1_graph_detection/gui/graph_panel.cpp
    member1_graph_detection/include/graph_panel.h
    member1_graph_detection/gui/graph_canvas.cpp
    member1_graph_detection/include/graph_canvas.h
)
target_include_directories(graph_module PUBLIC member1_graph_detection/include shared/include)
target_link_libraries(graph_module PUBLIC graph_core graph_posix Qt6::Widgets)
target_compile_options(graph_module PRIVATE -Wall -Wextra -Wpedantic)

add_library(banker_core
    member2_bankers/src/banker_engine.cpp
    member2_bankers/src/banker_benchmark.cpp
)
target_include_directories(banker_core PUBLIC member2_bankers/include shared/include)
target_compile_options(banker_core PRIVATE -Wall -Wextra -Wpedantic)

add_library(banker_runtime
    member2_bankers/src/banker_json.cpp
    member2_bankers/src/banker_history.cpp
    member2_bankers/src/banker_worker_client.cpp
)
target_include_directories(banker_runtime PUBLIC member2_bankers/include shared/include)
target_link_libraries(banker_runtime PUBLIC banker_core Qt6::Core Threads::Threads)
target_compile_options(banker_runtime PRIVATE -Wall -Wextra -Wpedantic)

add_executable(banker_engine_worker member2_bankers/processes/banker_engine_worker.cpp)
target_include_directories(banker_engine_worker PRIVATE member2_bankers/include shared/include)
target_link_libraries(banker_engine_worker PRIVATE banker_runtime Qt6::Core Threads::Threads)
target_compile_options(banker_engine_worker PRIVATE -Wall -Wextra -Wpedantic)

add_library(banker_module STATIC
    member2_bankers/gui/banker_panel.cpp
    member2_bankers/include/banker_panel.h
)
target_include_directories(banker_module PUBLIC member2_bankers/include shared/include)
target_link_libraries(banker_module PUBLIC banker_runtime Qt6::Widgets Qt6::Charts)
target_compile_options(banker_module PRIVATE -Wall -Wextra -Wpedantic)

add_executable(banker_benchmark member2_bankers/tests/banker_benchmark_main.cpp)
target_link_libraries(banker_benchmark PRIVATE banker_core)
target_compile_options(banker_benchmark PRIVATE -Wall -Wextra -Wpedantic)

add_executable(banker_engine_tests member2_bankers/tests/banker_engine_tests.cpp)
target_link_libraries(banker_engine_tests PRIVATE banker_core)
target_compile_options(banker_engine_tests PRIVATE -Wall -Wextra -Wpedantic -UNDEBUG)


add_library(recovery_core
    member3_recovery/src/recovery_validator.cpp
    member3_recovery/src/victim_selector.cpp
    member3_recovery/src/resource_releaser.cpp
    member3_recovery/src/recovery_engine.cpp
    member3_recovery/src/recovery_benchmark.cpp
)
target_include_directories(recovery_core PUBLIC member3_recovery/include member2_bankers/include shared/include)
target_link_libraries(recovery_core PUBLIC banker_core Threads::Threads)
target_compile_options(recovery_core PRIVATE -Wall -Wextra -Wpedantic)

add_library(recovery_runtime
    member3_recovery/src/recovery_json.cpp
    member3_recovery/src/recovery_worker_client.cpp
)
target_include_directories(recovery_runtime PUBLIC member3_recovery/include member2_bankers/include shared/include)
target_link_libraries(recovery_runtime PUBLIC recovery_core banker_runtime Qt6::Core Threads::Threads)
target_compile_options(recovery_runtime PRIVATE -Wall -Wextra -Wpedantic)

add_executable(recovery_engine_worker member3_recovery/processes/recovery_engine_worker.cpp)
target_include_directories(recovery_engine_worker PRIVATE member3_recovery/include member2_bankers/include shared/include)
target_link_libraries(recovery_engine_worker PRIVATE recovery_runtime Qt6::Core Threads::Threads)
target_compile_options(recovery_engine_worker PRIVATE -Wall -Wextra -Wpedantic)

add_executable(recovery_engine_tests member3_recovery/tests/recovery_engine_tests.cpp)
target_link_libraries(recovery_engine_tests PRIVATE recovery_core)
target_compile_options(recovery_engine_tests PRIVATE -Wall -Wextra -Wpedantic -UNDEBUG)

add_library(recovery_module STATIC
    member3_recovery/gui/recovery_panel.cpp
    member3_recovery/include/recovery_panel.h
)
target_include_directories(recovery_module PUBLIC member3_recovery/include member2_bankers/include shared/include)
target_link_libraries(recovery_module PUBLIC recovery_runtime Qt6::Widgets Qt6::Charts)
target_compile_options(recovery_module PRIVATE -Wall -Wextra -Wpedantic)

add_executable(recovery_benchmark member3_recovery/tests/recovery_benchmark_main.cpp)
target_link_libraries(recovery_benchmark PRIVATE recovery_core)
target_compile_options(recovery_benchmark PRIVATE -Wall -Wextra -Wpedantic)

add_custom_target(member3_recovery DEPENDS recovery_module recovery_engine_worker recovery_engine_tests recovery_benchmark)

add_executable(graph_service_tests member1_graph_detection/tests/graph_service_tests.cpp)
target_link_libraries(graph_service_tests PRIVATE graph_posix graph_core Qt6::Core Threads::Threads)
target_compile_options(graph_service_tests PRIVATE -Wall -Wextra -Wpedantic)

# Group feature: Incident Replay & Smart Recovery Simulator
add_library(incident_core
    incident_simulator/src/incident_simulation.cpp
    incident_simulator/src/incident_process_group.cpp
    incident_simulator/src/worker_group_experiment.cpp
)
target_include_directories(incident_core PUBLIC incident_simulator/include)
target_link_libraries(incident_core PUBLIC graph_core banker_core recovery_core)
target_compile_options(incident_core PRIVATE -Wall -Wextra -Wpedantic)

add_executable(incident_worker incident_simulator/processes/incident_worker.cpp)
target_compile_options(incident_worker PRIVATE -Wall -Wextra -Wpedantic)

add_library(incident_module STATIC
    incident_simulator/gui/incident_simulator_panel.cpp
    incident_simulator/include/incident_simulator_panel.h
)
target_include_directories(incident_module PUBLIC incident_simulator/include shared/include)
target_link_libraries(incident_module PUBLIC incident_core graph_module banker_runtime Qt6::Widgets Qt6::Charts)
target_compile_options(incident_module PRIVATE -Wall -Wextra -Wpedantic)
add_dependencies(incident_module incident_worker)

add_executable(incident_simulation_tests incident_simulator/tests/incident_simulation_tests.cpp)
target_link_libraries(incident_simulation_tests PRIVATE incident_core)
target_compile_options(incident_simulation_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(worker_group_tests incident_simulator/tests/worker_group_tests.cpp)
target_link_libraries(worker_group_tests PRIVATE incident_core)
target_compile_options(worker_group_tests PRIVATE -Wall -Wextra -Wpedantic)

add_executable(deadlock_studio
    app/main.cpp
    app/main_window.cpp
    app/main_window.h
    member1_graph_detection/gui/performance_panel.cpp
    member1_graph_detection/include/performance_panel.h
)
target_include_directories(deadlock_studio PRIVATE member1_graph_detection/include member2_bankers/include shared/include)
target_link_libraries(deadlock_studio PRIVATE incident_module graph_module graph_core graph_posix banker_module banker_core banker_runtime recovery_module recovery_runtime recovery_core Qt6::Widgets Qt6::Charts)
target_compile_definitions(deadlock_studio PRIVATE DEADLOCK_STUDIO_HAS_QT_CHARTS=1)
target_compile_options(deadlock_studio PRIVATE -Wall -Wextra -Wpedantic)

add_executable(graph_core_tests member1_graph_detection/tests/graph_core_tests.cpp)
target_link_libraries(graph_core_tests PRIVATE graph_core)
target_compile_options(graph_core_tests PRIVATE -Wall -Wextra -Wpedantic -UNDEBUG)

enable_testing()
add_test(NAME graph_core_tests COMMAND graph_core_tests)
add_test(NAME banker_engine_tests COMMAND banker_engine_tests)
add_test(NAME banker_benchmark COMMAND banker_benchmark)
add_test(NAME recovery_engine_tests COMMAND recovery_engine_tests)
add_test(NAME graph_service_tests COMMAND graph_service_tests $<TARGET_FILE:graph_engine_worker>)
add_test(NAME recovery_benchmark COMMAND recovery_benchmark)
add_test(NAME incident_simulation_tests COMMAND incident_simulation_tests)
add_test(NAME worker_group_tests COMMAND worker_group_tests $<TARGET_FILE:incident_worker>)

add_custom_target(member1_graph_detection DEPENDS graph_module graph_engine_worker graph_core_tests)
add_custom_target(member2_bankers DEPENDS banker_module banker_engine_worker banker_engine_tests banker_benchmark)

install(TARGETS deadlock_studio graph_engine_worker banker_engine_worker recovery_engine_worker incident_worker RUNTIME DESTINATION bin)
