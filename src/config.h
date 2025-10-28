#pragma once
#include <string>

namespace config {
    // 数据库连接配置
    const std::string DB_HOST = "127.0.0.1";     // 数据库主机地址
    const std::string DB_USER = "root";          // 用户名
    const std::string DB_PASS = "Mysqlmm123@"; // ⚠️ 修改为真实 MySQL 密码
    const std::string DB_NAME = "mini_oj";       // 数据库名
}

//g++ -std=c++11 -O0 -s src/api_server.cpp -o bin/api_server -L/usr/lib64/mysql -lmysqlclient -lpthread -lssl -lcrypto
//g++ -std=c++11 -O0 -s src/judge_worker.cpp -o bin/judge_worker -L/usr/lib64/mysql -lmysqlclient -lpthreadcd