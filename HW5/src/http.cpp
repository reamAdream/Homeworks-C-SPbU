#include "http.hpp"

#include <algorithm>
#include <exception>
#include <fstream>
#include <iostream>
#include <sstream>

//ОТПРАВЛЯЕМ ВСЕ БАЙТЫ ЧАСТЯМИ
bool sendAll(SOCKET socket, const std::string& data) {
    std::size_t sentTotal = 0;
    while (sentTotal < data.size()) {
        std::size_t count = std::min<std::size_t>(data.size() - sentTotal, 4096);
        int sent = send(socket, data.data() + sentTotal, static_cast<int>(count), 0);
        if (sent <= 0) {
            return false;
        }
        sentTotal += sent;
    }
    return true;
}

//РАЗБИРАЕМ ПЕРВУЮ СТРОКУ ЗАПРОСА
bool parseRequestLine(const std::string& firstLine, std::string& path) {
    std::istringstream input(firstLine);
    std::string method, target, version, extra;
    // ОЖИДАЕМ РОВНО ТРИ СЛОВА: GET, ПУТЬ И ВЕРСИЮ HTTP
    if (!(input >> method >> target >> version) || (input >> extra) ||
        method != "GET" || target.front() != '/' || version != "HTTP/1.1") {
        return false;
    }
    path = target;
    return true;
}

//ПРЕВРАЩАЕМ АДРЕС ИЗ ЗАПРОСА В ПУТЬ К ФАЙЛУ
std::string makeRelativePath(const std::string& path) {
    std::string target = path.substr(0, path.find('?'));
    if (target == "/") {
        return "index.html";
    }
    return target.substr(1);
}

//ПРОВЕРЯЕМ, ЧТО ФАЙЛ ВНУТРИ КОРНЕВОЙ ПАПКИ
bool isPathInsideRoot(const std::filesystem::path& root, const std::filesystem::path& file) {
    std::filesystem::path relative = file.lexically_relative(root);
    return !relative.empty() && *relative.begin() != "..";
}

//СОБИРАЕМ СТАТУС, ЗАГОЛОВКИ И ТЕЛО HTTP-ОТВЕТА
std::string buildResponse(const std::string& statusLine, const std::string& body,
                          const std::string& contentType) {
    std::string response = statusLine;
    response += "Content-Type: " + contentType + "\r\n";
    response += "Content-Length: " + std::to_string(body.size()) + "\r\n";
    response += "Connection: close\r\n\r\n";
    response += body;
    return response;
}

//ЧИТАЕМ ФАЙЛ В БИНАРНОМ РЕЖИМЕ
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

    // ЕСЛИ ФАЙЛ НЕ ОТКРЫЛСЯ, ЦИКЛ ПРОПУСТИТСЯ И ФУНКЦИЯ ВЕРНЁТ FALSE
    std::ifstream input(file, std::ios::binary);
    body.clear();
    char buffer[4096];
    while (input) {
        input.read(buffer, sizeof(buffer));
        body.append(buffer, input.gcount());
    }
    return input.eof() && !input.bad();
}

//ЧИТАЕМ HTTP-ЗАПРОС И ОТДАЁМ ФАЙЛ ИЛИ 404
static void serveFile(SOCKET socket, const std::filesystem::path& root) {
    std::string request;
    char buffer[4096];
    //ЧИТАЕМ ДО ПУСТОЙ СТРОКИ ПОСЛЕ ЗАГОЛОВКОВ
    while (request.find("\r\n\r\n") == std::string::npos) {
        int received = recv(socket, buffer, sizeof(buffer), 0);
        if (received <= 0 || request.size() + received > 16384) {
            return;
        }
        request.append(buffer, received);
    }

    std::string target;
    std::string firstLine = request.substr(0, request.find("\r\n"));
    if (!parseRequestLine(firstLine, target)) {
        return;
    }

    std::filesystem::path relative = makeRelativePath(target);
    std::string body;
    bool found = readFile(root, relative, body);
    if (!found && !readFile(root, "404.html", body)) {
        body = "<h1>404 Not Found</h1>";
    }

    std::filesystem::path extension = relative.extension();
    bool isHtml = !found || extension == ".html" || extension == ".htm";
    std::string status = found ? "HTTP/1.1 200 OK\r\n" : "HTTP/1.1 404 Not Found\r\n";
    std::string contentType = isHtml ? "text/html; charset=utf-8" : "application/octet-stream";
    std::string response = buildResponse(status, body, contentType);
    sendAll(socket, response);
}

//ОБРАБАТЫВАЕМ КЛИЕНТА И ЗАКРЫВАЕМ ЕГО СОКЕТ
void handleClient(SOCKET socket, const std::filesystem::path& root) {
    try {
        serveFile(socket, root);
    } catch (const std::exception& error) {
        std::cerr << "Request failed: " << error.what() << '\n';
    }
    closesocket(socket);
}
