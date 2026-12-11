#include "httplib.h"
#include "json.hpp"

#include <cctype>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>

using json = nlohmann::json;

static std::string env(const char* k, const std::string& def)
{
    const char* v = std::getenv(k);
    return v ? std::string(v) : def;
}

static std::string enc(const std::string& s)
{
    std::ostringstream o;
    o << std::hex << std::uppercase;
    for(unsigned char c: s)
        if(std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~')
            o << c;
        else
            o << '%' << std::setw(2) << std::setfill('0') << (int)c;
    return o.str();
}

static std::string form_value(const httplib::Request& req,
                              const std::string& key)
{
    if(!req.has_param(key))
        return "";
    return req.get_param_value(key);
}

static void err_json(httplib::Response& res, int code, const std::string& msg)
{
    res.status = code;
    res.set_content(json{{"error", msg}}.dump(), "application/json");
}

int main()
{
    const std::string store_host = env("STORE_HOST", "store");
    const int store_port = std::stoi(env("STORE_PORT", "8081"));
    const std::string analyze_host = env("ANALYZE_HOST", "analyze");
    const int analyze_port = std::stoi(env("ANALYZE_PORT", "8082"));
    const int port = std::stoi(env("PORT", "8080"));

    httplib::Server svr;

    svr.Get("/health",
            [](const httplib::Request&, httplib::Response& res)
            {
                res.set_content(json{{"status", "ok"}}.dump(),
                                "application/json");
            });

    svr.Post(
        "/api/submissions",
        [&](const httplib::Request& req, httplib::Response& res)
        {
            if(!req.has_file("file"))
                return err_json(res, 400, "file is required");

            const std::string student = form_value(req, "student");
            const std::string assignment = form_value(req, "assignment_id");
            if(student.empty() || assignment.empty())
                return err_json(res, 400,
                                "student and assignment_id are required");

            const auto f = req.get_file_value("file");
            const std::string filename =
                f.filename.empty() ? "upload.bin" : f.filename;

            httplib::Client store(store_host, store_port);
            store.set_connection_timeout(5);
            store.set_read_timeout(30);

            const std::string store_path =
                "/internal/artifacts?student=" + enc(student) +
                "&assignment_id=" + enc(assignment) +
                "&filename=" + enc(filename);

            auto sr =
                store.Post(store_path, f.content, "application/octet-stream");
            if(!sr)
                return err_json(res, 502, "store service unavailable");
            if(sr->status != 200)
            {
                res.status = 502;
                res.set_content(sr->body, "application/json");
                return;
            }

            json sj;
            try
            {
                sj = json::parse(sr->body);
            }
            catch(...)
            {
                return err_json(res, 502, "bad response from store");
            }

            const std::string submission_id = sj.value("submission_id", "");
            const std::string artifact_id = sj.value("artifact_id", "");
            if(submission_id.empty() || artifact_id.empty())
                return err_json(res, 502, "store did not return ids");

            json payload = {{"submission_id", submission_id},
                            {"artifact_id", artifact_id},
                            {"assignment_id", assignment},
                            {"filename", filename}};

            httplib::Client analyze(analyze_host, analyze_port);
            analyze.set_connection_timeout(5);
            analyze.set_read_timeout(60);

            auto ar = analyze.Post("/internal/analyze", payload.dump(),
                                   "application/json");
            if(!ar)
                return err_json(res, 502, "analyze service unavailable");
            if(ar->status != 200)
            {
                res.status = 502;
                res.set_content(ar->body, "application/json");
                return;
            }

            json aj;
            try
            {
                aj = json::parse(ar->body);
            }
            catch(...)
            {
                return err_json(res, 502, "bad response from analyze");
            }

            json out = {{"submission_id", submission_id},
                        {"artifact_id", artifact_id},
                        {"report", aj}};
            res.status = 201;
            res.set_content(out.dump(), "application/json");
        });

    svr.Get(R"(/api/assignments/([^/]+)/reports)",
            [&](const httplib::Request& req, httplib::Response& res)
            {
                const std::string id = req.matches[1].str();
                httplib::Client analyze(analyze_host, analyze_port);
                analyze.set_connection_timeout(5);
                analyze.set_read_timeout(30);

                auto r = analyze.Get("/internal/assignments/" + enc(id) +
                                     "/reports");
                if(!r)
                    return err_json(res, 502, "analyze service unavailable");
                res.status = r->status;
                res.set_content(r->body, "application/json");
            });

    svr.Get(R"(/api/submissions/([^/]+)/report)",
            [&](const httplib::Request& req, httplib::Response& res)
            {
                const std::string id = req.matches[1].str();
                httplib::Client analyze(analyze_host, analyze_port);
                analyze.set_connection_timeout(5);
                analyze.set_read_timeout(30);

                auto r = analyze.Get("/internal/reports/" + enc(id));
                if(!r)
                    return err_json(res, 502, "analyze service unavailable");
                res.status = r->status;
                res.set_content(r->body, "application/json");
            });

    svr.Get(R"(/api/artifacts/([^/]+)/content)",
            [&](const httplib::Request& req, httplib::Response& res)
            {
                const std::string id = req.matches[1].str();
                httplib::Client store(store_host, store_port);
                store.set_connection_timeout(5);
                store.set_read_timeout(30);

                auto r =
                    store.Get("/internal/artifacts/" + enc(id) + "/content");
                if(!r)
                    return err_json(res, 502, "store service unavailable");
                if(r->status != 200)
                {
                    res.status = r->status;
                    res.set_content(r->body, "application/json");
                    return;
                }
                res.set_content(r->body, "application/octet-stream");
            });

    std::cout << "gateway on " << port << std::endl;
    svr.listen("0.0.0.0", port);
    return 0;
}