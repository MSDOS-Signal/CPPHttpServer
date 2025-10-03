#include "http_server.h"
#include <iostream>
#include <string>

int main(int argc, char** argv) {
	std::string host = "0.0.0.0";
	unsigned short port = 8080;
	std::string rootDir = "wwwroot";

	if (argc > 1) {
		port = static_cast<unsigned short>(std::stoi(argv[1]));
	}
	if (argc > 2) {
		rootDir = argv[2];
	}

	try {
		HttpServer server(host, port, rootDir);
		std::cout << "HTTP 服务器已在端口 " << port << " 监听，静态目录 '" << rootDir << "'" << std::endl;
		server.run();
	} catch (const std::exception& ex) {
		std::cerr << "致命错误：" << ex.what() << std::endl;
		return 1;
	}
	return 0;
}


