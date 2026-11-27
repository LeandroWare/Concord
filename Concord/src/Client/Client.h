#pragma once
#include <string>

class Client {
public:
	static void ClientFunction();

	static inline void SetHostAddress(char ip) { hostAddress = std::to_string(ip); }
	static inline const char* GetHostAddress() { return hostAddress.c_str(); }

	static std::string hostAddress;
};
