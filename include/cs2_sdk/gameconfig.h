#pragma once
#include "memory_module.h"
#include <nlohmann/json.hpp>
#include <optional>
#include <span>
#include <string>
namespace cs2_sdk::gameconfig {
struct OffsetBinding
{
    int* target;
    const char* name;
};

// Builds the <plugin>/gamedata.json path.
std::string ComputePath();
// Requires a JSON object; failure leaves out unchanged.
bool LoadGamedata(const char* path, nlohmann::json& out);
bool LoadGamedata(const char* path, nlohmann::json& out, char* error, size_t maxlen);

struct ServerGamedata
{
    std::string path;
    nlohmann::json data;
    const modules::ModuleInfo& serverCode;
};

// The borrowed code view is valid until modules::Shutdown().
std::optional<ServerGamedata> LoadServerGamedata(char* error, size_t maxlen);

// Missing or non-string signatures return an empty string.
std::string FindPlatformSig(const nlohmann::json& gamedata, const std::string& name);
// Returns fallback for missing, non-integer or out-of-range offsets.
int FindPlatformOffset(const nlohmann::json& gamedata, const std::string& name, int fallback);
// Applies valid gamedata offsets, preserving other bindings.
void LoadOffsets(const nlohmann::json& gamedata, std::span<const OffsetBinding> offsets);
// Requires nonnegative offsets. Invalid bindings receive -1 and their keys are reported together.
bool LoadRequiredOffsets(const nlohmann::json& gamedata, std::span<const OffsetBinding> offsets, char* error = nullptr, size_t maxlen = 0);
// Returns the gamedata platform key: "windows" or "linux".
const char* PlatformName();
// Requires exactly one match in the supplied module view.
void* ResolveSig(const nlohmann::json& gamedata, const modules::ModuleInfo& module, const char* name, char* errorOut, size_t errorOutLen);
} // namespace cs2_sdk::gameconfig
