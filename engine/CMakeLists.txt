cmake_minimum_required(VERSION 3.16)
project(doudizhu_engine LANGUAGES CXX)

find_package(Threads REQUIRED)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(DDZ_BUILD_TESTS "Build unit tests" ON)

# ---------- 核心库 ----------
add_library(doudizhu STATIC
    src/card_set.cpp
    src/move.cpp
    src/move_gen.cpp
    src/game_state.cpp
    src/evaluator.cpp
    src/transposition.cpp
    src/move_order.cpp
    src/alpha_beta.cpp
    src/mcts.cpp
    src/sampler.cpp
    src/engine.cpp
)
target_include_directories(doudizhu PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_options(doudizhu PRIVATE
    -O3 -march=native -Wall -Wextra -Wpedantic
    $<$<CONFIG:Debug>:-g -O0>
)
target_link_libraries(doudizhu PUBLIC Threads::Threads)

# ---------- 测试 ----------
if(DDZ_BUILD_TESTS)
    include(FetchContent)
    FetchContent_Declare(
        Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG        v3.5.2
    )
    FetchContent_MakeAvailable(Catch2)

    add_executable(ddz_tests
        tests/test_card_set.cpp
        tests/test_move_gen.cpp
        tests/test_game_state.cpp
        tests/test_evaluator.cpp
        tests/test_alpha_beta.cpp
        tests/test_mcts.cpp
        tests/test_engine.cpp
    )
    target_link_libraries(ddz_tests PRIVATE doudizhu Catch2::Catch2WithMain Threads::Threads)
    target_compile_options(ddz_tests PRIVATE -O2)

    include(CTest)
    include(Catch)
    catch_discover_tests(ddz_tests)
endif()
