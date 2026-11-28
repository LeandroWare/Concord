#include <iostream>
#include "Core.h"

bool Core::clientHasNewFrame = false;

void Core::CoreFunction() {
	std::cout << "Core Function Called!!" << std::endl;
}
