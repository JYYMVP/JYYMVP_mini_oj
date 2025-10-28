cmake_minimum_required(VERSION 3.10)
project(MiniOJ_Server)

# 设置 C++ 标准
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 设置编译选项（优化内存使用）
# 强制无调试信息编译以减少内存占用
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -pipe -g0 -O2")
set(CMAKE_CXX_FLAGS_RELEASE "-O2 -DNDEBUG -g0")
set(CMAKE_CXX_FLAGS_DEBUG "-g0")

# 查找依赖库
find_package(CURL REQUIRED)
find_package(OpenSSL REQUIRED)
find_library(MYSQL_LIB mysqlclient PATHS /usr/lib64/mysql /usr/lib/mysql REQUIRED)

# 包含目录
include_directories(
    ${CMAKE_SOURCE_DIR}/src
    ${CURL_INCLUDE_DIRS}
    ${OPENSSL_INCLUDE_DIR}
    /usr/include/mysql
)

# 创建 api_server 可执行文件（单文件版本）
add_executable(api_server
    src/api_server.cpp
)

# 链接库 - api_server
target_link_libraries(api_server
    ${CURL_LIBRARIES}
    ${OPENSSL_LIBRARIES}
    ${MYSQL_LIB}
    pthread
)

# 创建 judge_worker 可执行文件
add_executable(judge_worker
    src/judge_worker.cpp
)

# 链接库 - judge_worker
target_link_libraries(judge_worker
    ${MYSQL_LIB}
    pthread
)

# 设置输出目录
set_target_properties(api_server judge_worker PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/bin"
)

# 打印配置信息
message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")
message(STATUS "C++ flags: ${CMAKE_CXX_FLAGS}")
message(STATUS "MySQL library: ${MYSQL_LIB}")
message(STATUS "CURL libraries: ${CURL_LIBRARIES}")
message(STATUS "OpenSSL libraries: ${OPENSSL_LIBRARIES}")
