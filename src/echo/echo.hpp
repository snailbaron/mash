#pragma once

#include <cstddef>
#include <vector>

namespace echo {

void init();

void loadSound(std::vector<std::byte>&& bytes);

} // namespace echo
