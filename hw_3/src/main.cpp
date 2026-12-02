#include <iostream>
#include "../third_party/httplib.h"

void print(const httplib::Request& req, httplib::Response& res) {
    std::cout << req.body << '\n';
    res.set_content("OK", "text/plain");
}

int main() {
    httplib::Server server;
    server.Post("/print", print);

    server.listen("127.0.0.1", 8080);
}