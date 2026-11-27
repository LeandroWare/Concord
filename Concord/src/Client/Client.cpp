#include <iostream>
#include "Client.h"

std::string Client::hostAddress = "127.0.0.1";

void Client::ClientFunction() {
	std::cout << "Client Function Called!" << std::endl;
}
