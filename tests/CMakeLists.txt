find_package(Threads REQUIRED)

add_executable(test_scheduler test_scheduler.cpp)
target_link_libraries(test_scheduler PRIVATE scheduler Threads::Threads)
add_test(NAME scheduler_tests COMMAND test_scheduler)
