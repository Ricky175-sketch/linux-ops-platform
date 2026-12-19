find_package(GTest REQUIRED)

add_executable(lops_agent_tests
    ConfigTest.cpp
    CpuCollectorTest.cpp
    DiskCollectorTest.cpp
    EventLoopTest.cpp
    LoadCollectorTest.cpp
    MemoryCollectorTest.cpp
    NetworkCollectorTest.cpp
    ProcessCollectorTest.cpp
    ProcReaderTest.cpp
    ThreadPoolTest.cpp
)
target_link_libraries(lops_agent_tests PRIVATE lops_agent_core GTest::gtest_main)
target_compile_definitions(lops_agent_tests PRIVATE LOPS_FIXTURES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")

include(GoogleTest)
gtest_discover_tests(lops_agent_tests)
