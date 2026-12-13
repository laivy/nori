#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <format>
#include <optional>
#include <ranges>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

#include <nori/core/encoding.hpp>

#include "common.hpp"
#include "session.hpp"

namespace
{
class temporary_file
{
public:
    explicit temporary_file(std::filesystem::path path);
    ~temporary_file();

    temporary_file(const temporary_file&) = delete;
    temporary_file(temporary_file&& other) noexcept;
    temporary_file& operator=(const temporary_file&) = delete;
    temporary_file& operator=(temporary_file&&) = delete;

    const std::filesystem::path& path() const noexcept;
    void release() noexcept;

private:
    std::filesystem::path path_;
};

class created_directories
{
public:
    ~created_directories();

    bool ensure(const std::filesystem::path& directory);
    void accept() noexcept;

private:
    std::vector<std::filesystem::path> created_;
};

class file_update
{
public:
    explicit file_update(std::filesystem::path destination);

    bool apply_replace(temporary_file& source);
    bool apply_remove();
    bool restore();
    void accept() noexcept;

    const std::filesystem::path& backup_path() const noexcept;

private:
    bool backup_existing(bool require_writable);

    std::filesystem::path destination_;
    std::filesystem::path backup_;
    bool installed_;
};

std::filesystem::path make_unique_sibling_path(const std::filesystem::path& destination, std::string_view suffix)
{
    static std::atomic<std::uint64_t> counter{0};
    return destination.parent_path() / std::format("nori-cli-{}-{}{}", std::chrono::steady_clock::now().time_since_epoch().count(), counter.fetch_add(1, std::memory_order_relaxed), suffix);
}

temporary_file::temporary_file(std::filesystem::path path) :
    path_{std::move(path)}
{
}

temporary_file::~temporary_file()
{
    if (!path_.empty())
    {
        std::error_code ec;
        std::filesystem::remove(path_, ec);
    }
}

temporary_file::temporary_file(temporary_file&& other) noexcept :
    path_{std::exchange(other.path_, {})}
{
}

const std::filesystem::path& temporary_file::path() const noexcept
{
    return path_;
}

void temporary_file::release() noexcept
{
    path_.clear();
}

created_directories::~created_directories()
{
    for (const auto& path : created_ | std::views::reverse)
    {
        std::error_code ec;
        std::filesystem::remove(path, ec);
    }
}

bool created_directories::ensure(const std::filesystem::path& directory)
{
    if (directory.empty())
    {
        return true;
    }

    std::vector<std::filesystem::path> missing;
    std::error_code ec;
    for (std::filesystem::path path{directory}; !std::filesystem::exists(path, ec); path = path.parent_path())
    {
        if (ec || path.empty() || path == path.parent_path())
        {
            return false;
        }
        missing.push_back(path);
    }
    if (ec)
    {
        return false;
    }
    for (const auto& path : missing | std::views::reverse)
    {
        if (std::filesystem::create_directory(path, ec))
        {
            created_.push_back(path);
        }
        else if (ec)
        {
            return false;
        }
    }
    return true;
}

void created_directories::accept() noexcept
{
    created_.clear();
}

file_update::file_update(std::filesystem::path destination) :
    destination_{std::move(destination)},
    installed_{false}
{
}

bool file_update::apply_replace(temporary_file& source)
{
    if (!backup_existing(true))
    {
        return false;
    }
    std::error_code ec;
    std::filesystem::rename(source.path(), destination_, ec);
    if (ec)
    {
        return false;
    }
    source.release();
    installed_ = true;
    return true;
}

bool file_update::apply_remove()
{
#ifdef _WIN32
    constexpr bool require_writable{true};
#else
    constexpr bool require_writable{false};
#endif
    return backup_existing(require_writable);
}

bool file_update::restore()
{
    std::error_code ec;
    if (installed_)
    {
        std::filesystem::remove(destination_, ec);
        if (ec)
        {
            return false;
        }
        installed_ = false;
    }
    if (!backup_.empty())
    {
        std::filesystem::rename(backup_, destination_, ec);
        if (ec)
        {
            return false;
        }
        backup_.clear();
    }
    return true;
}

void file_update::accept() noexcept
{
    if (!backup_.empty())
    {
        std::error_code ec;
        std::filesystem::remove(backup_, ec);
        backup_.clear();
    }
}

const std::filesystem::path& file_update::backup_path() const noexcept
{
    return backup_;
}

bool file_update::backup_existing(bool require_writable)
{
    std::error_code ec;
    const std::filesystem::file_status status{std::filesystem::status(destination_, ec)};
    if (status.type() == std::filesystem::file_type::not_found)
    {
        return true;
    }

    constexpr std::filesystem::perms writable{
        std::filesystem::perms::owner_write | std::filesystem::perms::group_write | std::filesystem::perms::others_write
    };
    if (ec || !std::filesystem::is_regular_file(status) || (require_writable && (status.permissions() & writable) == std::filesystem::perms::none))
    {
        return false;
    }

    const std::filesystem::path backup{make_unique_sibling_path(destination_, ".bak")};
    if (std::filesystem::exists(backup, ec) || ec)
    {
        return false;
    }
    std::filesystem::rename(destination_, backup, ec);
    if (ec)
    {
        return false;
    }
    backup_ = backup;
    return true;
}

nori::cli::error file_error(nori::cli::error_code code, const std::filesystem::path& path)
{
    return {.code = code, .data = {{"file", nori::core::path_to_utf8(path)}}};
}
} // namespace

namespace nori::cli::command
{
result<void> session::commit()
{
    struct prepared_file
    {
        const staged_document& document;
        file_update update;
        std::optional<temporary_file> content;
    };

    created_directories directories;
    std::vector<prepared_file> prepared;
    prepared.reserve(documents_.size());

    for (const staged_document& doc : documents_)
    {
        if (!doc.modified)
        {
            continue;
        }

        prepared_file& file{prepared.emplace_back(doc, file_update{doc.path}, std::nullopt)};
        if (!doc.root)
        {
            continue;
        }
        if (!directories.ensure(doc.path.parent_path()))
        {
            return std::unexpected{file_error(error_code::io_error, doc.path)};
        }

        file.content.emplace(make_unique_sibling_path(doc.path, ".tmp.nori"));
        if (const auto res{resource::save_as(doc.root, file.content->path())}; !res)
        {
            return std::unexpected{file_error(to_error_code(res.error()), doc.path)};
        }
    }

    std::unordered_set<resource::handle> unloaded;
    const auto release_original = [&](resource::handle root)
    {
        if (root && unloaded.insert(root).second)
        {
            static_cast<void>(resource::unload(root));
        }
    };

    for (auto it{prepared.begin()}; it != prepared.end(); ++it)
    {
        const bool applied{it->content ? it->update.apply_replace(*it->content) : it->update.apply_remove()};
        if (!applied)
        {
            error failure{file_error(error_code::io_error, it->document.path)};
            for (auto& attempted : std::ranges::subrange{prepared.begin(), it + 1} | std::views::reverse)
            {
                if (!attempted.update.restore())
                {
                    release_original(attempted.document.original_root);
                    failure.code = error_code::partial_failure;
                    nlohmann::ordered_json entry{{"file", core::path_to_utf8(attempted.document.path)}};
                    if (!attempted.update.backup_path().empty())
                    {
                        entry["backup"] = core::path_to_utf8(attempted.update.backup_path());
                    }
                    failure.data["recovery"].push_back(std::move(entry));
                }
            }
            return std::unexpected{std::move(failure)};
        }
    }

    directories.accept();
    for (auto& file : prepared)
    {
        file.update.accept();
        release_original(file.document.original_root);
    }
    return {};
}
} // namespace nori::cli::command
