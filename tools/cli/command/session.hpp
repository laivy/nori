#pragma once
#include <filesystem>
#include <vector>

#include <nori/resource.hpp>

#include "../protocol.hpp"

namespace nori::cli::command
{
class session
{
public:
    session() = default;
    ~session();

    session(const session&) = delete;
    session(session&&) = delete;
    session& operator=(const session&) = delete;
    session& operator=(session&&) = delete;

    resource::result<resource::handle> find(const resource::path& target) const;
    result<resource::handle> edit(const resource::path& target);
    result<resource::handle> ensure(const resource::path& target);
    void mark_modified(resource::handle target);
    result<void> remove_document(const resource::path& target);
    result<void> commit();

private:
    struct staged_document
    {
        std::filesystem::path path;
        resource::handle root;
        resource::handle original_root;
        bool modified;
    };

    result<resource::handle> stage_document(const std::filesystem::path& path, bool create_missing);

    std::vector<staged_document> documents_;
};
} // namespace nori::cli::command
