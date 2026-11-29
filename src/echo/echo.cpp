#include <echo.hpp>

#include <pipewire/pipewire.h>

namespace echo {

void init()
{
    pw_init(nullptr, nullptr);
}

} // namespace echo
