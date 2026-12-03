#include "http.hpp"

#include <exception>
#include <fstream>
#include <iostream>
#include <sstream>

bool sendAll(SOCKET socket, const std::string& data) {
    std::size_t sentTotal = 0;
    while (sentTotal < data.size()) {
        std::size_t count = data.size() - sentTotal;
        if (count > 4096) {
            count = 4096;
        }

        int sent = send(socket, data.data() + sentTotal, static_cast<int>(count), 0);
        if (sent <= 0) {
            return false;
        }
        sentTotal += sent;
    }
    return true;
}

bool parseRequestLine(const std::string& firstLine, std::string& path) {
    std::istringstream input(firstLine);
    std::string method;
    std::string target;
    std::string version;
    if (!(input >> method >> target >> version)) {
        return false;
    }
    if (method != "GET" || target.front() != '/' || version != "HTTP/1.1") {
        return false;
    }

    std::string extra;
    if (input >> extra) {
        return false;
    }
    path = target;
    return true;
}

std::string makeRelativePath(const std::string& path) {
    std::string target = path.substr(0, path.find('?'));
    if (target == "/") {
        return "index.html";
    }
    return target.substr(1);
}

bool isPathInsideRoot(const std::filesystem::path& root, const std::filesystem::path& file) {
    std::filesystem::path relative = file.lexically_relative(root);
    if (relative.empty()) {
        return false;
    }
    return *relative.begin() != "..";
}

std::string buildResponse(const std::string& statusLine, const std::string& body,
                          const std::string& contentType) {
    std::string response = statusLine;
    response += "Content-Type: " + contentType + "\r\n";
    response += "Content-Length: " + std::to_string(body.size()) + "\r\n";
    response += "Connection: close\r\n\r\n";
    response += body;
    return response;
}

static bool readFile(const std::filesystem::path& root, const std::filesystem::path& relative,
                     std::string& body) {
    if (relative.has_root_path()) {
        return false;
    }

    std::error_code error;
    std::filesystem::path file = std::filesystem::weakly_canonical(root / relative, error);
    if (error || !isPathInsideRoot(root, file) || !std::filesystem::is_regular_file(file, error)) {
        return false;
    }

    std::ifstream input(file, std::ios::binary);
    if (!input) {
        return false;
    }

    body.clear();
    char buffer[4096];
    while (input) {
        input.read(buffer, sizeof(buffer));
        body.append(buffer, input.gcount());
    }
    return input.eof() && !input.bad();
}

static void serveFile(SOCKET socket, const std::filesystem::path& root) {
    std::string request;
    char buffer[4096];
    // The empty line marks the end of the headers.
    while (request.find("\r\n\r\n") == std::string::npos) {
        int received = recv(socket, buffer, sizeof(buffer), 0);
        if (received <= 0) {
            return;
        }
        request.append(buffer, received);
        if (request.size() > 16384) {
            return;
        }
    }

    std::string target;
    std::string firstLine = request.substr(0, request.find("\r\n"));
    if (!parseRequestLine(firstLine, target)) {
        return;
    }

    std::filesystem::path relative = makeRelativePath(target);
    std::string status = "HTTP/1.1 200 OK\r\n";
    std::string contentType = "text/html; charset=utf-8";
    std::string body;
    if (readFile(root, relative, body)) {
        std::filesystem::path extension = relative.extension();
        if (extension != ".html" && extension != ".htm") {
            contentType = "application/octet-stream";
        }
    } else {
        status = "HTTP/1.1 404 Not Found\r\n";
        if (!readFile(root, "404.html", body)) {
            body = "<h1>404 Not Found</h1>";
        }
    }

    std::string response = buildResponse(status, body, contentType);
    sendAll(socket, response);
}

void handleClient(SOCKET socket, const std::filesystem::path& root) {
    try {
        serveFile(socket, root);
    } catch (const std::exception& error) {
        std::cerr << "Request failed: " << error.what() << '\n';
    }
    closesocket(socket);
}
