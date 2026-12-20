#include "httplib.h"
#include "triage.h"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <mutex>
#include <numeric>
#include <random>
#include <sstream>

auto startTime = std::chrono::steady_clock::now();

double getElapsedSeconds() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - startTime).count();
}

std::string escapeJson(const std::string& s) {
    std::string out;
    for (char c : s) {
        if (c == '"') out += "\\\"";
        else if (c == '\\') out += "\\\\";
        else if (c == '\n') out += " ";
        else if (c == '\r') continue;
        else out += c;
    }
    return out;
}

static int toInt(const std::string& s, int def, int lo, int hi) {
    try { return std::clamp(std::stoi(s), lo, hi); } catch (...) { return def; }
}

// آخر عملية نُفذت (تعرضها الواجهة في سجل العمليات)
struct Op { std::string name = "state"; long swaps = 0; std::string note; };

// JSON: مصفوفة الـ Heap بترتيبها الحقيقي + ترتيب الاستدعاء (order) + المفاتيح المركبة
std::string toJson(const TriageHeap& q, const Op& op) {
    auto arr = q.heapArray();
    std::vector<size_t> idx(arr.size());
    std::iota(idx.begin(), idx.end(), 0);
    std::sort(idx.begin(), idx.end(), [&](size_t a, size_t b) { return arr[a].key < arr[b].key; });

    std::string j = "{\"now\":" + std::to_string(getElapsedSeconds());
    j += ",\"swaps\":" + std::to_string(q.swaps());
    j += ",\"op\":{\"name\":\"" + op.name + "\",\"swaps\":" + std::to_string(op.swaps) +
         ",\"note\":\"" + escapeJson(op.note) + "\"},\"heap\":[";
    for (size_t i = 0; i < arr.size(); ++i) {
        const Patient& p = arr[i].patient;
        const Key& k = arr[i].key;
        j += "{\"pid\":\"" + escapeJson(p.pid) + "\",\"name\":\"" + escapeJson(p.name) +
             "\",\"esi\":" + std::to_string(p.esi) + ",\"complaint\":\"" + escapeJson(p.complaint) +
             "\",\"arrival\":" + std::to_string(p.arrival) + ",\"tier\":" + std::to_string(k.tier) +
             ",\"deadline\":" + std::to_string(k.deadline) + ",\"seq\":" + std::to_string(k.seq) + "}";
        if (i + 1 < arr.size()) j += ",";
    }
    j += "],\"order\":[";
    for (size_t i = 0; i < idx.size(); ++i) {
        j += "\"" + escapeJson(arr[idx[i]].patient.pid) + "\"";
        if (i + 1 < idx.size()) j += ",";
    }
    return j + "]}";
}

struct Case { const char* text; int esi; };
const Case CASES[] = {
    {"Cardiac arrest", 1}, {"Severe bleeding after crash", 1}, {"Chest pain", 2}, {"Stroke symptoms", 2},
    {"Difficulty breathing", 2}, {"Abdominal pain", 3}, {"High fever", 3}, {"Fractured wrist", 3},
    {"Ankle sprain", 4}, {"Deep cut, needs stitches", 4}, {"Sore throat", 5}, {"Prescription refill", 5}};
const char* NAMES[] = {"Ali", "Sara", "Omar", "Huda", "Zaid", "Noor", "Layla", "Hassan",
                       "Mariam", "Yousif", "Rana", "Karar", "Zainab", "Mustafa"};

int main() {
    httplib::Server svr;
    svr.set_default_headers({{"Access-Control-Allow-Origin", "*"}});  // يسمح للصفحة بالاتصال حتى لو انفتحت من Live Server
    TriageHeap queue;
    std::mutex mu;  // قفل واحد حول كل عملية (Section 13.3)
    Op lastOp;
    int idCounter = 1;
    std::mt19937 rng(std::random_device{}());

    svr.Get("/", [](const httplib::Request&, httplib::Response& res) {
        std::ifstream file("index.html");
        if (!file.is_open()) { res.set_content("Error: index.html not found!", "text/plain"); return; }
        std::stringstream buffer;
        buffer << file.rdbuf();
        res.set_content(buffer.str(), "text/html; charset=utf-8");
    });

    auto reply = [&](httplib::Response& res) {
        res.set_content(toJson(queue, lastOp), "application/json; charset=utf-8");
    };

    svr.Get("/api/state", [&](const httplib::Request&, httplib::Response& res) {
        std::lock_guard<std::mutex> lk(mu);
        reply(res);
    });

    svr.Post("/api/push", [&](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lk(mu);
        std::string name = req.get_param_value("name"), complaint = req.get_param_value("complaint");
        if (name.empty() || complaint.empty()) { res.status = 400; return; }
        int esi = toInt(req.get_param_value("esi"), 5, 1, 5);
        std::string pid = "P" + std::to_string(idCounter++);
        long b = queue.swaps();
        queue.push({pid, name, esi, getElapsedSeconds(), complaint});
        lastOp = {"push", queue.swaps() - b, pid + " " + name + " as ESI-" + std::to_string(esi)};
        reply(res);
    });

    svr.Post("/api/pop", [&](const httplib::Request&, httplib::Response& res) {
        std::lock_guard<std::mutex> lk(mu);
        if (!queue.empty()) {
            long b = queue.swaps();
            Patient p = queue.pop();
            lastOp = {"pop", queue.swaps() - b, p.pid + " " + p.name};
        }
        reply(res);
    });

    svr.Post("/api/reclassify", [&](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lk(mu);
        std::string pid = req.get_param_value("pid");
        int esi = toInt(req.get_param_value("esi"), 1, 1, 5);
        long b = queue.swaps();
        queue.reclassify(pid, esi);
        lastOp = {"reclassify", queue.swaps() - b, pid + " to ESI-" + std::to_string(esi)};
        reply(res);
    });

    svr.Post("/api/remove", [&](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lk(mu);
        std::string pid = req.get_param_value("pid");
        long b = queue.swaps();
        try { queue.remove(pid); lastOp = {"remove", queue.swaps() - b, pid}; } catch (...) {}
        reply(res);
    });

    // دفعة Mass-casualty: Floyd O(n) ومقارنتها بالإدخال واحداً واحداً على نسخة من الـ Heap
    svr.Post("/api/bulk", [&](const httplib::Request& req, httplib::Response& res) {
        std::lock_guard<std::mutex> lk(mu);
        int n = toInt(req.get_param_value("n"), 10, 1, 500);
        double now = getElapsedSeconds();
        std::vector<Patient> batch;
        for (int i = 0; i < n; ++i) {
            const Case& c = CASES[rng() % (sizeof(CASES) / sizeof(CASES[0]))];
            batch.push_back({"P" + std::to_string(idCounter++), NAMES[rng() % (sizeof(NAMES) / sizeof(NAMES[0]))],
                             c.esi, now - (rng() % 400) / 10.0, c.text});
        }
        TriageHeap copy = queue;
        long b1 = copy.swaps();
        for (const Patient& p : batch) copy.push(p);
        long insertSwaps = copy.swaps() - b1;

        long b2 = queue.swaps();
        queue.bulkLoad(batch);
        long floydSwaps = queue.swaps() - b2;
        lastOp = {"bulk", floydSwaps,
                  std::to_string(n) + " patients: Floyd " + std::to_string(floydSwaps) +
                  " swaps vs " + std::to_string(insertSwaps) + " by repeated insertion"};
        reply(res);
    });

    std::cout << "==================================================\n";
    std::cout << "Smart ER Triage Server is Running!\n";
    std::cout << "Open your browser at: http://localhost:8080\n";
    std::cout << "==================================================\n";
    svr.listen("0.0.0.0", 8080);
    return 0;
}
