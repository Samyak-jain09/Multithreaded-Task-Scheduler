cmake_minimum_required(VERSION 3.12)
project(task_scheduler CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

find_package(Threads REQUIRED)

# Source files
set(SOURCES
    src/TaskGraph.cpp
    src/WorkerPool.cpp
    src/Scheduler.cpp
)

# Header files for IDE visualization
set(HEADERS
    include/scheduler/Types.hpp
    include/scheduler/Task.hpp
    include/scheduler/TaskGraph.hpp
    include/scheduler/PriorityQueue.hpp
    include/scheduler/WorkerPool.hpp
    include/scheduler/Scheduler.hpp
    include/scheduler/Statistics.hpp
)

# Library target
add_library(scheduler STATIC ${SOURCES} ${HEADERS})

target_include_directories(scheduler PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

target_link_libraries(scheduler PRIVATE Threads::Threads)

# Add testing and benchmarking directories
enable_testing()
add_subdirectory(tests)
add_subdirectory(benchmarks)
