#include <httplib.h>
#include <iostream>
#include <mutex>
#include "monitor.hpp"

using namespace std;

int main() {
    httplib::Server srv;
    mutex mtx;
    Monitor monitor;
    srv.Get("/api/stats", [&](const httplib::Request&, httplib::Response& res) {
        lock_guard<mutex> lock(mtx);
        res.set_content(monitor.getStatsJson(), "application/json");
    });
    srv.set_mount_point("/", "frontend");
    cout << "http://127.0.0.1:8080" << endl;
    srv.listen("127.0.0.1", 8080);
    return 0;
}
