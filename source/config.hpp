#pragma once

namespace config {

// Maximum number of scene objects. Rebuild after changing this value.
inline constexpr int max_objects = 3;
static_assert(max_objects > 0, "max_objects must be positive");

} // namespace config
