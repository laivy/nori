#include <algorithm>
#include <cassert>
#include <expected>

#ifdef _WIN32
#include <Windows.h>
#endif

#include "common.hpp"
#include "session.hpp"

namespace
{
bool matches_path(const std::filesystem::path& lhs, const std::filesystem::path& rhs)
{
#ifdef _WIN32
    return CompareStringOrdinal(lhs.c_str(), -1, rhs.c_str(), -1, TRUE) == CSTR_EQUAL;
#else
    return lhs == rhs;
#endif
}

auto find_document(auto& documents, const std::filesystem::path& path)
{
    return std::ranges::find_if(documents, [&](const auto& doc)
    {
        return matches_path(doc.path, path);
    });
}

std::unexpected<nori::cli::error> cli_error(nori::resource::error_code code)
{
    return std::unexpected{nori::cli::error{.code = nori::cli::command::to_error_code(code)}};
}
} // namespace

namespace nori::cli::command
{
session::~session()
{
    for (const staged_document& doc : documents_)
    {
        if (doc.root)
        {
            static_cast<void>(resource::remove(doc.root));
        }
    }
}

resource::result<resource::handle> session::find(const resource::path& target) const
{
    if (documents_.empty())
    {
        return resource::find(target);
    }
    const auto absolute{resource::absolute_path_of(target)};
    if (!absolute)
    {
        return std::unexpected{absolute.error()};
    }
    if (const auto doc{find_document(documents_, absolute->file_path())}; doc != documents_.end())
    {
        if (!doc->root)
        {
            return std::unexpected{resource::error_code::not_found};
        }
        return resource::find(doc->root, resource::path{absolute->subpath()});
    }
    return resource::find(*absolute);
}

result<resource::handle> session::edit(const resource::path& target)
{
    const auto absolute{resource::absolute_path_of(target)};
    if (!absolute)
    {
        return cli_error(absolute.error());
    }

    const auto staged{stage_document(absolute->file_path(), false)};
    if (!staged)
    {
        return std::unexpected{staged.error()};
    }

    const auto res{resource::find(*staged, resource::path{absolute->subpath()})};
    if (!res)
    {
        return cli_error(res.error());
    }
    return *res;
}

result<resource::handle> session::ensure(const resource::path& target)
{
    const auto absolute{resource::absolute_path_of(target)};
    if (!absolute)
    {
        return cli_error(absolute.error());
    }

    const auto staged{stage_document(absolute->file_path(), true)};
    if (!staged)
    {
        return std::unexpected{staged.error()};
    }

    return create(*staged, resource::path{absolute->subpath()});
}

void session::mark_modified(resource::handle target)
{
    const resource::handle root{resource::root_of(target)};
    const auto doc{std::ranges::find(documents_, root, &staged_document::root)};
    assert(doc != documents_.end());
    doc->modified = true;
}

result<void> session::remove_document(const resource::path& target)
{
    const auto absolute{resource::absolute_path_of(target)};
    if (!absolute)
    {
        return cli_error(absolute.error());
    }

    const std::filesystem::path path{absolute->file_path()};
    if (const auto doc{find_document(documents_, path)}; doc != documents_.end())
    {
        assert(doc->root);
        static_cast<void>(resource::remove(doc->root));
        doc->root = {};
        doc->modified = static_cast<bool>(doc->original_root);
    }
    else
    {
        const auto original{resource::find(resource::path{path})};
        if (!original)
        {
            return cli_error(original.error());
        }
        documents_.push_back({path, {}, *original, true});
    }
    return {};
}

result<resource::handle> session::stage_document(const std::filesystem::path& path, bool create_missing)
{
    if (const auto doc{find_document(documents_, path)}; doc != documents_.end())
    {
        if (!doc->root)
        {
            if (!create_missing)
            {
                return cli_error(resource::error_code::not_found);
            }
            doc->root = resource::create_root();
            doc->modified = true;
        }
        return doc->root;
    }

    const auto original{resource::find(resource::path{path})};
    if (!original)
    {
        if (!create_missing || original.error() != resource::error_code::not_found)
        {
            return cli_error(original.error());
        }
        const resource::handle staged{resource::create_root()};
        documents_.push_back({path, staged, {}, true});
        return staged;
    }

    if (const auto res{resource::load(*original)}; !res)
    {
        return cli_error(res.error());
    }
    const auto children{resource::children_of(*original)};
    if (!children)
    {
        return cli_error(children.error());
    }

    const resource::handle staged{resource::create_root()};
    for (const resource::handle child : *children)
    {
        if (const auto res{resource::copy(child, staged)}; !res)
        {
            static_cast<void>(resource::remove(staged));
            return cli_error(res.error());
        }
    }
    documents_.push_back({path, staged, *original, false});
    return staged;
}
} // namespace nori::cli::command
