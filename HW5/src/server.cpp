#include "http.hpp"
#include <iostream>
#include <system_error>
#include <thread>

int main(int argc, char* argv[]) {
    if (argc != 2) return 1;

    // ПРОВЕРЯЕМ ПАПКУ САЙТА
    std::error_code error;
    auto root = std::filesystem::canonical(argv[1], error);
    if (error || !std::filesystem::is_directory(root, error)) return 1;
    WSADATA data{};
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0) return 1;

    // ЗАДАЁМ АДРЕС И ПОРТ СЕРВЕРА
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(8080);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    SOCKET listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == INVALID_SOCKET) return 1;
    if (bind(listener, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) == SOCKET_ERROR ||
        listen(listener, SOMAXCONN) == SOCKET_ERROR) {
        std::cerr << "Cannot start server: " << WSAGetLastError() << '\n';
        closesocket(listener);
        WSACleanup();
        return 1;
    }

    std::cout << "Listening on http://127.0.0.1:8080/\n";
    // ПРИНИМАЕМ ПОДКЛЮЧЕНИЯ
    while (true) {
        SOCKET client = accept(listener, nullptr, nullptr);
        if (client == INVALID_SOCKET) break;
        try {
            // ОБРАБАТЫВАЕМ КЛИЕНТА В СВОЁМ ПОТОКЕ
            std::thread(handleClient, client, root).detach();
        } catch (const std::system_error&) {
            closesocket(client);
        }
    }
    closesocket(listener);
    return 1;
}
