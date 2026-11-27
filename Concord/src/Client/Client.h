#pragma once
#include <string>

class Client {
public:
	static void ClientFunction();

	static inline void SetHostAddress(std::string ip) { hostAddress = ip; }
	static inline std::string GetHostAddress() { return hostAddress; }

	static std::string hostAddress;
};
