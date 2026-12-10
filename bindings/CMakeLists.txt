cmake_minimum_required(VERSION 3.16)

# 查找 pybind11（通过 Python 包）
execute_process(
    COMMAND python3 -c "import pybind11; print(pybind11.get_cmake_dir())"
    OUTPUT_VARIABLE pybind11_DIR
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
)

if(pybind11_DIR)
    find_package(pybind11 REQUIRED PATHS ${pybind11_DIR})
    find_package(Threads REQUIRED)
    pybind11_add_module(pyddz pyddz.cpp)
    target_link_libraries(pyddz PRIVATE doudizhu Threads::Threads)
    target_compile_options(pyddz PRIVATE -O3 -march=native)
    message(STATUS "pyddz Python 绑定已配置")
else()
    message(WARNING "pybind11 未找到，跳过 Python 绑定构建。"
                    "请先运行: pip install pybind11")
endif()
