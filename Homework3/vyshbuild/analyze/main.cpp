#include "httplib.h"
#include "json.hpp"
#include <sqlite3.h>

#include <cctype>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <iostream>
#include <mutex>
#include <random>
#include <string>

using json = nlohmann::json;
namespace fs = std::filesystem;

static std::mutex db_mu;

static std::string env(const char* k, const std::string& def)
{
    const char* v = std::getenv(k);
    return v ? std::string(v) : def;
}

static const std::string DB_PATH = env("ANALYZE_DB", "/data/analyze.db");
static const std::string STORE_HOST = env("STORE_HOST", "store");
static const int STORE_PORT = std::stoi(env("STORE_PORT", "8081"));

static std::string gen_id()
{
    static std::random_device rd;
    static std::mt19937_64 gen(rd());
    static std::uniform_int_distribution<int> dis(0, 15);
    const char* hex = "0123456789abcdef";
    std::string s;
    s.reserve(32);
    for(int i = 0; i < 32; ++i)
        s.push_back(hex[dis(gen)]);
    return s;
}

static std::string now_str()
{
    return std::to_string((long long)std::time(nullptr));
}

static std::string col_text(sqlite3_stmt* st, int i)
{
    const unsigned char* p = sqlite3_column_text(st, i);
    return p ? std::string((const char*)p) : std::string();
}

static bool exec_sql(sqlite3* db, const char* sql)
{
    char* err = nullptr;
    int rc = sqlite3_exec(db, sql, nullptr, nullptr, &err);
    if(rc != SQLITE_OK)
    {
        std::cerr << "sqlite error: " << (err ? err : "?") << std::endl;
        sqlite3_free(err);
        return false;
    }
    return true;
}

static void init_db()
{
    sqlite3* db = nullptr;
    if(sqlite3_open(DB_PATH.c_str(), &db) != SQLITE_OK)
    {
        std::cerr << "cannot open db" << std::endl;
        std::exit(1);
    }
    exec_sql(db, "PRAGMA journal_mode=WAL;");
    exec_sql(db, "CREATE TABLE IF NOT EXISTS reports("
                 "id TEXT PRIMARY KEY,"
                 "submission_id TEXT,"
                 "artifact_id TEXT,"
                 "assignment_id TEXT,"
                 "success INTEGER,"
                 "status TEXT,"
                 "details TEXT,"
                 "created_at TEXT"
                 ");");
    sqlite3_close(db);
}

struct CheckResult
{
    bool success;
    std::string status;
    std::string details;
};

static bool has(const std::string& s, const std::string& p)
{
    return s.find(p) != std::string::npos;
}

static std::string lower_ext(const std::string& filename)
{
    std::string e = fs::path(filename).extension().string();
    for(char& c: e)
        c = (char)std::tolower((unsigned char)c);
    return e;
}

static CheckResult check_build(const std::string& filename,
                               const std::string& data)
{
    if(data.empty())
        return {false, "red", "file is empty"};

    const std::string ext = lower_ext(filename);

    if(ext == ".zip")
    {
        if(data.size() < 22)
            return {false, "red", "zip is too small"};
        if(data.size() < 2 || data[0] != 'P' || data[1] != 'K')
            return {false, "red", "zip signature is missing"};
        return {true, "green",
                "zip archive: PK signature and size check passed"};
    }

    if(ext == ".md" || ext == ".txt")
        return {false, "red", "documentation only, no source entry point"};

    if(ext == ".c" || ext == ".cc" || ext == ".cpp" || ext == ".cxx")
    {
        if(!has(data, "int main") && !has(data, "void main"))
            return {false, "red", "C/C++ entry point main() not found"};
        return {true, "green", "C/C++ source contains main()"};
    }

    if(ext == ".h" || ext == ".hpp")
        return {true, "green", "header file is non-empty"};

    if(ext == ".py")
    {
        if(!has(data, "def ") && !has(data, "class ") &&
           !has(data, "if __name__"))
        {
            return {false, "red", "python entry markers not found"};
        }
        return {true, "green", "python source looks non-trivial"};
    }

    if(ext == ".java")
    {
        if(!has(data, "class ") && !has(data, "public static void main"))
            return {false, "red", "java class/main marker not found"};
        return {true, "green", "java source contains class/main marker"};
    }

    if(ext == ".js" || ext == ".ts")
    {
        if(!has(data, "function") && !has(data, "=>") &&
           !has(data, "console.log"))
        {
            return {false, "red", "js/ts function marker not found"};
        }
        return {true, "green", "js/ts source contains function marker"};
    }

    if(ext == ".go")
    {
        if(!has(data, "package ") || !has(data, "func main"))
            return {false, "red", "go package/main markers not found"};
        return {true, "green", "go source contains package and func main"};
    }

    if(ext == ".rs")
    {
        if(!has(data, "fn main"))
            return {false, "red", "rust fn main not found"};
        return {true, "green", "rust source contains fn main"};
    }

    return {true, "green",
            "non-empty file; no special rules for this extension"};
}

static bool insert_report(const std::string& id,
                          const std::string& submission_id,
                          const std::string& artifact_id,
                          const std::string& assignment_id,
                          const CheckResult& r)
{
    std::lock_guard<std::mutex> lk(db_mu);
    sqlite3* db = nullptr;
    if(sqlite3_open(DB_PATH.c_str(), &db) != SQLITE_OK)
        return false;

    const char* sql = "INSERT INTO "
                      "reports(id,submission_id,artifact_id,assignment_id,"
                      "success,status,details,created_at)"
                      " VALUES(?,?,?,?,?,?,?,?)";
    sqlite3_stmt* st = nullptr;
    if(sqlite3_prepare_v2(db, sql, -1, &st, nullptr) != SQLITE_OK)
    {
        sqlite3_close(db);
        return false;
    }

    sqlite3_bind_text(st, 1, id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 2, submission_id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 3, artifact_id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 4, assignment_id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(st, 5, r.success ? 1 : 0);
    sqlite3_bind_text(st, 6, r.status.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 7, r.details.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 8, now_str().c_str(), -1, SQLITE_TRANSIENT);

    int rc = sqlite3_step(st);
    sqlite3_finalize(st);
    sqlite3_close(db);
    return rc == SQLITE_DONE;
}

static json row_to_report(sqlite3_stmt* st)
{
    json j;
    j["id"] = col_text(st, 0);
    j["submission_id"] = col_text(st, 1);
    j["artifact_id"] = col_text(st, 2);
    j["assignment_id"] = col_text(st, 3);
    j["success"] = sqlite3_column_int(st, 4) != 0;
    j["status"] = col_text(st, 5);
    j["details"] = col_text(st, 6);
    j["created_at"] = col_text(st, 7);
    return j;
}

int main()
{
    init_db();
    httplib::Server svr;

    svr.Get("/health",
            [](const httplib::Request&, httplib::Response& res)
            {
                res.set_content(json{{"status", "ok"}}.dump(),
                                "application/json");
            });

    svr.Post(
        "/internal/analyze",
        [](const httplib::Request& req, httplib::Response& res)
        {
            json in;
            try
            {
                in = json::parse(req.body);
            }
            catch(...)
            {
                res.status = 400;
                res.set_content(json{{"error", "bad json"}}.dump(),
                                "application/json");
                return;
            }

            const std::string submission_id = in.value("submission_id", "");
            const std::string artifact_id = in.value("artifact_id", "");
            const std::string assignment_id = in.value("assignment_id", "");
            const std::string filename = in.value("filename", "upload.bin");

            if(submission_id.empty() || artifact_id.empty() ||
               assignment_id.empty())
            {
                res.status = 400;
                res.set_content(json{{"error", "submission_id, artifact_id, "
                                               "assignment_id are required"}}
                                    .dump(),
                                "application/json");
                return;
            }

            httplib::Client store(STORE_HOST, STORE_PORT);
            store.set_connection_timeout(5);
            store.set_read_timeout(30);

            auto sr =
                store.Get("/internal/artifacts/" + artifact_id + "/content");
            if(!sr)
            {
                res.status = 502;
                res.set_content(
                    json{{"error", "store service unavailable"}}.dump(),
                    "application/json");
                return;
            }
            if(sr->status != 200)
            {
                res.status = 502;
                res.set_content(
                    json{{"error", "cannot get artifact from store"}}.dump(),
                    "application/json");
                return;
            }

            CheckResult r = check_build(filename, sr->body);
            const std::string report_id = gen_id();

            if(!insert_report(report_id, submission_id, artifact_id,
                              assignment_id, r))
            {
                res.status = 500;
                res.set_content(json{{"error", "cannot save report"}}.dump(),
                                "application/json");
                return;
            }

            json out = {{"id", report_id},
                        {"submission_id", submission_id},
                        {"artifact_id", artifact_id},
                        {"assignment_id", assignment_id},
                        {"success", r.success},
                        {"status", r.status},
                        {"details", r.details},
                        {"created_at", now_str()}};
            res.set_content(out.dump(), "application/json");
        });

    svr.Get(R"(/internal/reports/([^/]+))",
            [](const httplib::Request& req, httplib::Response& res)
            {
                const std::string submission_id = req.matches[1].str();
                std::lock_guard<std::mutex> lk(db_mu);
                sqlite3* db = nullptr;
                if(sqlite3_open(DB_PATH.c_str(), &db) != SQLITE_OK)
                {
                    res.status = 500;
                    res.set_content(json{{"error", "db error"}}.dump(),
                                    "application/json");
                    return;
                }

                const char* sql = "SELECT "
                                  "id,submission_id,artifact_id,assignment_id,"
                                  "success,status,details,created_at"
                                  " FROM reports WHERE submission_id=? ORDER "
                                  "BY created_at DESC LIMIT 1";
                sqlite3_stmt* st = nullptr;
                if(sqlite3_prepare_v2(db, sql, -1, &st, nullptr) != SQLITE_OK)
                {
                    sqlite3_close(db);
                    res.status = 500;
                    res.set_content(json{{"error", "db error"}}.dump(),
                                    "application/json");
                    return;
                }
                sqlite3_bind_text(st, 1, submission_id.c_str(), -1,
                                  SQLITE_TRANSIENT);

                if(sqlite3_step(st) == SQLITE_ROW)
                {
                    res.set_content(row_to_report(st).dump(),
                                    "application/json");
                }
                else
                {
                    res.status = 404;
                    res.set_content(json{{"error", "report not found"}}.dump(),
                                    "application/json");
                }
                sqlite3_finalize(st);
                sqlite3_close(db);
            });

    svr.Get(
        R"(/internal/assignments/([^/]+)/reports)",
        [](const httplib::Request& req, httplib::Response& res)
        {
            const std::string assignment_id = req.matches[1].str();
            std::lock_guard<std::mutex> lk(db_mu);
            sqlite3* db = nullptr;
            if(sqlite3_open(DB_PATH.c_str(), &db) != SQLITE_OK)
            {
                res.status = 500;
                res.set_content(json{{"error", "db error"}}.dump(),
                                "application/json");
                return;
            }

            const char* sql =
                "SELECT "
                "id,submission_id,artifact_id,assignment_id,success,status,"
                "details,created_at"
                " FROM reports WHERE assignment_id=? ORDER BY created_at DESC";
            sqlite3_stmt* st = nullptr;
            if(sqlite3_prepare_v2(db, sql, -1, &st, nullptr) != SQLITE_OK)
            {
                sqlite3_close(db);
                res.status = 500;
                res.set_content(json{{"error", "db error"}}.dump(),
                                "application/json");
                return;
            }
            sqlite3_bind_text(st, 1, assignment_id.c_str(), -1,
                              SQLITE_TRANSIENT);

            json arr = json::array();
            while(sqlite3_step(st) == SQLITE_ROW)
                arr.push_back(row_to_report(st));
            sqlite3_finalize(st);
            sqlite3_close(db);
            res.set_content(arr.dump(), "application/json");
        });

    std::cout << "analyze on 8082" << std::endl;
    svr.listen("0.0.0.0", 8082);
    return 0;
}