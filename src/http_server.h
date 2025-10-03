#pragma once

#include <string>
#include <vector>
#include <stdexcept>

#ifdef _WIN32
#  include <winsock2.h>
#  include <ws2tcpip.h>
#  pragma comment(lib, "ws2_32.lib")
#endif

class SocketInitGuard {
public:
	SocketInitGuard();
	~SocketInitGuard();
};

class HttpServer {
public:
	HttpServer(const std::string& host, unsigned short port, const std::string& rootDirectory);
	~HttpServer();

	void run();

private:
	std::string _host;
	unsigned short _port;
	std::string _rootDirectory;

	#ifdef _WIN32
	SOCKET _listenSocket = INVALID_SOCKET;
	#else
	int _listenSocket = -1;
	#endif

	void initialize();
	void cleanup();
	void bindAndListen();
	void handleClient(
		#ifdef _WIN32
		SOCKET client
		#else
		int client
		#endif
	);
	std::string buildHttpResponse(int statusCode, const std::string& statusText, const std::string& contentType, const std::string& body);
	std::string guessContentType(const std::string& path);
	bool readFileToString(const std::string& path, std::string& out);
};


