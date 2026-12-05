#include "../third_party/httplib.h"

#include <fstream>
#include <iostream>
#include <string>

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "Usage: client <file>\n";
        return 1;
    }

    std::ifstream file(argv[1], std::ios::binary);
    if (!file) {
        std::cerr << "Cannot open file: " << argv[1] << '\n';
        return 1;
    }

    std::string content;
    char buffer[8192];
    while (file.read(buffer, sizeof(buffer))) {
        content.append(buffer, sizeof(buffer));
    }
    if (file.bad() || !file.eof()) {
        std::cerr << "Cannot read file: " << argv[1] << '\n';
        return 1;
    }
    content.append(buffer, file.gcount());

    httplib::Client gateway("127.0.0.1", 8080);
    auto reply = gateway.Post("/submit", content, "application/octet-stream");
    if (!reply) {
        std::cerr << "Gateway request failed: " << httplib::to_string(reply.error()) << '\n';
        return 1;
    }
    if (reply->status != 201) {
        std::cerr << "Upload failed (HTTP " << reply->status << "): " << reply->body << '\n';
        return 1;
    }

    std::cout << reply->body << '\n';
}
