#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <chrono>
#include <cstdlib>
#include <vector>
#include <dirent.h>
#include <algorithm>
#include <mysql/mysql.h>
#include "config.h"

using namespace std;
using namespace std::chrono;

// 全局数据库连接
MYSQL *conn = nullptr;

// ===============================
// 连接 MySQL
// ===============================
void connect_mysql() {
    conn = mysql_init(nullptr);
    if (!conn) {
        cerr << "[ERROR] mysql_init failed!" << endl;
        exit(1);
    }

    if (!mysql_real_connect(conn,
                            config::DB_HOST.c_str(),
                            config::DB_USER.c_str(),
                            config::DB_PASS.c_str(),
                            config::DB_NAME.c_str(),
                            3306, nullptr, 0)) {
        cerr << "[ERROR] MySQL connect failed: " << mysql_error(conn) << endl;
        exit(1);
    }

    mysql_set_character_set(conn, "utf8mb4");
    cout << "[OK] Connected to MySQL." << endl;
}

// ===============================
// 获取 submission 信息
// ===============================
bool get_submission(int submission_id, string &language, string &code, int &user_id, int &problem_id) {
    string query = "SELECT language, code, user_id, problem_id FROM submissions WHERE id=" + to_string(submission_id);
    if (mysql_query(conn, query.c_str())) {
        cerr << "[ERROR] Query submission failed: " << mysql_error(conn) << endl;
        return false;
    }

    MYSQL_RES *res = mysql_store_result(conn);
    MYSQL_ROW row = mysql_fetch_row(res);
    if (!row) {
        mysql_free_result(res);
        return false;
    }

    // 检查每一列是否为空指针
    if (!row[0] || !row[1] || !row[2] || !row[3]) {
        mysql_free_result(res);
        return false;
    }

    language = row[0];
    code = row[1];
    user_id = stoi(row[2]);
    problem_id = stoi(row[3]);
    mysql_free_result(res);
    return true;
}

// ===============================
// 编译用户代码
// ===============================
bool compile_code(const string &code, const string &language, string &compile_log) {
    string src_path = string("/tmp/Main") + (language == "C" ? ".c" : ".cpp");
    string exe_path = "/tmp/Main_exec";

    // 保存源码
    ofstream ofs(src_path);
    ofs << code;
    ofs.close();

    // 编译命令
    string compile_cmd = (language == "C")
                             ? "gcc " + src_path + " -O2 -o " + exe_path + " 2>/tmp/compile_error.txt"
                             : "g++ " + src_path + " -std=c++17 -O2 -o " + exe_path + " 2>/tmp/compile_error.txt";

    int ret = system(compile_cmd.c_str());
    if (ret != 0) {
        ifstream log("/tmp/compile_error.txt");
        stringstream buf;
        buf << log.rdbuf();
        compile_log = buf.str();
        return false;
    }
    return true;
}

// ===============================
// 运行并比较单个测试点
// ===============================
string judge_single_case(const string &exe_path, const string &in_file, const string &out_file,
                         int &time_used_ms, string &runtime_log) {
    string output_path = "/tmp/output_tmp.txt";

    auto start = high_resolution_clock::now();
    string cmd = "timeout 5 " + exe_path + " < " + in_file + " > " + output_path + " 2>/tmp/runtime_error.txt";
    int ret = system(cmd.c_str());
    auto end = high_resolution_clock::now();

    time_used_ms = duration_cast<milliseconds>(end - start).count();

    if (ret != 0) {
        ifstream log("/tmp/runtime_error.txt");
        stringstream buf;
        buf << log.rdbuf();
        runtime_log = buf.str();
        if (ret == 124) return "TLE"; // timeout 返回 124
        return "RE";
    }

    // 读取输出
    ifstream ufs(output_path);
    stringstream ubuf;
    ubuf << ufs.rdbuf();
    string user_output = ubuf.str();

    ifstream efs(out_file);
    // 检查期望输出文件是否存在
    if (!efs.is_open()) {
        runtime_log = "Expected output file not found: " + out_file;
        cerr << "[WARN] " << runtime_log << endl;
        return "SE"; // System Error
    }
    
    stringstream ebuf;
    ebuf << efs.rdbuf();
    string expected_output = ebuf.str();

    // 去除末尾空白字符后比较
    auto trim = [](string &str) {
        str.erase(str.find_last_not_of(" \n\r\t") + 1);
    };

    trim(user_output);
    trim(expected_output);

    if (user_output == expected_output)
        return "AC";
    else
        return "WA";
}

// ===============================
// 获取目录下所有 .in 文件
// ===============================
vector<string> get_input_files(const string &dir_path) {
    vector<string> files;
    DIR *dir = opendir(dir_path.c_str());
    if (!dir) {
        cerr << "[ERROR] Cannot open directory: " << dir_path << endl;
        return files;
    }

    struct dirent *entry;
    while ((entry = readdir(dir)) != nullptr) {
        string filename = entry->d_name;
        // 确保文件名不为空
        if (!filename.empty() && filename.length() > 3 && filename.substr(filename.length() - 3) == ".in") {
            files.push_back(dir_path + "/" + filename);
        }
    }
    closedir(dir);
    
    sort(files.begin(), files.end());
    return files;
}

// ===============================
// 更新结果到数据库
// ===============================
void update_result(int submission_id, int user_id, int problem_id,
                   const string &final_result, string compile_log,
                   string runtime_log, string details,
                   int total_time, int memory_used) {
    auto escape = [&](const string &input) {
        string out;
        out.resize(input.size() * 2 + 1);
        unsigned long len = mysql_real_escape_string(conn, &out[0], input.c_str(), input.size());
        out.resize(len);
        return out;
    };

    // 输出截断保护
    if (compile_log.size() > 20000) compile_log = compile_log.substr(0, 20000) + "...(truncated)";
    if (runtime_log.size() > 20000) runtime_log = runtime_log.substr(0, 20000) + "...(truncated)";
    if (details.size() > 50000) details = details.substr(0, 50000) + "...(truncated)";

    string esc_compile = escape(compile_log);
    string esc_runtime = escape(runtime_log);
    string esc_details = escape(details);

    stringstream ss;
    ss << "UPDATE submissions SET status='done', result='" << final_result
       << "', time_used=" << total_time
       << ", memory_used=" << memory_used
       << ", compiler_output='" << esc_compile
       << "' WHERE id=" << submission_id;
    mysql_query(conn, ss.str().c_str());

    string query = "REPLACE INTO results(submission_id, details) VALUES(" +
                   to_string(submission_id) + ",'" + esc_details + "')";
    mysql_query(conn, query.c_str());

    // 只更新提交次数，accepted_count由数据库触发器自动处理
    mysql_query(conn, ("UPDATE users SET submission_count=submission_count+1 WHERE id=" + to_string(user_id)).c_str());
}

// ===============================
// 主函数
// ===============================
int main(int argc, char *argv[]) {
    if (argc != 4) {
        cerr << "Usage: judge_worker <submission_id> <problem_id> <language>" << endl;
        return 1;
    }

    connect_mysql();

    // 参数验证和转换（带异常处理）
    int submission_id, problem_id;
    string language = argv[3];

    try {
        submission_id = stoi(argv[1]);
        problem_id = stoi(argv[2]);

        if (submission_id <= 0 || problem_id <= 0) {
            cerr << "[ERROR] Invalid submission_id or problem_id: must be positive integers" << endl;
            mysql_close(conn);
            return 1;
        }
    } catch (const invalid_argument& e) {
        cerr << "[ERROR] Invalid argument: non-numeric value provided for submission_id or problem_id" << endl;
        mysql_close(conn);
        return 1;
    } catch (const out_of_range& e) {
        cerr << "[ERROR] Argument out of range for submission_id or problem_id" << endl;
        mysql_close(conn);
        return 1;
    }

    // 验证语言参数
    if (language != "C" && language != "C++") {
        cerr << "[ERROR] Unsupported language: " << language << ". Supported: C, C++" << endl;
        mysql_close(conn);
        return 1;
    }

    string code, compile_log, runtime_log;
    int user_id = 0;

    if (!get_submission(submission_id, language, code, user_id, problem_id)) {
        cerr << "[ERROR] Cannot fetch submission #" << submission_id 
             << " from database" << endl;
        // 即使获取submission失败，也要更新数据库状态
        update_result(submission_id, 0, problem_id, "SE", "", "", "Failed to retrieve submission data", 0, 0);
        mysql_close(conn);
        return 1;
    }

    // 验证获取到的数据
    if (code.empty()) {
        cerr << "[ERROR] Empty code for submission #" << submission_id << endl;
        update_result(submission_id, user_id, problem_id, "SE", "", "", "Empty code submission", 0, 0);
        mysql_close(conn);
        return 1;
    }

    // 更新状态为 running
    cout << "[STEP] Updating submission status to 'running'..." << endl;
    string update_status = "UPDATE submissions SET status='running' WHERE id=" + to_string(submission_id);
    mysql_query(conn, update_status.c_str());

    cout << "[INFO] Start judging submission #" << submission_id << " ..." << endl;

    // 1️⃣ 编译代码
    cout << "[STEP] Compiling code..." << endl;
    if (!compile_code(code, language, compile_log)) {
        update_result(submission_id, user_id, problem_id, "CE", compile_log, "", "Compilation Error", 0, 0);
        cerr << "[FAIL] Compilation Error" << endl;
        mysql_close(conn);
        return 0;
    }

    string exe_path = "/tmp/Main_exec";

    // 2️⃣ 遍历所有测试点
    string base_dir = "/home/Jyy666/mini_oj/data/" + to_string(problem_id);
    vector<string> input_files = get_input_files(base_dir);

    int total_cases = input_files.size();
    if (total_cases == 0) {
        cerr << "[ERROR] No test cases found in " << base_dir << endl;
        update_result(submission_id, user_id, problem_id, "SE", "", "", "No test cases", 0, 0);
        mysql_close(conn);
        return 1;
    }

    cout << "[STEP] Running " << total_cases << " test cases..." << endl;

    int passed = 0;
    int total_time = 0;
    string all_details;

    for (auto &in_file : input_files) {
        // 提取测试用例名（去掉路径和扩展名）
        string case_name = in_file;
        size_t last_slash = case_name.find_last_of('/');
        if (last_slash != string::npos) {
            case_name = case_name.substr(last_slash + 1);
        }
        size_t dot_pos = case_name.find_last_of('.');
        if (dot_pos != string::npos) {
            case_name = case_name.substr(0, dot_pos);
        }

        string out_file = base_dir + "/" + case_name + ".out";

        int time_used = 0;
        string case_runtime_log;
        string result = judge_single_case(exe_path, in_file, out_file, time_used, case_runtime_log);
        total_time += time_used;

        all_details += "Test " + case_name + ": " + result + " (" + to_string(time_used) + "ms)\n";

        string query = "INSERT INTO submission_testcases(submission_id, testcase_name, result, time_used) VALUES(" +
                       to_string(submission_id) + ",'" + case_name + "','" + result + "'," + to_string(time_used) + ")";
        mysql_query(conn, query.c_str());

        if (result == "AC")
            passed++;
    }

    string final_result = (passed == total_cases) ? "AC" : "WA";
    cout << "[DONE] Submission #" << submission_id << " => " << final_result
         << " (" << passed << "/" << total_cases << " passed)" << endl;

    cout << "[STEP] Updating DB with final result..." << endl;
    update_result(submission_id, user_id, problem_id, final_result, compile_log, runtime_log, all_details, total_time, 0);

    mysql_close(conn);
    cout << "[OK] Judging completed successfully." << endl;
    return 0;
}