#include <string>
#include <utility>

#include <ShlObj.h>
#include <Windows.h>

#include <nori/core/win32.hpp>
#include <nori/platform/path.hpp>

namespace
{
nori::platform::result<std::filesystem::path> user_directory(const KNOWNFOLDERID& folder, std::string_view app_name)
{
    PWSTR base{};
    const HRESULT hr{SHGetKnownFolderPath(folder, KF_FLAG_DONT_VERIFY, nullptr, &base)};
    if (FAILED(hr))
    {
        CoTaskMemFree(base);
        return std::unexpected{nori::platform::error_code::user_directory_unavailable};
    }
    std::filesystem::path path{base};
    CoTaskMemFree(base);
    path /= nori::core::utf8_to_utf16(app_name);
    return path;
}
} // namespace

namespace nori::platform
{
result<std::filesystem::path> executable_path()
{
    std::wstring path(MAX_PATH, L'\0');
    while (true)
    {
        const DWORD length{GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()))};
        if (length == 0)
        {
            return std::unexpected{error_code::executable_path_failed};
        }
        if (length < path.size())
        {
            path.resize(length);
            return std::filesystem::path{std::move(path)};
        }
        path.resize(path.size() * 2);
    }
}

result<std::filesystem::path> user_data_directory(std::string_view app_name)
{
    return user_directory(FOLDERID_LocalAppData, app_name);
}

result<std::filesystem::path> user_config_directory(std::string_view app_name)
{
    return user_directory(FOLDERID_RoamingAppData, app_name);
}

result<std::filesystem::path> cache_directory(std::string_view app_name)
{
    auto path{user_data_directory(app_name)};
    if (path)
    {
        *path /= "cache";
    }
    return path;
}
} // namespace nori::platform
