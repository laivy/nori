#include <cstdlib>
#include <system_error>

#include <nori/platform/path.hpp>

namespace
{
nori::platform::result<std::filesystem::path> user_directory(const char* variable, const char* fallback, std::string_view app_name)
{
    if (const char* const base{std::getenv(variable)}; base && base[0] == '/')
    {
        return std::filesystem::path{base} / app_name;
    }
    const char* const home{std::getenv("HOME")};
    if (!home || home[0] != '/')
    {
        return std::unexpected{nori::platform::error_code::user_directory_unavailable};
    }
    return std::filesystem::path{home} / fallback / app_name;
}
} // namespace

namespace nori::platform
{
result<std::filesystem::path> executable_path()
{
    std::error_code error;
    std::filesystem::path path{std::filesystem::read_symlink("/proc/self/exe", error)};
    if (error || !path.is_absolute())
    {
        return std::unexpected{error_code::executable_path_failed};
    }
    return path;
}

result<std::filesystem::path> user_data_directory(std::string_view app_name)
{
    return user_directory("XDG_DATA_HOME", ".local/share", app_name);
}

result<std::filesystem::path> user_config_directory(std::string_view app_name)
{
    return user_directory("XDG_CONFIG_HOME", ".config", app_name);
}

result<std::filesystem::path> cache_directory(std::string_view app_name)
{
    return user_directory("XDG_CACHE_HOME", ".cache", app_name);
}
} // namespace nori::platform
