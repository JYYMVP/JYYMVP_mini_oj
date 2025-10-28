// src/api_server.cpp
// Mini OJ API Server (Full version with Codeforces integration and external job queue)
//
// Notes:
//  - Requires: libmysqlclient, libssl, libcrypto, cpp-httplib, nlohmann::json
//  - Compile example:
//    g++ -std=c++17 -O2 src/api_server.cpp -o bin/api_server \
//      -L/usr/lib64/mysql -lmysqlclient -lssl -lcrypto -lpthread -lcurl

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <ctime>
#include <iomanip>
#include <memory>
#include <thread>
#include <curl/curl.h>
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <openssl/hmac.h>
#include <openssl/bio.h>
#include <openssl/buffer.h>
#include <mysql/mysql.h>
#include "httplib.h"
#include "json.hpp"
#include "config.h"

using namespace std;
using json = nlohmann::json;

// ---------------- CONFIG ----------------
static const string JWT_SECRET = "ChangeThis_To_A_Strong_Random_Value_ReplaceImmediately";
static const int JWT_EXPIRE_SECONDS = 60 * 60 * 24 * 7; // 7 days
static const int PBKDF2_ITER = 100000;
static const int SALT_LEN = 16;
static const int DERIVED_KEY_LEN = 32;

// Judge node secret (simple authentication for poll/report) — 请在部署时改为安全值或存入配置
static const string JUDGE_NODE_SECRET = "ReplaceThisWithStrongJudgeSecret";

// ---------------- util: base64url ----------------
string base64_encode_bin(const unsigned char* data, size_t len) {
    BIO *bio, *b64;
    BUF_MEM *bufferPtr;
    b64 = BIO_new(BIO_f_base64());
    BIO_set_flags(b64, BIO_FLAGS_BASE64_NO_NL);
    bio = BIO_new(BIO_s_mem());
    bio = BIO_push(b64, bio);
    BIO_write(bio, data, len);
    BIO_flush(bio);
    BIO_get_mem_ptr(bio, &bufferPtr);
    string s(bufferPtr->data, bufferPtr->length);
    BIO_free_all(bio);
    return s;
}
string base64url_encode_bin(const unsigned char* data, size_t len) {
    string s = base64_encode_bin(data, len);
    for (auto &c : s) if (c == '+') c = '-'; else if (c == '/') c = '_';
    while (!s.empty() && s.back() == '=') s.pop_back();
    return s;
}
string base64url_encode(const string &in) {
    return base64url_encode_bin((const unsigned char*)in.data(), in.size());
}

// ---------------- util: hmac ----------------
string hmac_sha256_bin(const string &key, const string &data) {
    unsigned int len = EVP_MAX_MD_SIZE;
    unsigned char out[EVP_MAX_MD_SIZE];
    HMAC(EVP_sha256(), key.data(), (int)key.size(),
         (unsigned char*)data.data(), data.size(), out, &len);
    return string((char*)out, (char*)out + len);
}

// ---------------- PBKDF2 ----------------
string pbkdf2_hash(const string &password) {
    unsigned char salt[SALT_LEN];
    if (RAND_bytes(salt, SALT_LEN) != 1) throw runtime_error("RAND_bytes failed");
    unsigned char dk[DERIVED_KEY_LEN];
    if (!PKCS5_PBKDF2_HMAC(password.c_str(), (int)password.size(),
                           salt, SALT_LEN, PBKDF2_ITER, EVP_sha256(),
                           DERIVED_KEY_LEN, dk)) throw runtime_error("PBKDF2 failed");
    string salt_b64 = base64url_encode_bin(salt, SALT_LEN);
    string dk_b64 = base64url_encode_bin(dk, DERIVED_KEY_LEN);
    stringstream ss; ss << PBKDF2_ITER << "$" << salt_b64 << "$" << dk_b64;
    return ss.str();
}

bool pbkdf2_verify(const string &stored, const string &password) {
    auto p1 = stored.find('$');
    if (p1 == string::npos) return false;
    auto p2 = stored.find('$', p1 + 1);
    if (p2 == string::npos) return false;
    int iter = stoi(stored.substr(0, p1));
    string salt_b64 = stored.substr(p1+1, p2 - (p1+1));
    string dk_b64 = stored.substr(p2+1);

    // decode base64url
    auto b64url_to_raw = [](const string &s)->string {
        string t = s;
        for (auto &c : t) { if (c == '-') c = '+'; else if (c == '_') c = '/'; }
        while (t.size() % 4) t += '=';
        BIO *bio, *b64;
        int decodeLen = (int)((t.size() * 3) / 4);
        vector<char> buf(decodeLen+2);
        bio = BIO_new_mem_buf((void*)t.data(), (int)t.size());
        b64 = BIO_new(BIO_f_base64());
        BIO_set_flags(b64, BIO_FLAGS_BASE64_NO_NL);
        bio = BIO_push(b64, bio);
        int len = BIO_read(bio, buf.data(), (int)buf.size());
        BIO_free_all(bio);
        if (len <= 0) return string();
        return string(buf.data(), buf.data()+len);
    };

    string salt = b64url_to_raw(salt_b64);
    string dk = b64url_to_raw(dk_b64);
    if (salt.empty() || dk.empty()) return false;
    vector<unsigned char> out(DERIVED_KEY_LEN);
    if (!PKCS5_PBKDF2_HMAC(password.c_str(), (int)password.size(),
                           (unsigned char*)salt.data(), (int)salt.size(),
                           iter, EVP_sha256(), DERIVED_KEY_LEN, out.data())) {
        return false;
    }
    if ((int)dk.size() != DERIVED_KEY_LEN) return false;
    return CRYPTO_memcmp(out.data(), (const unsigned char*)dk.data(), DERIVED_KEY_LEN) == 0;
}

// ---------------- JWT ----------------
string create_jwt(int user_id, const string &username, const string &role) {
    json header = { {"alg","HS256"}, {"typ","JWT"} };
    time_t now = time(nullptr), exp = now + JWT_EXPIRE_SECONDS;
    json payload = { {"sub", user_id}, {"name", username}, {"role", role}, {"iat", (int)now}, {"exp", (int)exp} };
    string header_b = base64url_encode(header.dump());
    string payload_b = base64url_encode(payload.dump());
    string signing_input = header_b + "." + payload_b;
    string sig = hmac_sha256_bin(JWT_SECRET, signing_input);
    string sig_b = base64url_encode_bin((const unsigned char*)sig.data(), sig.size());
    return signing_input + "." + sig_b;
}

bool verify_jwt(const string &token, int &user_id, string &username, string &role) {
    if (token.empty()) return false;
    size_t p1 = token.find('.'); if (p1 == string::npos) return false;
    size_t p2 = token.find('.', p1+1); if (p2 == string::npos) return false;
    string header_b = token.substr(0,p1), payload_b = token.substr(p1+1,p2-p1-1), sig_b = token.substr(p2+1);
    string signing_input = header_b + "." + payload_b;
    string sig = hmac_sha256_bin(JWT_SECRET, signing_input);
    string sig_b_calc = base64url_encode_bin((const unsigned char*)sig.data(), sig.size());
    if (sig_b != sig_b_calc) return false;

    // decode payload
    auto b64url_to_std = [](const string &s)->string {
        string t = s;
        for (auto &c : t) { if (c == '-') c = '+'; else if (c == '_') c = '/'; }
        while (t.size() % 4) t += '=';
        BIO *bio, *b64;
        int decodeLen = (int)((t.size() * 3) / 4);
        vector<char> buf(decodeLen+2);
        bio = BIO_new_mem_buf((void*)t.data(), (int)t.size());
        b64 = BIO_new(BIO_f_base64());
        BIO_set_flags(b64, BIO_FLAGS_BASE64_NO_NL);
        bio = BIO_push(b64, bio);
        int len = BIO_read(bio, buf.data(), (int)buf.size());
        BIO_free_all(bio);
        if (len <= 0) return string();
        return string(buf.data(), buf.data()+len);
    };

    string payload_json = b64url_to_std(payload_b);
    if (payload_json.empty()) return false;
    try {
        auto j = json::parse(payload_json);
        int exp = j.value("exp", 0);
        time_t now = time(nullptr);
        if (exp != 0 && now > exp) return false;
        user_id = j.value("sub", 0);
        username = j.value("name", "");
        role = j.value("role", "");
        return true;
    } catch (...) {
        return false;
    }
}

// ---------------- DB helpers ----------------
MYSQL* db_connect() {
    MYSQL *conn = mysql_init(nullptr);
    if (!conn) return nullptr;
    if (!mysql_real_connect(conn,
                            config::DB_HOST.c_str(),
                            config::DB_USER.c_str(),
                            config::DB_PASS.c_str(),
                            config::DB_NAME.c_str(),
                            3306, nullptr, 0)) {
        if (conn) mysql_close(conn);
        return nullptr;
    }
    mysql_set_character_set(conn, "utf8mb4");
    return conn;
}
string escape_sql(MYSQL* conn, const string &s) {
    if (!conn) return string();
    string out; out.resize(s.size() * 2 + 1);
    unsigned long len = mysql_real_escape_string(conn, &out[0], s.c_str(), s.size());
    out.resize(len);
    return out;
}

// ---------------- Codeforces fetch (for bind) ----------------
static size_t curl_write_cb(void *contents, size_t size, size_t nmemb, string *s) {
    size_t total = size * nmemb;
    s->append((char*)contents, total);
    return total;
}
json fetch_codeforces_user(const string &handle) {
    string url = "https://codeforces.com/api/user.info?handles=" + handle;
    CURL *curl = curl_easy_init();
    string response;
    if (curl) {
        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curl_write_cb);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);
        curl_easy_perform(curl);
        curl_easy_cleanup(curl);
    }
    try { return json::parse(response); } catch (...) { return json(); }
}

// 获取用户的 CF 提交记录
json fetch_codeforces_submissions(const string &handle, int count = 50) {
    string url = "https://codeforces.com/api/user.status?handle=" + handle + "&from=1&count=" + to_string(count);
    CURL *curl = curl_easy_init();
    string response;
    if (curl) {
        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curl_write_cb);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 15L);
        curl_easy_perform(curl);
        curl_easy_cleanup(curl);
    }
    try { return json::parse(response); } catch (...) { return json(); }
}

// ---------------- External job helpers ----------------
// Create external job row
bool create_external_job(MYSQL* conn, long long submission_id, const string &target, const json &payload) {
    string payload_str = escape_sql(conn, payload.dump());
    string q = "INSERT INTO external_jobs(submission_id, target, payload, status, created_at) VALUES(" +
               to_string(submission_id) + ",'" + escape_sql(conn, target) + "','" + payload_str + "','pending', NOW())";
    return mysql_query(conn, q.c_str()) == 0;
}

// ---------------- HTTP Server ----------------
void start_http_server() {
    httplib::Server svr;

    // CORS and basic preflight
    svr.set_pre_routing_handler([](const httplib::Request &req, httplib::Response &res){
        string origin = req.get_header_value("Origin");
        res.set_header("Access-Control-Allow-Origin", origin.empty() ? "*" : origin);
        res.set_header("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Content-Type, Authorization, X-Judge-Token");
        if (req.method == "OPTIONS") { res.status = 200; return httplib::Server::HandlerResponse::Handled; }
        return httplib::Server::HandlerResponse::Unhandled;
    });

    svr.set_base_dir("/home/Jyy666/mini_oj/web");

    svr.Get("/ping", [](const httplib::Request&, httplib::Response &res){
        res.set_content(R"({"status":"ok"})", "application/json");
    });

    // ---------------- register ----------------
    svr.Post("/register", [](const httplib::Request &req, httplib::Response &res){
        try {
            json body = json::parse(req.body);
            string username = body.at("username");
            string password = body.at("password");
            string nickname = body.value("nickname", username);
            string email = body.value("email", "");

            if (username.empty() || password.empty()) {
                res.status = 400;
                res.set_content(R"({"error":"username and password required"})", "application/json");
                return;
            }

            MYSQL *conn = db_connect();
            if (!conn) { res.status = 500; res.set_content(R"({"error":"db connect failed"})", "application/json"); return; }

            string q1 = "SELECT id FROM users WHERE username='" + escape_sql(conn, username) + "' LIMIT 1";
            if (mysql_query(conn, q1.c_str()) == 0) {
                MYSQL_RES *r = mysql_store_result(conn);
                if (r && mysql_num_rows(r) > 0) { if (r) mysql_free_result(r); mysql_close(conn);
                    res.status = 400; res.set_content(R"({"error":"username exists"})", "application/json"); return; }
                if (r) mysql_free_result(r);
            }

            string q2 = "SELECT id FROM users WHERE nickname='" + escape_sql(conn, nickname) + "' LIMIT 1";
            if (mysql_query(conn, q2.c_str()) == 0) {
                MYSQL_RES *r = mysql_store_result(conn);
                if (r && mysql_num_rows(r) > 0) { if (r) mysql_free_result(r); mysql_close(conn);
                    res.status = 400; res.set_content(R"({"error":"nickname exists"})", "application/json"); return; }
                if (r) mysql_free_result(r);
            }

            string hash = pbkdf2_hash(password);
            string q = "INSERT INTO users(username,password,nickname,email,role_id) VALUES ('"
                       + escape_sql(conn, username) + "','" + escape_sql(conn, hash) + "','" + escape_sql(conn, nickname) + "','" + escape_sql(conn, email) + "',3)";
            if (mysql_query(conn, q.c_str())) {
                string e = mysql_error(conn); mysql_close(conn);
                res.status = 500; res.set_content(string("{\"error\":\"insert failed: ") + e + "\"}", "application/json");
                return;
            }
            mysql_close(conn);
            res.set_content(R"({"status":"registered"})", "application/json");
        } catch (...) {
            res.status = 400; res.set_content(R"({"error":"invalid request"})", "application/json");
        }
    });

    // ---------------- login ----------------
    svr.Post("/login", [](const httplib::Request &req, httplib::Response &res){
        try {
            json body = json::parse(req.body);
            string username = body.at("username");
            string password = body.at("password");
            if (username.empty() || password.empty()) { res.status = 400; res.set_content(R"({"error":"username/password required"})", "application/json"); return; }

            MYSQL *conn = db_connect();
            if (!conn) { res.status = 500; res.set_content(R"({"error":"db connect failed"})", "application/json"); return; }

            string q = "SELECT u.id,u.password,u.nickname,r.name FROM users u JOIN roles r ON u.role_id = r.id WHERE u.username='" + escape_sql(conn, username) + "' LIMIT 1";
            if (mysql_query(conn, q.c_str())) { string e=mysql_error(conn); mysql_close(conn); res.status=500; res.set_content(string("{\"error\":\""+e+"\"}"), "application/json"); return; }
            MYSQL_RES *r = mysql_store_result(conn);
            MYSQL_ROW row = mysql_fetch_row(r);
            if (!row) { if (r) mysql_free_result(r); mysql_close(conn); res.status=400; res.set_content(R"({"error":"no such user"})", "application/json"); return; }

            int uid = row[0] ? stoi(row[0]) : 0;
            string stored = row[1] ? row[1] : "";
            string nickname = row[2] ? row[2] : "";
            string role = row[3] ? row[3] : "user";
            mysql_free_result(r);
            mysql_close(conn);

            if (!pbkdf2_verify(stored, password)) { res.status = 401; res.set_content(R"({"error":"invalid credentials"})", "application/json"); return; }

            string token = create_jwt(uid, nickname, role);
            json out = { {"token", token}, {"user_id", uid}, {"username", username}, {"nickname", nickname}, {"role", role} };
            res.set_content(out.dump(), "application/json");
        } catch (...) {
            res.status = 400; res.set_content(R"({"error":"invalid request"})", "application/json");
        }
    });

    // ---------------- me ----------------
svr.Get("/me", [](const httplib::Request &req, httplib::Response &res){
    string auth = req.get_header_value("Authorization");
    if (auth.rfind("Bearer ", 0) == 0) auth = auth.substr(7);

    int uid = 0; string uname, role;
    if (!verify_jwt(auth, uid, uname, role)) {
        res.status = 401;
        res.set_content(R"({"error":"unauthorized or invalid token"})", "application/json");
        return;
    }

    MYSQL *conn = db_connect();
    if (!conn) {
        res.status = 500;
        res.set_content(R"({"error":"db connect failed"})", "application/json");
        return;
    }

    string query = "SELECT id, username, nickname, email, avatar, accepted_count, submission_count, rating, "
                   "IFNULL(DATE_FORMAT(last_login, '%Y-%m-%d %H:%i:%s'), '') as last_login, online_status "
                   "FROM users WHERE id=" + to_string(uid) + " LIMIT 1";

    if (mysql_query(conn, query.c_str())) {
        string e = mysql_error(conn);
        mysql_close(conn);
        res.status = 500;
        res.set_content(string("{\"error\":\"query failed: ") + e + "\"}", "application/json");
        return;
    }

    MYSQL_RES *r = mysql_store_result(conn);
    MYSQL_ROW row = mysql_fetch_row(r);
    if (!row) {
        if (r) mysql_free_result(r);
        mysql_close(conn);
        res.status = 404;
        res.set_content(R"({"error":"user not found"})", "application/json");
        return;
    }

    json out = {
        {"id", row[0] ? stoi(row[0]) : 0},
        {"username", row[1] ? row[1] : ""},
        {"nickname", row[2] ? row[2] : ""},
        {"email", row[3] ? row[3] : ""},
        {"avatar", row[4] ? row[4] : ""},
        {"accepted_count", row[5] ? stoi(row[5]) : 0},
        {"submission_count", row[6] ? stoi(row[6]) : 0},
        {"rating", row[7] ? stoi(row[7]) : 1500},
        {"last_login", row[8] ? row[8] : ""},
        {"online_status", row[9] ? stoi(row[9]) : 0}
    };

    mysql_free_result(r);
    mysql_close(conn);
    res.status = 200;
    res.set_content(out.dump(), "application/json");
});


    // ---------------- Codeforces bind ----------------
    svr.Post("/user/bind_cf",[](const httplib::Request &req,httplib::Response &res){
        string auth=req.get_header_value("Authorization");
        if(auth.rfind("Bearer ",0)==0)auth=auth.substr(7);
        int uid=0;string uname,role;
        if(!verify_jwt(auth,uid,uname,role)){
            res.status=401;res.set_content(R"({"error":"unauthorized"})","application/json");return;
        }
        try{
            json body=json::parse(req.body);
            string handle=body.at("handle");
            auto cf=fetch_codeforces_user(handle);
            if(cf.is_null()||cf.value("status","")!="OK"){
                res.status=400;res.set_content(R"({"error":"invalid handle"})","application/json");return;
            }
            auto info=cf["result"][0];
            int rating=info.value("rating",0);
            int maxRating=info.value("maxRating",0);
            string rank=info.value("rank","");
            string avatar=info.value("titlePhoto","");
            MYSQL *conn=db_connect();if(!conn){res.status=500;res.set_content(R"({"error":"db connect"})","application/json");return;}
            string q="UPDATE users SET cf_handle='"+escape_sql(conn,handle)+"', cf_rating="+to_string(rating)+
                ", cf_max_rating="+to_string(maxRating)+", cf_rank='"+escape_sql(conn,rank)+
                "', cf_avatar='"+escape_sql(conn,avatar)+"' WHERE id="+to_string(uid);
            mysql_query(conn,q.c_str());mysql_close(conn);
            json out={{"status","ok"},{"handle",handle},{"rating",rating},{"maxRating",maxRating},{"rank",rank},{"avatar",avatar}};
            res.set_content(out.dump(),"application/json");
        }catch(...){res.status=400;res.set_content(R"({"error":"invalid request"})","application/json");}
    });

    // -------------------- /codeforces/me --------------------
    svr.Get("/codeforces/me",[](const httplib::Request &req,httplib::Response &res){
        string auth=req.get_header_value("Authorization");
        if(auth.rfind("Bearer ",0)==0)auth=auth.substr(7);
        int uid=0;string uname,role;
        if(!verify_jwt(auth,uid,uname,role)){res.status=401;res.set_content(R"({"error":"unauthorized"})","application/json");return;}
        MYSQL *conn=db_connect();if(!conn){res.status=500;res.set_content(R"({"error":"db"})","application/json");return;}
        string q="SELECT cf_handle,cf_rating,cf_max_rating,cf_rank,cf_avatar FROM users WHERE id="+to_string(uid)+" LIMIT 1";
        mysql_query(conn,q.c_str());
        MYSQL_RES *r=mysql_store_result(conn);MYSQL_ROW row=mysql_fetch_row(r);
        if(!row){res.status=404;res.set_content(R"({"error":"not found"})","application/json");}
        else{
            json out={{"cf_handle",row[0]?row[0]:""},{"cf_rating",row[1]?stoi(row[1]):0},
                      {"cf_max_rating",row[2]?stoi(row[2]):0},{"cf_rank",row[3]?row[3]:""},
                      {"cf_avatar",row[4]?row[4]:""}};
            res.set_content(out.dump(),"application/json");
        }
        mysql_free_result(r);mysql_close(conn);
    });

    // -------------------- /codeforces/import_problem --------------------
    svr.Post("/codeforces/import_problem",[](const httplib::Request &req,httplib::Response &res){
        string auth=req.get_header_value("Authorization");
        if(auth.rfind("Bearer ",0)==0)auth=auth.substr(7);
        int uid=0;string uname,role;
        if(!verify_jwt(auth,uid,uname,role)||(role!="admin"&&role!="superadmin")){
            res.status=403;res.set_content(R"({"error":"admin only"})","application/json");return;
        }
        try{
            json body=json::parse(req.body);
            string contest=body.at("contest_id");
            string index=body.at("index");
            string api="https://codeforces.com/api/contest.standings?contestId="+contest+"&from=1&count=1";
            // 简略调用
            CURL*curl=curl_easy_init();string resp;
            curl_easy_setopt(curl,CURLOPT_URL,api.c_str());
            curl_easy_setopt(curl,CURLOPT_WRITEFUNCTION,curl_write_cb);
            curl_easy_setopt(curl,CURLOPT_WRITEDATA,&resp);
            curl_easy_setopt(curl,CURLOPT_TIMEOUT,8L);
            curl_easy_perform(curl);curl_easy_cleanup(curl);
            auto j=json::parse(resp);
            if(j.value("status","")!="OK"){res.status=400;res.set_content(R"({"error":"cf api error"})","application/json");return;}
            MYSQL *conn=db_connect();if(!conn){res.status=500;res.set_content(R"({"error":"db"})","application/json");return;}
            string title="CF "+contest+index;
            string q="INSERT INTO problems(title,description,source,source_problem_id,created_by) VALUES('"+
                     escape_sql(conn,title)+"','Imported from CF','codeforces','"+escape_sql(conn,contest+index)+"',"+to_string(uid)+")";
            mysql_query(conn,q.c_str());unsigned long pid=mysql_insert_id(conn);mysql_close(conn);
            json out={{"status","ok"},{"problem_id",pid}};
            res.set_content(out.dump(),"application/json");
        }catch(...){res.status=400;res.set_content(R"({"error":"invalid request"})","application/json");}
    });

    // -------------------- /codeforces/sync_submissions --------------------
    // 同步用户的 CF 提交记录到本地数据库
    svr.Post("/codeforces/sync_submissions",[](const httplib::Request &req,httplib::Response &res){
        string auth=req.get_header_value("Authorization");
        if(auth.rfind("Bearer ",0)==0)auth=auth.substr(7);
        int uid=0;string uname,role;
        if(!verify_jwt(auth,uid,uname,role)){
            res.status=401;
            res.set_content(R"({"error":"unauthorized"})","application/json");
            return;
        }

        MYSQL *conn=db_connect();
        if(!conn){
            res.status=500;
            res.set_content(R"({"error":"db"})","application/json");
            return;
        }

        // 获取用户的 CF handle
        string q="SELECT cf_handle FROM users WHERE id="+to_string(uid)+" LIMIT 1";
        mysql_query(conn,q.c_str());
        MYSQL_RES *r=mysql_store_result(conn);
        MYSQL_ROW row=mysql_fetch_row(r);

        if(!row || !row[0] || strlen(row[0])==0){
            mysql_free_result(r);
            mysql_close(conn);
            res.status=400;
            res.set_content(R"({"error":"cf_account_not_bound"})","application/json");
            return;
        }

        string cf_handle = row[0];
        mysql_free_result(r);

        // 获取 CF 提交记录
        auto submissions = fetch_codeforces_submissions(cf_handle, 50);

        if(submissions.is_null() || submissions.value("status","")!="OK"){
            mysql_close(conn);
            res.status=500;
            res.set_content(R"({"error":"cf_api_failed"})","application/json");
            return;
        }

        auto results = submissions["result"];
        int synced_count = 0;
        int new_count = 0;

        // 遍历提交记录
        for(auto &sub : results){
            try{
                // 提取信息
                long long cf_submission_id = sub.value("id", 0);
                int contest_id = sub["problem"].value("contestId", 0);
                string problem_index = sub["problem"].value("index", "");
                string problem_id_str = to_string(contest_id) + problem_index;
                string verdict = sub.value("verdict", "");
                int time_ms = sub.value("timeConsumedMillis", 0);
                int memory_bytes = sub.value("memoryConsumedBytes", 0);
                string programming_language = sub.value("programmingLanguage", "");
                long long creation_time = sub.value("creationTimeSeconds", 0);

                // 查找本地是否有这个 CF 题目
                string q_prob = "SELECT id FROM problems WHERE source='codeforces' AND source_problem_id='"+
                               escape_sql(conn, problem_id_str)+"' LIMIT 1";

                if(mysql_query(conn, q_prob.c_str())==0){
                    MYSQL_RES *r_prob = mysql_store_result(conn);
                    MYSQL_ROW row_prob = mysql_fetch_row(r_prob);

                    if(row_prob){
                        int local_problem_id = stoi(row_prob[0]);

                        // 检查是否已经同步过这条提交
                        string q_check = "SELECT id FROM submissions WHERE user_id="+to_string(uid)+
                                       " AND problem_id="+to_string(local_problem_id)+
                                       " AND judge_host='codeforces' AND code_hash='"+to_string(cf_submission_id)+"' LIMIT 1";

                        if(mysql_query(conn, q_check.c_str())==0){
                            MYSQL_RES *r_check = mysql_store_result(conn);
                            MYSQL_ROW row_check = mysql_fetch_row(r_check);

                            if(!row_check){
                                // 新提交，插入数据库
                                string result_verdict = "WA";
                                if(verdict == "OK") result_verdict = "AC";
                                else if(verdict == "WRONG_ANSWER") result_verdict = "WA";
                                else if(verdict == "TIME_LIMIT_EXCEEDED") result_verdict = "TLE";
                                else if(verdict == "MEMORY_LIMIT_EXCEEDED") result_verdict = "MLE";
                                else if(verdict == "RUNTIME_ERROR") result_verdict = "RE";
                                else if(verdict == "COMPILATION_ERROR") result_verdict = "CE";

                                string q_insert = "INSERT INTO submissions(user_id, problem_id, language, code, status, result, time_used, memory_used, judge_host, code_hash, created_at) VALUES("+
                                                to_string(uid)+","+to_string(local_problem_id)+",'"+
                                                escape_sql(conn, programming_language)+"','[Synced from CF]','done','"+
                                                result_verdict+"',"+to_string(time_ms)+","+to_string(memory_bytes/1024)+
                                                ",'codeforces','"+to_string(cf_submission_id)+"',FROM_UNIXTIME("+to_string(creation_time)+"))";

                                if(mysql_query(conn, q_insert.c_str())==0){
                                    new_count++;
                                }
                            }
                            mysql_free_result(r_check);
                        }
                    }
                    mysql_free_result(r_prob);
                }
                synced_count++;
            }catch(...){}
        }

        mysql_close(conn);
        json out={{"status","ok"},{"synced",synced_count},{"new_submissions",new_count}};
        res.set_content(out.dump(),"application/json");
    });


    // ---------------- problems list ----------------
        svr.Get("/problems", [](const httplib::Request&, httplib::Response &res){
        MYSQL *conn = db_connect();
        if (!conn) {
            res.status = 500;
            res.set_content(R"({"error":"dbconnect"})","application/json");
            return;
        }

        string q = "SELECT id, title, COALESCE(difficulty, 'unknown'), "
                "COALESCE(total_submissions,0), COALESCE(total_accepted,0), "
                "COALESCE(source,'local'), COALESCE(source_problem_id,'') "
                "FROM problems ORDER BY id DESC LIMIT 1000";

        if (mysql_query(conn, q.c_str())) {
            string e = mysql_error(conn);
            mysql_close(conn);
            res.status = 500;
            res.set_content(string("{\"error\":\"" + e + "\"}"), "application/json");
            return;
        }

        MYSQL_RES *r = mysql_store_result(conn);
        MYSQL_ROW row;
        json arr = json::array();

        while ((row = mysql_fetch_row(r))) {
            arr.push_back({
                {"id", row[0] ? stoi(row[0]) : 0},
                {"title", row[1] ? row[1] : ""},
                {"difficulty", row[2] ? row[2] : "unknown"},
                {"total_submissions", row[3] ? stoi(row[3]) : 0},
                {"total_accepted", row[4] ? stoi(row[4]) : 0},
                {"source", row[5] ? row[5] : "local"},
                {"source_problem_id", row[6] ? row[6] : ""}
            });
        }

        mysql_free_result(r);
        mysql_close(conn);
        res.set_content(arr.dump(), "application/json");
    });



    // ---------------- problem detail ----------------
    svr.Get(R"(/problem/(\d+))", [](const httplib::Request &req, httplib::Response &res){
        int pid = stoi(req.matches[1]);

        // 尝试获取当前用户信息（可选）
        int uid = 0;
        string uname, role;
        string auth = req.get_header_value("Authorization");
        if (auth.rfind("Bearer ",0) == 0) auth = auth.substr(7);
        bool is_logged_in = verify_jwt(auth, uid, uname, role);

        MYSQL *conn = db_connect(); if (!conn) { res.status = 500; res.set_content(R"({"error":"dbconnect"})","application/json"); return; }
        string q = "SELECT id,title,description,input_format,output_format,sample_input,sample_output,time_limit,memory_limit,is_spj,source,source_problem_id FROM problems WHERE id=" + to_string(pid) + " LIMIT 1";
        if (mysql_query(conn, q.c_str())) { string e=mysql_error(conn); mysql_close(conn); res.status=500; res.set_content(string("{\"error\":\""+e+"\"}"), "application/json"); return; }
        MYSQL_RES *r = mysql_store_result(conn); MYSQL_ROW row = mysql_fetch_row(r);
        if (!row) { if (r) mysql_free_result(r); mysql_close(conn); res.status=404; res.set_content(R"({"error":"not found"})","application/json"); return; }

        string source = row[10] ? row[10] : "local";
        string source_problem_id = row[11] ? row[11] : "";

        json out = {
            {"id", row[0] ? stoi(row[0]) : 0},
            {"title", row[1] ? row[1] : ""},
            {"description", row[2] ? row[2] : ""},
            {"input_format", row[3] ? row[3] : ""},
            {"output_format", row[4] ? row[4] : ""},
            {"sample_input", row[5] ? row[5] : ""},
            {"sample_output", row[6] ? row[6] : ""},
            {"time_limit", row[7] ? stoi(row[7]) : 1000},
            {"memory_limit", row[8] ? stoi(row[8]) : 65536},
            {"is_spj", row[9] ? (stoi(row[9]) != 0) : false},
            {"source", source},
            {"source_problem_id", source_problem_id}
        };
        mysql_free_result(r);

        // 如果是 CF 题目，检查用户绑定状态并生成提交链接
        if (source == "codeforces" && !source_problem_id.empty()) {
            // 解析 contest_id 和 problem_index (如 "1900A" -> contest=1900, index=A)
            size_t pos = 0;
            while (pos < source_problem_id.size() && isdigit((unsigned char)source_problem_id[pos])) pos++;
            if (pos > 0) {
                string contest_id = source_problem_id.substr(0, pos);
                string problem_index = source_problem_id.substr(pos);

                // 生成 CF 提交链接
                string cf_url = "https://codeforces.com/contest/" + contest_id + "/problem/" + problem_index;
                out["cf_submit_url"] = cf_url;

                // 检查用户是否绑定 CF 账号
                if (is_logged_in) {
                    string q2 = "SELECT cf_handle FROM users WHERE id=" + to_string(uid) + " LIMIT 1";
                    if (mysql_query(conn, q2.c_str()) == 0) {
                        MYSQL_RES *r2 = mysql_store_result(conn);
                        MYSQL_ROW row2 = mysql_fetch_row(r2);
                        if (row2 && row2[0] && strlen(row2[0]) > 0) {
                            out["user_cf_bound"] = true;
                            out["user_cf_handle"] = row2[0];
                        } else {
                            out["user_cf_bound"] = false;
                        }
                        mysql_free_result(r2);
                    }
                } else {
                    out["user_cf_bound"] = false;
                    out["require_login"] = true;
                }
            }
        }

        mysql_close(conn);
        res.set_content(out.dump(), "application/json");
    });

    // ---------------- submit ----------------
    // ---------------- submit ----------------
    svr.Post("/submit", [](const httplib::Request &req, httplib::Response &res){
        string auth = req.get_header_value("Authorization");
        if (auth.rfind("Bearer ",0) == 0) auth = auth.substr(7);
        int uid=0; string uname, role;
        if (!verify_jwt(auth, uid, uname, role)) { 
            res.status=401; res.set_content(R"({"error":"unauthorized"})","application/json"); 
            return; 
        }

        try {
            json body = json::parse(req.body);
            int pid = body.at("problem_id");
            string language = body.at("language");
            string code = body.at("code");
            if (code.empty()) { 
                res.status=400; res.set_content(R"({"error":"empty code"})","application/json"); 
                return; 
            }

            MYSQL *conn = db_connect(); 
            if (!conn) { 
                res.status=500; res.set_content(R"({"error":"dbconnect"})","application/json"); 
                return; 
            }

            // 查询题目信息，看是否为外部题
            string qinfo = "SELECT source,source_problem_id,time_limit,memory_limit FROM problems WHERE id=" + to_string(pid) + " LIMIT 1";
            if (mysql_query(conn, qinfo.c_str())) { 
                string e=mysql_error(conn); 
                mysql_close(conn); 
                res.status=500; 
                res.set_content(string("{\"error\":\""+e+"\"}"), "application/json"); 
                return; 
            }
            
            MYSQL_RES *rinfo = mysql_store_result(conn); 
            MYSQL_ROW rprow = mysql_fetch_row(rinfo);
            string source = (rprow && rprow[0]) ? rprow[0] : "local";
            string source_pid = (rprow && rprow[1]) ? rprow[1] : "";
            mysql_free_result(rinfo);

            // 插入 submissions（共用表）
            string code_esc = escape_sql(conn, code);
            string qins = "INSERT INTO submissions(user_id, problem_id, language, code, status, result, created_at) VALUES("
                    + to_string(uid) + "," + to_string(pid) + ",'" + escape_sql(conn, language) + "','" + code_esc + "','queued', NULL, NOW())";
            if (mysql_query(conn, qins.c_str())) { 
                string e=mysql_error(conn); 
                mysql_close(conn); 
                res.status=500; 
                res.set_content(string("{\"error\":\""+e+"\"}"), "application/json"); 
                return; 
            }
            
            long long sid = mysql_insert_id(conn);

            // 如果是外部题（例如 source='codeforces'），我们创建 external_jobs，提交给外部评测节点
            if (!source.empty() && source != "local") {
                // 更新 submission 状态为 pending_remote（约定）
                string up = "UPDATE submissions SET status='pending_remote' WHERE id=" + to_string(sid);
                mysql_query(conn, up.c_str());

                json payload = {
                    {"submission_id", sid},
                    {"user_id", uid},
                    {"problem_id", pid},
                    {"source", source},
                    {"source_problem_id", source_pid},
                    {"language", language},
                    {"code", code}
                };
                bool ok_job = create_external_job(conn, sid, source, payload);
                if (!ok_job) {
                    // 如果创建 job 失败，回退并报错
                    mysql_query(conn, ("UPDATE submissions SET status='error' WHERE id=" + to_string(sid)).c_str());
                    mysql_close(conn);
                    res.status = 500;
                    res.set_content(R"({"error":"failed to create external job"})", "application/json");
                    return;
                }
                
                // 记录活动日志
                mysql_query(conn, ("INSERT INTO user_activity_log(user_id, action, detail) VALUES(" + to_string(uid) + ", 'submit_external', 'Submitted remote problem " + to_string(pid) + "')").c_str());
                mysql_close(conn);
                
                json out = { {"status","submitted_remote"}, {"submission_id", sid} };
                res.set_content(out.dump(), "application/json");
                return;
            }

            // 🔧 新增：本地题自动评测逻辑
            // 本地题：正常进入本地队列（保持 status queued），然后启动评测线程
            mysql_query(conn, ("INSERT INTO user_activity_log(user_id, action, detail) VALUES(" + to_string(uid) + ", 'submit', 'Submitted problem " + to_string(pid) + "')").c_str());
            mysql_close(conn);
            
            // 异步启动评测线程
            thread judge_thread([sid, pid, language]() {
                cout << "[INFO] Starting judge thread for submission #" << sid << endl;
                
                // 构建评测命令
                string cmd = "./bin/judge_worker " + to_string(sid) + " " + to_string(pid) + " \"" + language + "\"";
                
                // 执行评测
                int ret = system(cmd.c_str());
                if (ret != 0) {
                    cerr << "[ERROR] Judge worker failed for submission #" << sid << " with return code: " << ret << endl;
                    
                    // 如果评测失败，更新状态为系统错误
                    MYSQL *conn_err = db_connect();
                    if (conn_err) {
                        string update_err = "UPDATE submissions SET status='done', result='SE' WHERE id=" + to_string(sid);
                        mysql_query(conn_err, update_err.c_str());
                        mysql_close(conn_err);
                    }
                } else {
                    cout << "[INFO] Judge worker completed successfully for submission #" << sid << endl;
                }
            });
            
            // 分离线程，让它独立运行
            judge_thread.detach();
            
            json out = { {"status","submitted"}, {"submission_id", sid} };
            res.set_content(out.dump(), "application/json");
            
        } catch (...) {
            res.status=400; res.set_content(R"({"error":"invalid request"})","application/json");
        }
    });

    // ---------------- submissions list (self) ----------------
    svr.Get("/submissions", [](const httplib::Request &req, httplib::Response &res){
        string auth = req.get_header_value("Authorization");
        if (auth.rfind("Bearer ",0) == 0) auth = auth.substr(7);
        int uid=0; string uname, role;
        if (!verify_jwt(auth, uid, uname, role)) { res.status=401; res.set_content(R"({"error":"unauthorized"})","application/json"); return; }
        MYSQL *conn = db_connect(); if (!conn) { res.status=500; res.set_content(R"({"error":"dbconnect"})","application/json"); return; }
        string q = "SELECT id,problem_id,language,status,result,created_at FROM submissions WHERE user_id=" + to_string(uid) + " ORDER BY created_at DESC LIMIT 100";
        if (mysql_query(conn, q.c_str())) { string e=mysql_error(conn); mysql_close(conn); res.status=500; res.set_content(string("{\"error\":\""+e+"\"}"), "application/json"); return; }
        MYSQL_RES *r = mysql_store_result(conn); MYSQL_ROW row;
        json arr = json::array();
        while ((row = mysql_fetch_row(r))) {
            arr.push_back({
                {"id", row[0] ? stoi(row[0]) : 0},
                {"problem_id", row[1] ? stoi(row[1]) : 0},
                {"language", row[2] ? row[2] : ""},
                {"status", row[3] ? row[3] : ""},
                {"result", row[4] ? row[4] : ""},
                {"created_at", row[5] ? row[5] : ""}
            });
        }
        mysql_free_result(r); mysql_close(conn);
        res.set_content(arr.dump(), "application/json");
    });

    // ---------------- result (public) ----------------
    svr.Get(R"(/result/(\d+))", [](const httplib::Request &req, httplib::Response &res){
        int sid = stoi(req.matches[1]);
        MYSQL *conn = db_connect(); if (!conn) { res.status=500; res.set_content(R"({"error":"dbconnect"})","application/json"); return; }
        string q = "SELECT status,result FROM submissions WHERE id=" + to_string(sid) + " LIMIT 1";
        if (mysql_query(conn, q.c_str())) { string e=mysql_error(conn); mysql_close(conn); res.status=500; res.set_content(string("{\"error\":\""+e+"\"}"), "application/json"); return; }
        MYSQL_RES *r = mysql_store_result(conn); MYSQL_ROW row = mysql_fetch_row(r);
        if (!row) { if (r) mysql_free_result(r); mysql_close(conn); res.status=404; res.set_content(R"({"error":"not found"})","application/json"); return; }
        json out = { {"status", row[0] ? row[0] : ""}, {"result", row[1] ? row[1] : ""} };
        mysql_free_result(r); mysql_close(conn);
        res.set_content(out.dump(), "application/json");
    });

    // ---------------- admin: add problem ----------------
    svr.Post("/admin/problem/add", [](const httplib::Request &req, httplib::Response &res){
        string auth = req.get_header_value("Authorization");
        if (auth.rfind("Bearer ",0) == 0) auth = auth.substr(7);
        int uid=0; string uname, role;
        if (!verify_jwt(auth, uid, uname, role) || (role != "admin" && role != "superadmin")) { res.status=403; res.set_content(R"({"error":"admin only"})","application/json"); return; }
        try {
            json body = json::parse(req.body);
            string title = body.at("title");
            string desc = body.value("description", "");
            int time_limit = body.value("time_limit", 1000);
            int mem_limit = body.value("memory_limit", 65536);
            string source = body.value("source", "local");
            string source_problem_id = body.value("source_problem_id", "");
            MYSQL *conn = db_connect(); if (!conn) { res.status=500; res.set_content(R"({"error":"dbconnect"})","application/json"); return; }
            string q = "INSERT INTO problems(title,description,time_limit,memory_limit,created_by,source,source_problem_id) VALUES('"
                       + escape_sql(conn, title) + "','" + escape_sql(conn, desc) + "'," + to_string(time_limit) + "," + to_string(mem_limit) + "," + to_string(uid) + ",'" + escape_sql(conn, source) + "','" + escape_sql(conn, source_problem_id) + "')";
            if (mysql_query(conn, q.c_str())) { string e=mysql_error(conn); mysql_close(conn); res.status=500; res.set_content(string("{\"error\":\""+e+"\"}"), "application/json"); return; }
            mysql_close(conn);
            res.set_content(R"({"status":"problem added"})","application/json");
        } catch (...) { res.status=400; res.set_content(R"({"error":"invalid request"})","application/json"); }
    });

    // ==================== 比赛管理 API ====================

    // 创建比赛（管理员）
    svr.Post("/admin/contest/create", [](const httplib::Request &req, httplib::Response &res){
        string auth = req.get_header_value("Authorization");
        if (auth.rfind("Bearer ",0) == 0) auth = auth.substr(7);
        int uid=0; string uname, role;
        if (!verify_jwt(auth, uid, uname, role) || (role != "admin" && role != "superadmin")) {
            res.status=403; res.set_content(R"({"error":"admin only"})","application/json"); return;
        }
        try {
            json body = json::parse(req.body);
            string title = body.at("title");
            string short_name = body.value("short_name", "");
            string description = body.value("description", "");
            string start_time = body.at("start_time"); // 格式: "2024-10-27 10:00:00"
            string end_time = body.at("end_time");
            int is_public = body.value("is_public", 1);

            MYSQL *conn = db_connect();
            if (!conn) { res.status=500; res.set_content(R"({"error":"dbconnect"})","application/json"); return; }

            string q = "INSERT INTO contests(title,short_name,description,start_time,end_time,is_public,created_by) VALUES('"
                       + escape_sql(conn, title) + "','" + escape_sql(conn, short_name) + "','"
                       + escape_sql(conn, description) + "','" + escape_sql(conn, start_time) + "','"
                       + escape_sql(conn, end_time) + "'," + to_string(is_public) + "," + to_string(uid) + ")";

            if (mysql_query(conn, q.c_str())) {
                string e=mysql_error(conn); mysql_close(conn);
                res.status=500; res.set_content(string("{\"error\":\""+e+"\"}"), "application/json");
                return;
            }

            long long contest_id = mysql_insert_id(conn);
            mysql_close(conn);

            json out = {{"status","ok"}, {"contest_id", contest_id}};
            res.set_content(out.dump(),"application/json");
        } catch (...) { res.status=400; res.set_content(R"({"error":"invalid request"})","application/json"); }
    });

    // 添加题目到比赛（管理员）
    svr.Post("/admin/contest/:id/add_problem", [](const httplib::Request &req, httplib::Response &res){
        string auth = req.get_header_value("Authorization");
        if (auth.rfind("Bearer ",0) == 0) auth = auth.substr(7);
        int uid=0; string uname, role;
        if (!verify_jwt(auth, uid, uname, role) || (role != "admin" && role != "superadmin")) {
            res.status=403; res.set_content(R"({"error":"admin only"})","application/json"); return;
        }

        int contest_id = stoi(req.matches[1]);

        try {
            json body = json::parse(req.body);
            int problem_id = body.at("problem_id"); // 本地题目或 CF 题目的 ID
            string problem_label = body.value("problem_label", ""); // 如 "A", "B", "C"
            int points = body.value("points", 100);

            MYSQL *conn = db_connect();
            if (!conn) { res.status=500; res.set_content(R"({"error":"dbconnect"})","application/json"); return; }

            string q = "INSERT INTO contest_problems(contest_id,problem_id,problem_label,points) VALUES("
                       + to_string(contest_id) + "," + to_string(problem_id) + ",'"
                       + escape_sql(conn, problem_label) + "'," + to_string(points) + ")";

            if (mysql_query(conn, q.c_str())) {
                string e=mysql_error(conn); mysql_close(conn);
                res.status=500; res.set_content(string("{\"error\":\""+e+"\"}"), "application/json");
                return;
            }

            mysql_close(conn);
            res.set_content(R"({"status":"problem added to contest"})","application/json");
        } catch (...) { res.status=400; res.set_content(R"({"error":"invalid request"})","application/json"); }
    });

    // 获取比赛列表
    svr.Get("/contests", [](const httplib::Request &req, httplib::Response &res){
        MYSQL *conn = db_connect();
        if (!conn) { res.status=500; res.set_content(R"({"error":"dbconnect"})","application/json"); return; }

        string q = "SELECT id,title,short_name,start_time,end_time,is_public FROM contests ORDER BY start_time DESC";
        if (mysql_query(conn, q.c_str())) {
            string e=mysql_error(conn); mysql_close(conn);
            res.status=500; res.set_content(string("{\"error\":\""+e+"\"}"), "application/json");
            return;
        }

        MYSQL_RES *r = mysql_store_result(conn);
        MYSQL_ROW row;
        json arr = json::array();

        while ((row = mysql_fetch_row(r))) {
            json item = {
                {"id", row[0] ? stoi(row[0]) : 0},
                {"title", row[1] ? row[1] : ""},
                {"short_name", row[2] ? row[2] : ""},
                {"start_time", row[3] ? row[3] : ""},
                {"end_time", row[4] ? row[4] : ""},
                {"is_public", row[5] ? (stoi(row[5]) != 0) : true}
            };
            arr.push_back(item);
        }

        mysql_free_result(r); mysql_close(conn);
        res.set_content(arr.dump(), "application/json");
    });

    // 获取比赛详情
    svr.Get(R"(/contest/(\d+))", [](const httplib::Request &req, httplib::Response &res){
        int contest_id = stoi(req.matches[1]);

        MYSQL *conn = db_connect();
        if (!conn) { res.status=500; res.set_content(R"({"error":"dbconnect"})","application/json"); return; }

        // 获取比赛基本信息
        string q = "SELECT id,title,short_name,description,start_time,end_time,is_public FROM contests WHERE id=" + to_string(contest_id);
        if (mysql_query(conn, q.c_str())) {
            string e=mysql_error(conn); mysql_close(conn);
            res.status=500; res.set_content(string("{\"error\":\""+e+"\"}"), "application/json");
            return;
        }

        MYSQL_RES *r = mysql_store_result(conn);
        MYSQL_ROW row = mysql_fetch_row(r);
        if (!row) {
            mysql_free_result(r); mysql_close(conn);
            res.status=404; res.set_content(R"({"error":"contest not found"})","application/json");
            return;
        }

        json contest = {
            {"id", row[0] ? stoi(row[0]) : 0},
            {"title", row[1] ? row[1] : ""},
            {"short_name", row[2] ? row[2] : ""},
            {"description", row[3] ? row[3] : ""},
            {"start_time", row[4] ? row[4] : ""},
            {"end_time", row[5] ? row[5] : ""},
            {"is_public", row[6] ? (stoi(row[6]) != 0) : true}
        };
        mysql_free_result(r);

        // 获取比赛题目列表
        string q2 = "SELECT cp.problem_label, p.id, p.title, p.source, p.source_problem_id, cp.points "
                    "FROM contest_problems cp JOIN problems p ON cp.problem_id = p.id "
                    "WHERE cp.contest_id=" + to_string(contest_id) + " ORDER BY cp.problem_label";

        if (mysql_query(conn, q2.c_str()) == 0) {
            MYSQL_RES *r2 = mysql_store_result(conn);
            MYSQL_ROW row2;
            json problems = json::array();

            while ((row2 = mysql_fetch_row(r2))) {
                json prob = {
                    {"label", row2[0] ? row2[0] : ""},
                    {"id", row2[1] ? stoi(row2[1]) : 0},
                    {"title", row2[2] ? row2[2] : ""},
                    {"source", row2[3] ? row2[3] : "local"},
                    {"source_problem_id", row2[4] ? row2[4] : ""},
                    {"points", row2[5] ? stoi(row2[5]) : 100}
                };
                problems.push_back(prob);
            }
            contest["problems"] = problems;
            mysql_free_result(r2);
        }

        mysql_close(conn);
        res.set_content(contest.dump(), "application/json");
    });

    // 获取比赛排行榜
    svr.Get(R"(/contest/(\d+)/ranklist)", [](const httplib::Request &req, httplib::Response &res){
        int contest_id = stoi(req.matches[1]);

        MYSQL *conn = db_connect();
        if (!conn) { res.status=500; res.set_content(R"({"error":"dbconnect"})","application/json"); return; }

        // 获取比赛题目列表
        string q_problems = "SELECT problem_id FROM contest_problems WHERE contest_id=" + to_string(contest_id);
        if (mysql_query(conn, q_problems.c_str())) {
            string e=mysql_error(conn); mysql_close(conn);
            res.status=500; res.set_content(string("{\"error\":\""+e+"\"}"), "application/json");
            return;
        }

        MYSQL_RES *r_prob = mysql_store_result(conn);
        vector<int> problem_ids;
        MYSQL_ROW row_prob;
        while ((row_prob = mysql_fetch_row(r_prob))) {
            if (row_prob[0]) problem_ids.push_back(stoi(row_prob[0]));
        }
        mysql_free_result(r_prob);

        if (problem_ids.empty()) {
            mysql_close(conn);
            res.set_content(json::array().dump(), "application/json");
            return;
        }

        // 构建 problem_id 列表字符串
        string pid_list;
        for (size_t i = 0; i < problem_ids.size(); i++) {
            if (i > 0) pid_list += ",";
            pid_list += to_string(problem_ids[i]);
        }

        // 获取排行榜（按 AC 数量和总用时排序）
        string q = "SELECT u.id, u.username, u.nickname, "
                   "COUNT(DISTINCT CASE WHEN s.result='AC' THEN s.problem_id END) as solved, "
                   "SUM(CASE WHEN s.result='AC' THEN s.time_used ELSE 0 END) as total_time "
                   "FROM users u "
                   "LEFT JOIN submissions s ON u.id = s.user_id AND s.problem_id IN (" + pid_list + ") "
                   "GROUP BY u.id "
                   "HAVING solved > 0 "
                   "ORDER BY solved DESC, total_time ASC "
                   "LIMIT 100";

        if (mysql_query(conn, q.c_str())) {
            string e=mysql_error(conn); mysql_close(conn);
            res.status=500; res.set_content(string("{\"error\":\""+e+"\"}"), "application/json");
            return;
        }

        MYSQL_RES *r = mysql_store_result(conn);
        MYSQL_ROW row;
        json ranklist = json::array();

        while ((row = mysql_fetch_row(r))) {
            json item = {
                {"user_id", row[0] ? stoi(row[0]) : 0},
                {"username", row[1] ? row[1] : ""},
                {"nickname", row[2] ? row[2] : ""},
                {"solved", row[3] ? stoi(row[3]) : 0},
                {"total_time", row[4] ? stoi(row[4]) : 0}
            };
            ranklist.push_back(item);
        }

        mysql_free_result(r); mysql_close(conn);
        res.set_content(ranklist.dump(), "application/json");
    });

    // ==================== 实验室荣誉管理 API ====================

    // 获取荣誉列表（公开，按日期倒序）
    svr.Get("/lab/honors", [](const httplib::Request &req, httplib::Response &res){
        MYSQL *conn = db_connect();
        if (!conn) { res.status=500; res.set_content(R"({"error":"dbconnect"})","application/json"); return; }

        string q = "SELECT id,title,description,honor_date,honor_type,level,image_url FROM lab_honors ORDER BY honor_date DESC LIMIT 200";
        if (mysql_query(conn, q.c_str())) {
            string e=mysql_error(conn); mysql_close(conn);
            res.status=500; res.set_content(string("{\"error\":\""+e+"\"}"), "application/json");
            return;
        }

        MYSQL_RES *r = mysql_store_result(conn);
        MYSQL_ROW row;
        json arr = json::array();

        while ((row = mysql_fetch_row(r))) {
            arr.push_back({
                {"id", row[0] ? stoi(row[0]) : 0},
                {"title", row[1] ? row[1] : ""},
                {"description", row[2] ? row[2] : ""},
                {"honor_date", row[3] ? row[3] : ""},
                {"honor_type", row[4] ? row[4] : "team"},
                {"level", row[5] ? row[5] : "school"},
                {"image_url", row[6] ? row[6] : ""}
            });
        }

        mysql_free_result(r); mysql_close(conn);
        res.set_content(arr.dump(), "application/json");
    });

    // 添加荣誉（管理员）
    svr.Post("/admin/lab/honor/add", [](const httplib::Request &req, httplib::Response &res){
        string auth = req.get_header_value("Authorization");
        if (auth.rfind("Bearer ",0) == 0) auth = auth.substr(7);
        int uid=0; string uname, role;
        if (!verify_jwt(auth, uid, uname, role) || (role != "admin" && role != "superadmin")) {
            res.status=403; res.set_content(R"({"error":"admin only"})","application/json"); return;
        }

        try {
            json body = json::parse(req.body);
            string title = body.at("title");
            string description = body.value("description", "");
            string honor_date = body.at("honor_date");
            string honor_type = body.value("honor_type", "team");
            string level = body.value("level", "school");
            string image_url = body.value("image_url", "");

            MYSQL *conn = db_connect();
            if (!conn) { res.status=500; res.set_content(R"({"error":"dbconnect"})","application/json"); return; }

            string q = "INSERT INTO lab_honors(title,description,honor_date,honor_type,level,image_url,created_by) VALUES('"
                       + escape_sql(conn, title) + "','" + escape_sql(conn, description) + "','"
                       + escape_sql(conn, honor_date) + "','" + escape_sql(conn, honor_type) + "','"
                       + escape_sql(conn, level) + "','" + escape_sql(conn, image_url) + "'," + to_string(uid) + ")";

            if (mysql_query(conn, q.c_str())) {
                string e=mysql_error(conn); mysql_close(conn);
                res.status=500; res.set_content(string("{\"error\":\""+e+"\"}"), "application/json");
                return;
            }

            long long honor_id = mysql_insert_id(conn);
            mysql_close(conn);

            json out = {{"status","ok"}, {"honor_id", honor_id}};
            res.set_content(out.dump(),"application/json");
        } catch (...) { res.status=400; res.set_content(R"({"error":"invalid request"})","application/json"); }
    });

    // 更新荣誉（管理员）
    svr.Put(R"(/admin/lab/honor/(\d+))", [](const httplib::Request &req, httplib::Response &res){
        string auth = req.get_header_value("Authorization");
        if (auth.rfind("Bearer ",0) == 0) auth = auth.substr(7);
        int uid=0; string uname, role;
        if (!verify_jwt(auth, uid, uname, role) || (role != "admin" && role != "superadmin")) {
            res.status=403; res.set_content(R"({"error":"admin only"})","application/json"); return;
        }

        int honor_id = stoi(req.matches[1]);

        try {
            json body = json::parse(req.body);
            MYSQL *conn = db_connect();
            if (!conn) { res.status=500; res.set_content(R"({"error":"dbconnect"})","application/json"); return; }

            vector<string> updates;
            if (body.contains("title")) updates.push_back("title='" + escape_sql(conn, body["title"].get<string>()) + "'");
            if (body.contains("description")) updates.push_back("description='" + escape_sql(conn, body["description"].get<string>()) + "'");
            if (body.contains("honor_date")) updates.push_back("honor_date='" + escape_sql(conn, body["honor_date"].get<string>()) + "'");
            if (body.contains("honor_type")) updates.push_back("honor_type='" + escape_sql(conn, body["honor_type"].get<string>()) + "'");
            if (body.contains("level")) updates.push_back("level='" + escape_sql(conn, body["level"].get<string>()) + "'");
            if (body.contains("image_url")) updates.push_back("image_url='" + escape_sql(conn, body["image_url"].get<string>()) + "'");

            if (updates.empty()) {
                mysql_close(conn);
                res.status=400; res.set_content(R"({"error":"no fields to update"})","application/json");
                return;
            }

            string q = "UPDATE lab_honors SET ";
            for (size_t i = 0; i < updates.size(); i++) {
                if (i > 0) q += ",";
                q += updates[i];
            }
            q += " WHERE id=" + to_string(honor_id);

            if (mysql_query(conn, q.c_str())) {
                string e=mysql_error(conn); mysql_close(conn);
                res.status=500; res.set_content(string("{\"error\":\""+e+"\"}"), "application/json");
                return;
            }

            mysql_close(conn);
            res.set_content(R"({"status":"ok"})","application/json");
        } catch (...) { res.status=400; res.set_content(R"({"error":"invalid request"})","application/json"); }
    });

    // 删除荣誉（管理员）
    svr.Delete(R"(/admin/lab/honor/(\d+))", [](const httplib::Request &req, httplib::Response &res){
        string auth = req.get_header_value("Authorization");
        if (auth.rfind("Bearer ",0) == 0) auth = auth.substr(7);
        int uid=0; string uname, role;
        if (!verify_jwt(auth, uid, uname, role) || (role != "admin" && role != "superadmin")) {
            res.status=403; res.set_content(R"({"error":"admin only"})","application/json"); return;
        }

        int honor_id = stoi(req.matches[1]);

        MYSQL *conn = db_connect();
        if (!conn) { res.status=500; res.set_content(R"({"error":"dbconnect"})","application/json"); return; }

        string q = "DELETE FROM lab_honors WHERE id=" + to_string(honor_id);
        if (mysql_query(conn, q.c_str())) {
            string e=mysql_error(conn); mysql_close(conn);
            res.status=500; res.set_content(string("{\"error\":\""+e+"\"}"), "application/json");
            return;
        }

        mysql_close(conn);
        res.set_content(R"({"status":"ok"})","application/json");
    });

    // ==================== 实验室成员管理 API ====================

    // 获取成员列表（公开）
    svr.Get("/lab/members", [](const httplib::Request &req, httplib::Response &res){
        MYSQL *conn = db_connect();
        if (!conn) { res.status=500; res.set_content(R"({"error":"dbconnect"})","application/json"); return; }

        // 支持按角色筛选
        string role_filter = "";
        if (req.has_param("role")) {
            role_filter = " WHERE role='" + escape_sql(conn, req.get_param_value("role")) + "'";
        }

        string q = "SELECT id,name,student_id,grade,major,role,avatar_url,bio,cf_handle,github_url,email,join_date,is_active "
                   "FROM lab_members" + role_filter + " ORDER BY role,display_order,join_date DESC LIMIT 200";

        if (mysql_query(conn, q.c_str())) {
            string e=mysql_error(conn); mysql_close(conn);
            res.status=500; res.set_content(string("{\"error\":\""+e+"\"}"), "application/json");
            return;
        }

        MYSQL_RES *r = mysql_store_result(conn);
        MYSQL_ROW row;
        json arr = json::array();

        while ((row = mysql_fetch_row(r))) {
            arr.push_back({
                {"id", row[0] ? stoi(row[0]) : 0},
                {"name", row[1] ? row[1] : ""},
                {"student_id", row[2] ? row[2] : ""},
                {"grade", row[3] ? stoi(row[3]) : 0},
                {"major", row[4] ? row[4] : ""},
                {"role", row[5] ? row[5] : "undergraduate"},
                {"avatar_url", row[6] ? row[6] : ""},
                {"bio", row[7] ? row[7] : ""},
                {"cf_handle", row[8] ? row[8] : ""},
                {"github_url", row[9] ? row[9] : ""},
                {"email", row[10] ? row[10] : ""},
                {"join_date", row[11] ? row[11] : ""},
                {"is_active", row[12] ? (stoi(row[12]) != 0) : true}
            });
        }

        mysql_free_result(r); mysql_close(conn);
        res.set_content(arr.dump(), "application/json");
    });

    // 获取成员 CF 排行榜（公开）
    svr.Get("/lab/members/cf_ranking", [](const httplib::Request &req, httplib::Response &res){
        MYSQL *conn = db_connect();
        if (!conn) { res.status=500; res.set_content(R"({"error":"dbconnect"})","application/json"); return; }

        // 从 lab_members 和 users 表联合查询 CF 信息
        string q = "SELECT lm.id, lm.name, lm.cf_handle, lm.avatar_url, "
                   "COALESCE(u.cf_rating, 0) as rating, COALESCE(u.cf_max_rating, 0) as max_rating, "
                   "COALESCE(u.cf_rank, '') as rank "
                   "FROM lab_members lm "
                   "LEFT JOIN users u ON lm.user_id = u.id "
                   "WHERE lm.cf_handle IS NOT NULL AND lm.cf_handle != '' AND lm.is_active = 1 "
                   "ORDER BY rating DESC, max_rating DESC LIMIT 100";

        if (mysql_query(conn, q.c_str())) {
            string e=mysql_error(conn); mysql_close(conn);
            res.status=500; res.set_content(string("{\"error\":\""+e+"\"}"), "application/json");
            return;
        }

        MYSQL_RES *r = mysql_store_result(conn);
        MYSQL_ROW row;
        json arr = json::array();

        while ((row = mysql_fetch_row(r))) {
            arr.push_back({
                {"id", row[0] ? stoi(row[0]) : 0},
                {"name", row[1] ? row[1] : ""},
                {"cf_handle", row[2] ? row[2] : ""},
                {"avatar_url", row[3] ? row[3] : ""},
                {"rating", row[4] ? stoi(row[4]) : 0},
                {"max_rating", row[5] ? stoi(row[5]) : 0},
                {"rank", row[6] ? row[6] : ""}
            });
        }

        mysql_free_result(r); mysql_close(conn);
        res.set_content(arr.dump(), "application/json");
    });

    // 添加成员（管理员）
    svr.Post("/admin/lab/member/add", [](const httplib::Request &req, httplib::Response &res){
        string auth = req.get_header_value("Authorization");
        if (auth.rfind("Bearer ",0) == 0) auth = auth.substr(7);
        int uid=0; string uname, role;
        if (!verify_jwt(auth, uid, uname, role) || (role != "admin" && role != "superadmin")) {
            res.status=403; res.set_content(R"({"error":"admin only"})","application/json"); return;
        }

        try {
            json body = json::parse(req.body);
            string name = body.at("name");
            string student_id = body.value("student_id", "");
            int grade = body.value("grade", 0);
            string major = body.value("major", "");
            string member_role = body.value("role", "undergraduate");
            string avatar_url = body.value("avatar_url", "");
            string bio = body.value("bio", "");
            string cf_handle = body.value("cf_handle", "");
            string github_url = body.value("github_url", "");
            string email = body.value("email", "");
            string join_date = body.value("join_date", "");
            int display_order = body.value("display_order", 0);

            MYSQL *conn = db_connect();
            if (!conn) { res.status=500; res.set_content(R"({"error":"dbconnect"})","application/json"); return; }

            string q = "INSERT INTO lab_members(name,student_id,grade,major,role,avatar_url,bio,cf_handle,github_url,email,join_date,display_order) VALUES('"
                       + escape_sql(conn, name) + "','" + escape_sql(conn, student_id) + "'," + to_string(grade) + ",'"
                       + escape_sql(conn, major) + "','" + escape_sql(conn, member_role) + "','" + escape_sql(conn, avatar_url) + "','"
                       + escape_sql(conn, bio) + "','" + escape_sql(conn, cf_handle) + "','" + escape_sql(conn, github_url) + "','"
                       + escape_sql(conn, email) + "','" + escape_sql(conn, join_date) + "'," + to_string(display_order) + ")";

            if (mysql_query(conn, q.c_str())) {
                string e=mysql_error(conn); mysql_close(conn);
                res.status=500; res.set_content(string("{\"error\":\""+e+"\"}"), "application/json");
                return;
            }

            long long member_id = mysql_insert_id(conn);
            mysql_close(conn);

            json out = {{"status","ok"}, {"member_id", member_id}};
            res.set_content(out.dump(),"application/json");
        } catch (...) { res.status=400; res.set_content(R"({"error":"invalid request"})","application/json"); }
    });

    // 更新成员（管理员）
    svr.Put(R"(/admin/lab/member/(\d+))", [](const httplib::Request &req, httplib::Response &res){
        string auth = req.get_header_value("Authorization");
        if (auth.rfind("Bearer ",0) == 0) auth = auth.substr(7);
        int uid=0; string uname, role;
        if (!verify_jwt(auth, uid, uname, role) || (role != "admin" && role != "superadmin")) {
            res.status=403; res.set_content(R"({"error":"admin only"})","application/json"); return;
        }

        int member_id = stoi(req.matches[1]);

        try {
            json body = json::parse(req.body);
            MYSQL *conn = db_connect();
            if (!conn) { res.status=500; res.set_content(R"({"error":"dbconnect"})","application/json"); return; }

            vector<string> updates;
            if (body.contains("name")) updates.push_back("name='" + escape_sql(conn, body["name"].get<string>()) + "'");
            if (body.contains("student_id")) updates.push_back("student_id='" + escape_sql(conn, body["student_id"].get<string>()) + "'");
            if (body.contains("grade")) updates.push_back("grade=" + to_string(body["grade"].get<int>()));
            if (body.contains("major")) updates.push_back("major='" + escape_sql(conn, body["major"].get<string>()) + "'");
            if (body.contains("role")) updates.push_back("role='" + escape_sql(conn, body["role"].get<string>()) + "'");
            if (body.contains("avatar_url")) updates.push_back("avatar_url='" + escape_sql(conn, body["avatar_url"].get<string>()) + "'");
            if (body.contains("bio")) updates.push_back("bio='" + escape_sql(conn, body["bio"].get<string>()) + "'");
            if (body.contains("cf_handle")) updates.push_back("cf_handle='" + escape_sql(conn, body["cf_handle"].get<string>()) + "'");
            if (body.contains("github_url")) updates.push_back("github_url='" + escape_sql(conn, body["github_url"].get<string>()) + "'");
            if (body.contains("email")) updates.push_back("email='" + escape_sql(conn, body["email"].get<string>()) + "'");
            if (body.contains("join_date")) updates.push_back("join_date='" + escape_sql(conn, body["join_date"].get<string>()) + "'");
            if (body.contains("is_active")) updates.push_back("is_active=" + to_string(body["is_active"].get<bool>() ? 1 : 0));
            if (body.contains("display_order")) updates.push_back("display_order=" + to_string(body["display_order"].get<int>()));

            if (updates.empty()) {
                mysql_close(conn);
                res.status=400; res.set_content(R"({"error":"no fields to update"})","application/json");
                return;
            }

            string q = "UPDATE lab_members SET ";
            for (size_t i = 0; i < updates.size(); i++) {
                if (i > 0) q += ",";
                q += updates[i];
            }
            q += " WHERE id=" + to_string(member_id);

            if (mysql_query(conn, q.c_str())) {
                string e=mysql_error(conn); mysql_close(conn);
                res.status=500; res.set_content(string("{\"error\":\""+e+"\"}"), "application/json");
                return;
            }

            mysql_close(conn);
            res.set_content(R"({"status":"ok"})","application/json");
        } catch (...) { res.status=400; res.set_content(R"({"error":"invalid request"})","application/json"); }
    });

    // 删除成员（管理员）
    svr.Delete(R"(/admin/lab/member/(\d+))", [](const httplib::Request &req, httplib::Response &res){
        string auth = req.get_header_value("Authorization");
        if (auth.rfind("Bearer ",0) == 0) auth = auth.substr(7);
        int uid=0; string uname, role;
        if (!verify_jwt(auth, uid, uname, role) || (role != "admin" && role != "superadmin")) {
            res.status=403; res.set_content(R"({"error":"admin only"})","application/json"); return;
        }

        int member_id = stoi(req.matches[1]);

        MYSQL *conn = db_connect();
        if (!conn) { res.status=500; res.set_content(R"({"error":"dbconnect"})","application/json"); return; }

        string q = "DELETE FROM lab_members WHERE id=" + to_string(member_id);
        if (mysql_query(conn, q.c_str())) {
            string e=mysql_error(conn); mysql_close(conn);
            res.status=500; res.set_content(string("{\"error\":\""+e+"\"}"), "application/json");
            return;
        }

        mysql_close(conn);
        res.set_content(R"({"status":"ok"})","application/json");
    });

    // ---------------- Judge Node: poll external job ----------------
    // Simple authentication: header X-Judge-Token must equal JUDGE_NODE_SECRET
    svr.Get("/external_jobs/poll", [](const httplib::Request &req, httplib::Response &res){
        string token = req.get_header_value("X-Judge-Token");
        if (token != JUDGE_NODE_SECRET) { res.status = 403; res.set_content(R"({"error":"forbidden"})","application/json"); return; }

        MYSQL *conn = db_connect(); if (!conn) { res.status=500; res.set_content(R"({"error":"dbconnect"})","application/json"); return; }

        // select one pending job (simplest approach, not atomic; we mark claimed immediately)
        string q = "SELECT id,submission_id,target,payload FROM external_jobs WHERE status='pending' ORDER BY created_at ASC LIMIT 1 FOR UPDATE";
        if (mysql_query(conn, q.c_str())) { string e=mysql_error(conn); mysql_close(conn); res.status=500; res.set_content(string("{\"error\":\""+e+"\"}"), "application/json"); return; }

        MYSQL_RES *r = mysql_store_result(conn);
        MYSQL_ROW row = mysql_fetch_row(r);
        if (!row) { if (r) mysql_free_result(r); mysql_close(conn); res.set_content(R"({"status":"empty"})","application/json"); return; }

        long long job_id = row[0] ? atoll(row[0]) : 0;
        long long submission_id = row[1] ? atoll(row[1]) : 0;
        string target = row[2] ? row[2] : "";
        string payload = row[3] ? row[3] : "";

        // mark claimed
        string claim_q = "UPDATE external_jobs SET status='claimed', claimed_by='" + escape_sql(conn, req.remote_addr) + "', updated_at=NOW() WHERE id=" + to_string(job_id);
        mysql_query(conn, claim_q.c_str());

        // return job to node
        json job = {
            {"job_id", job_id},
            {"submission_id", submission_id},
            {"target", target},
            {"payload", json::parse(payload)}
        };

        mysql_free_result(r); mysql_close(conn);
        res.set_content(job.dump(), "application/json");
    });

    // ---------------- Judge Node: report result ----------------
    svr.Post("/external_jobs/report", [](const httplib::Request &req, httplib::Response &res){
        string token = req.get_header_value("X-Judge-Token");
        if (token != JUDGE_NODE_SECRET) { res.status = 403; res.set_content(R"({"error":"forbidden"})","application/json"); return; }

        try {
            json body = json::parse(req.body);
            long long job_id = body.at("job_id");
            long long submission_id = body.at("submission_id");
            string result = body.value("result","WA"); // e.g. AC/WA/TLE/RE...
            int time_used = body.value("time_used", 0);
            int memory_used = body.value("memory_used", 0);
            json details = body.value("details", json::object()); // optional per-testcase details

            MYSQL *conn = db_connect(); if (!conn) { res.status=500; res.set_content(R"({"error":"dbconnect"})","application/json"); return; }

            // update submissions table
            string up = "UPDATE submissions SET status='done', result='" + escape_sql(conn, result) +
                        "', time_used=" + to_string(time_used) + ", memory_used=" + to_string(memory_used) +
                        " WHERE id=" + to_string(submission_id);
            mysql_query(conn, up.c_str());

            // save result details into results table (REPLACE INTO)
            string esc_details = escape_sql(conn, details.dump());
            string rep = "REPLACE INTO results(submission_id, details) VALUES(" + to_string(submission_id) + ",'" + esc_details + "')";
            mysql_query(conn, rep.c_str());

            // update submission_testcases if provided (details may contain per-testcase)
            if (details.is_object() && details.contains("testcases")) {
                for (auto &tc : details["testcases"]) {
                    string tname = tc.value("name", "");
                    string tres = tc.value("result", "WA");
                    int ttime = tc.value("time", 0);
                    string ins = "INSERT INTO submission_testcases(submission_id, testcase_name, result, time_used, created_at) VALUES("
                                 + to_string(submission_id) + ",'" + escape_sql(conn, tname) + "','" + escape_sql(conn, tres) + "'," + to_string(ttime) + ", NOW())";
                    mysql_query(conn, ins.c_str());
                }
            }

            // set external_jobs status done and save result_json
            string upd_job = "UPDATE external_jobs SET status='done', result_json='" + escape_sql(conn, body.dump()) + "', updated_at=NOW() WHERE id=" + to_string(job_id);
            mysql_query(conn, upd_job.c_str());

            // update user/ problem accepted_count & submission_count via triggers if you have (otherwise update heuristically)
            // We'll increment user's submission_count and if result == AC then user accepted_count and problems.total_accepted
            if (result == "AC") {
                mysql_query(conn, ("UPDATE users SET accepted_count=accepted_count+1, submission_count=submission_count+1 WHERE id=(SELECT user_id FROM submissions WHERE id=" + to_string(submission_id) + ")").c_str());
                mysql_query(conn, ("UPDATE problems SET total_accepted=total_accepted+1 WHERE id=(SELECT problem_id FROM submissions WHERE id=" + to_string(submission_id) + ")").c_str());
            } else {
                mysql_query(conn, ("UPDATE users SET submission_count=submission_count+1 WHERE id=(SELECT user_id FROM submissions WHERE id=" + to_string(submission_id) + ")").c_str());
            }

            mysql_close(conn);
            res.set_content(R"({"status":"ok"})","application/json");
        } catch (...) {
            res.status = 400; res.set_content(R"({"error":"invalid request"})","application/json");
        }
    });

    cout << "[OK] API Server started on port 8080." << endl;
    svr.listen("0.0.0.0", 8080);
}

// ---------------- main ----------------
int main() {
    cout << "=== Mini OJ API Server (with external job queue) ===" << endl;
    curl_global_init(CURL_GLOBAL_DEFAULT);   // for fetch_codeforces_user
    start_http_server();
    curl_global_cleanup();
    return 0;
}
