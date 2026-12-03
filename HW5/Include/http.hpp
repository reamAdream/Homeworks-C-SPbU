#pragma once

#include <winsock2.h>
#include <filesystem>
#include <string>

bool sendAll(SOCKET socket, const std::string& data);
bool parseRequestLine(const std::string& firstLine, std::string& path);
std::string makeRelativePath(const std::string& path);
bool isPathInsideRoot(const std::filesystem::path& root, const std::filesystem::path& file);
std::string buildResponse(const std::string& statusLine, const std::string& body, const std::string& contentType);
void handleClient(SOCKET socket, const std::filesystem::path& root);
