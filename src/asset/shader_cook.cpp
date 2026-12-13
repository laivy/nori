#include <array>
#include <bit>
#include <cstdlib>
#include <optional>
#include <string>
#include <utility>

#include <nori/asset/cook.hpp>
#include <nori/core/encoding.hpp>

#ifdef _WIN32
#include <Windows.h>
#include <wrl/client.h>
#else
#include <dlfcn.h>
#endif

#include <dxcapi.h>

#include "file_io.hpp"

namespace
{
class dxc_library
{
public:
    dxc_library() :
        handle_{load()}
    {
    }

    ~dxc_library()
    {
        if (handle_)
        {
#ifdef _WIN32
            FreeLibrary(handle_);
#else
            ::dlclose(handle_);
#endif
        }
    }

    dxc_library(const dxc_library&) = delete;
    dxc_library(dxc_library&&) = delete;
    dxc_library& operator=(const dxc_library&) = delete;
    dxc_library& operator=(dxc_library&&) = delete;

    DxcCreateInstanceProc create_instance() const
    {
        if (!handle_)
        {
            return nullptr;
        }
#ifdef _WIN32
        return std::bit_cast<DxcCreateInstanceProc>(GetProcAddress(handle_, "DxcCreateInstance"));
#else
        return std::bit_cast<DxcCreateInstanceProc>(::dlsym(handle_, "DxcCreateInstance"));
#endif
    }

private:
#ifdef _WIN32
    static HMODULE load()
    {
        const DWORD required{GetEnvironmentVariableW(L"NORI_DXC_PATH", nullptr, 0)};
        if (required == 0)
        {
            return LoadLibraryExW(L"dxcompiler.dll", nullptr, LOAD_LIBRARY_SEARCH_APPLICATION_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
        }

        std::wstring path(required, L'\0');
        const DWORD length{GetEnvironmentVariableW(L"NORI_DXC_PATH", path.data(), required)};
        if (length == 0 || length >= required)
        {
            return nullptr;
        }
        path.resize(length);
        if (!std::filesystem::path{path}.is_absolute())
        {
            return nullptr;
        }
        return LoadLibraryExW(path.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    }

    HMODULE handle_;
#else
    static void* load()
    {
        const char* const path{std::getenv("NORI_DXC_PATH")};
        if (path && *path)
        {
            if (!std::filesystem::path{path}.is_absolute())
            {
                return nullptr;
            }
            return ::dlopen(path, RTLD_NOW | RTLD_LOCAL);
        }
        return ::dlopen("libdxcompiler.so", RTLD_NOW | RTLD_LOCAL);
    }

    void* handle_;
#endif
};

enum class shader_stage
{
    vertex,
    pixel,
    compute
};

template <typename T>
#ifdef _WIN32
using com_ptr = Microsoft::WRL::ComPtr<T>;
#else
using com_ptr = CComPtr<T>;
#endif

template <typename T>
T* raw_pointer(const com_ptr<T>& pointer)
{
#ifdef _WIN32
    return pointer.Get();
#else
    return pointer;
#endif
}

std::wstring dxc_path(const std::filesystem::path& path)
{
#ifdef _WIN32
    return path.native();
#else
    const std::u32string wide_path{path.u32string()};
    return std::wstring{wide_path.begin(), wide_path.end()};
#endif
}

std::optional<shader_stage> classify_shader_stage(const std::filesystem::path& path)
{
    const std::string filename{nori::core::path_to_utf8(path.filename())};
    if (filename.ends_with(".vs.hlsl"))
    {
        return shader_stage::vertex;
    }
    if (filename.ends_with(".ps.hlsl"))
    {
        return shader_stage::pixel;
    }
    if (filename.ends_with(".cs.hlsl"))
    {
        return shader_stage::compute;
    }
    return std::nullopt;
}

std::wstring profile(shader_stage stage)
{
    switch (stage)
    {
    case shader_stage::vertex:
    {
        return L"vs_6_0";
    }
    case shader_stage::pixel:
    {
        return L"ps_6_0";
    }
    case shader_stage::compute:
    {
        return L"cs_6_0";
    }
    default:
        break;
    }
    return {};
}

std::string blob_string(IDxcBlobUtf8* blob)
{
    return !blob || blob->GetStringLength() == 0 ? std::string{} : std::string{blob->GetStringPointer(), blob->GetStringLength()};
}
} // namespace

namespace nori::asset
{
result<resource::binary> cook_shader(const std::filesystem::path& source_path)
{
    const std::optional<shader_stage> stage{classify_shader_stage(source_path)};
    if (!stage)
    {
        return std::unexpected{error{.code = error_code::invalid_format}};
    }

    const auto source_data{read_file(source_path)};
    if (!source_data)
    {
        return std::unexpected{source_data.error()};
    }

    const std::string source{reinterpret_cast<const char*>(source_data->data()), source_data->size()};
    std::filesystem::path include_directory{source_path.parent_path()};
    if (include_directory.empty())
    {
        include_directory = std::filesystem::current_path();
    }

    const dxc_library library;
    const DxcCreateInstanceProc create_instance{library.create_instance()};
    if (!create_instance)
    {
        return std::unexpected{error{.code = error_code::unsupported_platform, .diagnostics = "DXC library or DxcCreateInstance could not be loaded. Set NORI_DXC_PATH to an absolute library path."}};
    }

    com_ptr<IDxcUtils> utils;
    com_ptr<IDxcCompiler3> compiler;
    if (FAILED(create_instance(CLSID_DxcUtils, IID_PPV_ARGS(&utils))) || FAILED(create_instance(CLSID_DxcCompiler, IID_PPV_ARGS(&compiler))))
    {
        return std::unexpected{error{.code = error_code::unsupported_platform, .diagnostics = "DXC could not be initialized."}};
    }

    const std::wstring target{profile(*stage)};
    const std::wstring include_path{dxc_path(include_directory)};
    std::array arguments{
        L"-E",
        L"main",
        L"-T",
        target.c_str(),
        L"-HV",
        L"2021",
        L"-WX",
        L"-I",
        include_path.c_str(),
#ifndef NDEBUG
        L"-Zi",
        L"-Od",
        L"-Qembed_debug",
#else
        L"-O3",
#endif
    };

    com_ptr<IDxcIncludeHandler> include_handler;
    if (FAILED(utils->CreateDefaultIncludeHandler(&include_handler)))
    {
        return std::unexpected{error{.code = error_code::unsupported_platform, .diagnostics = "DXC include handling could not be initialized."}};
    }

    const DxcBuffer source_buffer{.Ptr = source.data(), .Size = source.size(), .Encoding = DXC_CP_UTF8};
    com_ptr<IDxcResult> compilation;
    if (FAILED(compiler->Compile(&source_buffer, arguments.data(), static_cast<UINT32>(arguments.size()), raw_pointer(include_handler), IID_PPV_ARGS(&compilation))))
    {
        return std::unexpected{error{.code = error_code::invalid_format, .diagnostics = "DXC failed to compile the source."}};
    }

    com_ptr<IDxcBlobUtf8> errors;
    compilation->GetOutput(DXC_OUT_ERRORS, IID_PPV_ARGS(&errors), nullptr);
    std::string diagnostics{blob_string(raw_pointer(errors))};
    if (HRESULT status{S_OK}; FAILED(compilation->GetStatus(&status)) || FAILED(status))
    {
        return std::unexpected{error{.code = error_code::invalid_format, .diagnostics = std::move(diagnostics)}};
    }

    com_ptr<IDxcBlob> object;
    if (FAILED(compilation->GetOutput(DXC_OUT_OBJECT, IID_PPV_ARGS(&object), nullptr)) || !object)
    {
        return std::unexpected{error{.code = error_code::invalid_format, .diagnostics = std::move(diagnostics)}};
    }

    const auto begin{static_cast<const std::byte*>(object->GetBufferPointer())};
    return resource::binary{.data = {begin, begin + object->GetBufferSize()}};
}
} // namespace nori::asset
