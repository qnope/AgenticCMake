#pragma once

// vcpkg/ works on the text of vcpkg.json with free functions and uses no Qt
// class; its only type is the port of a Qt module.
namespace vcpkg {
struct QtPort;
} // namespace vcpkg
