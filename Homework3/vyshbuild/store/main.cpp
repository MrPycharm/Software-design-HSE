#include "httplib.h"
#include "json.hpp"
#include <sqlite3.h>

#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mutex>
#include <random>
#include <sstream>
#include <string>

using json = nlohmann::json;
namespace fs = std::filesystem;

static std::mutex db_mu;

static std::string env(const char* k, const std::string& def)
{
    const char* v = std::getenv(k);
    return v ? std::string(v) : def;
}

static const std::string DB_PATH = env("STORE_DB", "/data/store.db");
static const std::string DATA_DIR = env("STORE_DATA", "/data/artifacts");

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
    exec_sql(db, "CREATE TABLE IF NOT EXISTS submissions("
                 "id TEXT PRIMARY KEY,"
                 "artifact_id TEXT UNIQUE,"
                 "student TEXT,"
                 "assignment_id TEXT,"
                 "filename TEXT,"
                 "size INTEGER,"
                 "path TEXT,"
                 "created_at TEXT"
                 ");");
    sqlite3_close(db);
}

static bool insert_submission(const std::string& id,
                              const std::string& artifact_id,
                              const std::string& student,
                              const std::string& assignment_id,
                              const std::string& filename, size_t size,
                              const std::string& path)
{
    std::lock_guard<std::mutex> lk(db_mu);
    sqlite3* db = nullptr;
    if(sqlite3_open(DB_PATH.c_str(), &db) != SQLITE_OK)
        return false;

    const char* sql = "INSERT INTO "
                      "submissions(id,artifact_id,student,assignment_id,"
                      "filename,size,path,created_at)"
                      " VALUES(?,?,?,?,?,?,?,?)";
    sqlite3_stmt* st = nullptr;
    if(sqlite3_prepare_v2(db, sql, -1, &st, nullptr) != SQLITE_OK)
    {
        sqlite3_close(db);
        return false;
    }

    sqlite3_bind_text(st, 1, id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 2, artifact_id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 3, student.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 4, assignment_id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 5, filename.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int64(st, 6, (sqlite3_int64)size);
    sqlite3_bind_text(st, 7, path.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(st, 8, now_str().c_str(), -1, SQLITE_TRANSIENT);

    int rc = sqlite3_step(st);
    sqlite3_finalize(st);
    sqlite3_close(db);
    return rc == SQLITE_DONE;
}

static std::string find_path(const std::string& artifact_id)
{
    std::lock_guard<std::mutex> lk(db_mu);
    sqlite3* db = nullptr;
    if(sqlite3_open(DB_PATH.c_str(), &db) != SQLITE_OK)
        return "";

    const char* sql =
        "SELECT path FROM submissions WHERE artifact_id=? LIMIT 1";
    sqlite3_stmt* st = nullptr;
    std::string result;
    if(sqlite3_prepare_v2(db, sql, -1, &st, nullptr) == SQLITE_OK)
    {
        sqlite3_bind_text(st, 1, artifact_id.c_str(), -1, SQLITE_TRANSIENT);
        if(sqlite3_step(st) == SQLITE_ROW)
        {
            const unsigned char* p = sqlite3_column_text(st, 0);
            if(p)
                result = (const char*)p;
        }
        sqlite3_finalize(st);
    }
    sqlite3_close(db);
    return result;
}

int main()
{
    fs::create_directories(DATA_DIR);
    init_db();

    httplib::Server svr;

    svr.Get("/health",
            [](const httplib::Request&, httplib::Response& res)
            {
                res.set_content(json{{"status", "ok"}}.dump(),
                                "application/json");
            });

    svr.Post(
        "/internal/artifacts",
        [](const httplib::Request& req, httplib::Response& res)
        {
            const std::string student = req.get_param_value("student");
            const std::string assignment_id =
                req.get_param_value("assignment_id");
            std::string filename = req.get_param_value("filename");
            if(filename.empty())
                filename = "upload.bin";

            if(student.empty() || assignment_id.empty())
            {
                res.status = 400;
                res.set_content(
                    json{{"error", "student and assignment_id are required"}}
                        .dump(),
                    "application/json");
                return;
            }

            const std::string submission_id = gen_id();
            const std::string artifact_id = gen_id();
            const std::string path = DATA_DIR + "/" + artifact_id;

            std::ofstream f(path, std::ios::binary);
            if(!f)
            {
                res.status = 500;
                res.set_content(json{{"error", "cannot save file"}}.dump(),
                                "application/json");
                return;
            }
            f.write(req.body.data(), (std::streamsize)req.body.size());
            f.close();

            if(!insert_submission(submission_id, artifact_id, student,
                                  assignment_id, filename, req.body.size(),
                                  path))
            {
                fs::remove(path);
                res.status = 500;
                res.set_content(json{{"error", "cannot save metadata"}}.dump(),
                                "application/json");
                return;
            }

            res.set_content(json{{"submission_id", submission_id},
                                 {"artifact_id", artifact_id}}
                                .dump(),
                            "application/json");
        });

    svr.Get(R"(/internal/artifacts/([^/]+)/content)",
            [](const httplib::Request& req, httplib::Response& res)
            {
                const std::string artifact_id = req.matches[1].str();
                const std::string path = find_path(artifact_id);
                if(path.empty())
                {
                    res.status = 404;
                    res.set_content(
                        json{{"error", "artifact not found"}}.dump(),
                        "application/json");
                    return;
                }

                std::ifstream f(path, std::ios::binary);
                if(!f)
                {
                    res.status = 404;
                    res.set_content(
                        json{{"error", "file is missing on disk"}}.dump(),
                        "application/json");
                    return;
                }
                std::ostringstream ss;
                ss << f.rdbuf();
                res.set_content(ss.str(), "application/octet-stream");
            });

    std::cout << "store on 8081" << std::endl;
    svr.listen("0.0.0.0", 8081);
    return 0;
}