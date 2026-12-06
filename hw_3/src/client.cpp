#include "../includes/submission.h"
#include "../third_party/httplib.h"

#include <fstream>
#include <iostream>
#include <string>

int main(int argc, char** argv) {
    if (argc != 4) {
        std::cerr << "Usage: client <file> <student_id> <assignment_id>\n";
        return 1;
    }

    if (!valid_submission_id(argv[2]) || !valid_submission_id(argv[3])) {
        std::cerr << "IDs must use 1-64 letters (A-Z, a-z), digits, underscores or hyphens\n";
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
    httplib::Headers headers{{"X-Student-Id", argv[2]}, {"X-Assignment-Id", argv[3]}};
    auto reply = gateway.Post("/submit", headers, content, "application/octet-stream");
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
