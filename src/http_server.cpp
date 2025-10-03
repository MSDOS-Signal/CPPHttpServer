#include "http_server.h"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <iostream>
#include <algorithm>

namespace fs = std::filesystem;

static std::string urlDecode(const std::string& s) {
	std::string out;
	out.reserve(s.size());
	for (size_t i = 0; i < s.size(); ++i) {
		if (s[i] == '%' && i + 2 < s.size()) {
			char hex[3] = { s[i+1], s[i+2], 0 };
			char* endptr = nullptr;
			long val = strtol(hex, &endptr, 16);
			if (*endptr == 0) {
				out.push_back(static_cast<char>(val));
				i += 2;
			} else {
				out.push_back(s[i]);
			}
		} else if (s[i] == '+') {
			out.push_back(' ');
		} else {
			out.push_back(s[i]);
		}
	}
	return out;
}

SocketInitGuard::SocketInitGuard() {
#ifdef _WIN32
	WSADATA wsaData;
	int result = WSAStartup(MAKEWORD(2,2), &wsaData);
    if (result != 0) {
        throw std::runtime_error("WSAStartup 初始化失败");
    }
#endif
}

SocketInitGuard::~SocketInitGuard() {
#ifdef _WIN32
	WSACleanup();
#endif
}

HttpServer::HttpServer(const std::string& host, unsigned short port, const std::string& rootDirectory)
	: _host(host), _port(port), _rootDirectory(rootDirectory) {
	initialize();
}

HttpServer::~HttpServer() {
	cleanup();
}

void HttpServer::initialize() {
	static SocketInitGuard guard;
	(void)guard;
}

void HttpServer::cleanup() {
#ifdef _WIN32
	if (_listenSocket != INVALID_SOCKET) {
		closesocket(_listenSocket);
		_listenSocket = INVALID_SOCKET;
	}
#endif
}

void HttpServer::bindAndListen() {
#ifdef _WIN32
	addrinfo hints{};
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_STREAM;
	hints.ai_protocol = IPPROTO_TCP;
	hints.ai_flags = AI_PASSIVE;

	addrinfo* result = nullptr;
	char portStr[16];
	sprintf_s(portStr, "%hu", _port);
    int rc = getaddrinfo(nullptr, portStr, &hints, &result);
    if (rc != 0) {
        throw std::runtime_error("getaddrinfo 解析失败");
    }

	SOCKET listenSocket = socket(result->ai_family, result->ai_socktype, result->ai_protocol);
    if (listenSocket == INVALID_SOCKET) {
        freeaddrinfo(result);
        throw std::runtime_error("socket 创建失败");
    }

	int opt = 1;
	setsockopt(listenSocket, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt));

    if (bind(listenSocket, result->ai_addr, (int)result->ai_addrlen) == SOCKET_ERROR) {
		int err = WSAGetLastError();
		freeaddrinfo(result);
		closesocket(listenSocket);
        throw std::runtime_error("绑定失败: " + std::to_string(err));
	}
	freeaddrinfo(result);

    if (listen(listenSocket, SOMAXCONN) == SOCKET_ERROR) {
		int err = WSAGetLastError();
		closesocket(listenSocket);
        throw std::runtime_error("监听失败: " + std::to_string(err));
	}

	_listenSocket = listenSocket;
#endif
}

static std::string readAllFromSocket(
	#ifdef _WIN32
	SOCKET s
	#else
	int s
	#endif
) {
	std::string data;
	char buf[4096];
	int bytes = 0;
	do {
		bytes = recv(s, buf, sizeof(buf), 0);
		if (bytes > 0) {
			data.append(buf, buf + bytes);
		}
	} while (bytes > 0 && data.find("\r\n\r\n") == std::string::npos);
	return data;
}

void HttpServer::handleClient(
	#ifdef _WIN32
	SOCKET client
	#else
	int client
	#endif
) {
	std::string req = readAllFromSocket(client);
	std::istringstream iss(req);
	std::string method, target, version;
	iss >> method >> target >> version;

    if (method != "GET") {
        std::string body = "<h1>405 方法不被允许</h1>";
        std::string resp = buildHttpResponse(405, "方法不被允许", "text/html; charset=utf-8", body);
		send(client, resp.c_str(), (int)resp.size(), 0);
#ifdef _WIN32
		closesocket(client);
#endif
		return;
	}

	std::string path = target;
	if (path.empty() || path[0] != '/') path = "/" + path;
	path = urlDecode(path);
	if (path == "/") path = "/index.html";

    // 防止路径穿越
	if (path.find("..") != std::string::npos) {
        std::string body = "<h1>400 错误请求</h1>";
        std::string resp = buildHttpResponse(400, "错误请求", "text/html; charset=utf-8", body);
		send(client, resp.c_str(), (int)resp.size(), 0);
#ifdef _WIN32
		closesocket(client);
#endif
		return;
	}

	fs::path full = fs::path(_rootDirectory) / fs::path(path.substr(1));

	std::string body;
    if (!readFileToString(full.string(), body)) {
        std::string notFound = "<h1>404 未找到</h1>";
        std::string resp = buildHttpResponse(404, "未找到", "text/html; charset=utf-8", notFound);
		send(client, resp.c_str(), (int)resp.size(), 0);
#ifdef _WIN32
		closesocket(client);
#endif
		return;
	}

	std::string contentType = guessContentType(full.string());
    std::string resp = buildHttpResponse(200, "成功", contentType, body);
	send(client, resp.c_str(), (int)resp.size(), 0);

#ifdef _WIN32
	closesocket(client);
#endif
}

std::string HttpServer::buildHttpResponse(int statusCode, const std::string& statusText, const std::string& contentType, const std::string& body) {
	std::ostringstream oss;
	oss << "HTTP/1.1 " << statusCode << " " << statusText << "\r\n";
	oss << "Content-Type: " << contentType << "\r\n";
	oss << "Content-Length: " << body.size() << "\r\n";
	oss << "Connection: close\r\n";
	oss << "Server: SimpleHttpServerCpp/0.1\r\n\r\n";
	oss << body;
	return oss.str();
}

static bool endsWith(const std::string& s, const std::string& suffix) {
    if (s.size() < suffix.size()) return false;
    return std::equal(suffix.rbegin(), suffix.rend(), s.rbegin());
}

std::string HttpServer::guessContentType(const std::string& path) {
    std::string lower = path;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c){return (char)std::tolower(c);});
    if (endsWith(lower, ".html") || endsWith(lower, ".htm")) return "text/html; charset=utf-8";
    if (endsWith(lower, ".css")) return "text/css; charset=utf-8";
    if (endsWith(lower, ".js")) return "application/javascript; charset=utf-8";
    if (endsWith(lower, ".json")) return "application/json; charset=utf-8";
    if (endsWith(lower, ".png")) return "image/png";
    if (endsWith(lower, ".jpg") || endsWith(lower, ".jpeg")) return "image/jpeg";
    if (endsWith(lower, ".gif")) return "image/gif";
    if (endsWith(lower, ".svg")) return "image/svg+xml";
    if (endsWith(lower, ".ico")) return "image/x-icon";
    return "application/octet-stream";
}

bool HttpServer::readFileToString(const std::string& path, std::string& out) {
	std::ifstream ifs(path, std::ios::binary);
	if (!ifs) return false;
	std::ostringstream ss;
	ss << ifs.rdbuf();
	out = ss.str();
	return true;
}

void HttpServer::run() {
	bindAndListen();
	while (true) {
#ifdef _WIN32
		SOCKET client = accept(_listenSocket, nullptr, nullptr);
    if (client == INVALID_SOCKET) {
			int err = WSAGetLastError();
        std::cerr << "accept 接收失败: " << err << std::endl;
			continue;
		}
		handleClient(client);
#endif
	}
}


