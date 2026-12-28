#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <nori/core/encoding.hpp>
#include <nori/resource.hpp>

#include "resource_test_helpers.hpp"

namespace
{
class path_resolution_test : public resource_test_base
{
};

TEST_F(path_resolution_test, joining_paths_resolves_file_and_property_parts)
{
    const nori::resource::path root{"test.nori"};
    const nori::resource::path child{root / "folder"};
    const nori::resource::path nested{child / "value/item"};
    const nori::resource::path relative{nori::resource::path{"folder"} / "value/item"};

    EXPECT_TRUE(child.has_file_path());
    EXPECT_EQ(child.string(), "test.nori::folder");
    EXPECT_EQ(nested.string(), "test.nori::folder/value/item");
    EXPECT_FALSE(relative.has_file_path());
    EXPECT_EQ(relative.string(), "folder/value/item");

    EXPECT_EQ((root / nori::resource::path{"other.nori"}).string(), "other.nori");
    EXPECT_EQ((nori::resource::path{} / "value").string(), "value");
}

TEST_F(path_resolution_test, path_parsing_accepts_files_that_do_not_exist)
{
    const nori::resource::path target{"missing/future.nori::folder/value"};
    EXPECT_TRUE(target.has_file_path());
    EXPECT_EQ(target.file_path(), nori::core::utf8_to_path("missing/future.nori"));
    const std::vector<std::string> expected_target_segments{"folder", "value"};
    EXPECT_EQ(path_segments(target), expected_target_segments);
    EXPECT_FALSE(std::filesystem::exists(directory_ / "missing/future.nori"));

    const std::filesystem::path filesystem_path{directory_ / "future.nori"};
    const nori::resource::path converted{filesystem_path};
    EXPECT_TRUE(converted.has_file_path());
    EXPECT_EQ(converted.file_path(), filesystem_path);
    EXPECT_EQ(nori::resource::subpath_iterator{converted}, nori::resource::subpath_iterator{});
    EXPECT_EQ(converted.string(), nori::core::path_to_utf8(filesystem_path));
    EXPECT_FALSE(std::filesystem::exists(filesystem_path));
}

TEST_F(path_resolution_test, absolute_path_of_preserves_subpaths_on_absolute_and_relative_paths)
{
    const std::filesystem::path outside{directory_.parent_path() / "other.nori"};
    const std::string subpath{"::folder/./../value.nori"};
    const nori::resource::path absolute_target{nori::core::path_to_utf8(outside) + subpath};
    const nori::resource::result<nori::resource::path> absolute{nori::resource::absolute_path_of(absolute_target)};
    ASSERT_TRUE(absolute);
    EXPECT_EQ(absolute->file_path(), bound_resource_path(outside).file_path());
    EXPECT_EQ(absolute->subpath(), absolute_target.subpath());

    const nori::resource::result<nori::resource::path> relative{
        nori::resource::absolute_path_of("local.nori" + subpath)
    };
    ASSERT_TRUE(relative);
    EXPECT_EQ(relative->file_path(), bound_resource_path(directory_ / "local.nori").file_path());
    EXPECT_EQ(relative->subpath(), absolute_target.subpath());

    const nori::resource::result<nori::resource::path> root_alias{nori::resource::absolute_path_of("local.nori::")};
    ASSERT_TRUE(root_alias);
    EXPECT_EQ(root_alias->string(), bound_resource_path(directory_ / "local.nori").string() + "::");
}

TEST_F(path_resolution_test, absolute_path_of_rejects_missing_or_invalid_file_parts)
{
    for (const std::string_view target : {"", "folder/value", "::value", "wrong.txt::value"})
    {
        const nori::resource::result<nori::resource::path> res{nori::resource::absolute_path_of(target)};
        ASSERT_FALSE(res) << target;
        EXPECT_EQ(res.error(), nori::resource::error_code::invalid_path) << target;
    }
}

TEST_F(path_resolution_test, document_and_property_paths_parse_and_resolve)
{
    const nori::resource::path literal{"old.nori"};
    EXPECT_TRUE(literal.has_file_path());
    EXPECT_EQ(literal.string(), "old.nori");
    EXPECT_EQ(literal.file_path(), nori::core::utf8_to_path("old.nori"));
    EXPECT_EQ(nori::resource::subpath_iterator{literal}, nori::resource::subpath_iterator{});

    const nori::resource::path child{"old.nori::child/value"};
    EXPECT_TRUE(child.has_file_path());
    EXPECT_EQ(child.string(), "old.nori::child/value");
    EXPECT_EQ(child.file_path(), nori::core::utf8_to_path("old.nori"));
    const std::vector<std::string> expected_child_segments{"child", "value"};
    EXPECT_EQ(path_segments(child), expected_child_segments);

    const nori::resource::path relative{"child/value"};
    EXPECT_FALSE(relative.has_file_path());
    EXPECT_TRUE(relative.file_path().empty());
    const std::vector<std::string> expected_relative_segments{"child", "value"};
    EXPECT_EQ(path_segments(relative), expected_relative_segments);

    const nori::resource::handle root{create_resource("test.nori")};
    const nori::resource::handle nested{create_resource("test.nori::hello/world")};
    std::filesystem::create_directories(directory_ / "dir.nori");
    const nori::resource::handle dotted{
        create_resource("dir.nori/test.nori::hello.value")
    };

    EXPECT_EQ(nori::resource::find("test.nori").value(), root);
    EXPECT_EQ(nori::resource::find("test.nori::hello/world").value(), nested);
    EXPECT_EQ(nori::resource::find("dir.nori/test.nori::hello.value").value(), dotted);
    EXPECT_EQ(nori::resource::name_of(dotted), "hello.value");
    EXPECT_EQ(nori::resource::path_of(nori::resource::parent_of(dotted)), bound_resource_path(directory_ / "dir.nori/test.nori"));
}

TEST_F(path_resolution_test, lookup_accepts_string_paths_and_root_aliases)
{
    const std::string root_text{"implicit.nori"};
    const std::string_view child_text{"implicit.nori::parent/child"};
    const nori::resource::handle root{create_resource(root_text)};
    const nori::resource::handle child{create_resource(child_text)};

    ASSERT_TRUE(root);
    ASSERT_TRUE(child);
    EXPECT_EQ(nori::resource::find(nori::resource::path{root_text}).value(), root);
    EXPECT_EQ(nori::resource::find(child_text).value(), child);

    const nori::resource::path relative{"parent/child"};
    EXPECT_EQ(nori::resource::find(root, relative), child);
    EXPECT_EQ(nori::resource::find(root, "parent/child"), child);
    EXPECT_EQ(nori::resource::find(root, nori::resource::path{}), root);
    EXPECT_EQ(nori::resource::find(root, "."), root);
    EXPECT_EQ(nori::resource::find("implicit.nori::"), root);
}

TEST_F(path_resolution_test, node_name_affects_unbound_and_bound_paths)
{
    const nori::resource::handle root{nori::resource::create_root()};
    const nori::resource::handle child{nori::resource::create(root, "child", std::int32_t{42}).value()};
    ASSERT_TRUE(child);
    EXPECT_EQ(nori::resource::path_of(child).string(), "child");
    ASSERT_TRUE(nori::resource::rename(child, "renamed"));
    EXPECT_EQ(nori::resource::path_of(child).string(), "renamed");
    ASSERT_TRUE(nori::resource::save_as(root, "root.nori"));
    EXPECT_EQ(nori::resource::path_of(child), bound_resource_path(directory_ / "root.nori", "renamed"));
    ASSERT_TRUE(nori::resource::rename(child, "another"));
    const nori::resource::path expected{bound_resource_path(directory_ / "root.nori", "another")};
    EXPECT_EQ(nori::resource::path_of(child), expected);
    EXPECT_EQ(nori::resource::find("root.nori::another").value(), child);
}

TEST_F(path_resolution_test, bound_paths_resolve_back_to_the_same_handles)
{
    const nori::resource::handle root{create_resource("nested/../shared.nori")};
    const nori::resource::handle value{create_resource("shared.nori::folder/value")};

    EXPECT_EQ(nori::resource::path_of(root), bound_resource_path(directory_ / "shared.nori"));
    EXPECT_EQ(nori::resource::path_of(value), bound_resource_path(directory_ / "shared.nori", "folder/value"));
    EXPECT_EQ(nori::resource::find(nori::resource::path_of(root)).value(), root);
    EXPECT_EQ(nori::resource::find(nori::resource::path_of(value)).value(), value);

    const scoped_temp_dir outside_directory{directory_.parent_path() / "nori-resource-outside"};
    const std::filesystem::path outside{outside_directory.path() / "external.nori"};
    const nori::resource::handle external{create_resource(nori::core::path_to_utf8(outside))};
    const nori::resource::handle external_value{
        create_resource(nori::core::path_to_utf8(outside) + "::value")
    };
    EXPECT_EQ(nori::resource::path_of(external), bound_resource_path(outside));
    EXPECT_EQ(nori::resource::path_of(external_value), bound_resource_path(outside, "value"));
    EXPECT_EQ(nori::resource::find(nori::resource::path_of(external_value)).value(), external_value);
}

TEST_F(path_resolution_test, relative_and_absolute_aliases_resolve_to_the_same_root)
{
    std::filesystem::create_directories(directory_ / "alias");
    const std::string absolute_path{nori::core::path_to_utf8(directory_ / "shared.nori")};

    const nori::resource::handle root{create_resource(absolute_path)};
    const nori::resource::handle value{create_resource("alias/../shared.nori::value")};
    EXPECT_EQ(nori::resource::path_of(root), bound_resource_path(directory_ / "shared.nori"));
    EXPECT_EQ(nori::resource::parent_of(value), root);
    EXPECT_EQ(nori::resource::find("shared.nori"), root);

    ASSERT_TRUE(nori::resource::set(value, std::int32_t{42}));
    const auto saved{nori::resource::save(root)};
    ASSERT_TRUE(saved) << (saved ? "" : nori::resource::to_string(saved.error()));

    nori::resource::shutdown();
    ASSERT_TRUE(nori::resource::initialize(directory_));

    const auto absolute_value{nori::resource::find(absolute_path + "::value")};
    const auto relative_value{nori::resource::find("shared.nori::value")};
    const auto alias_value{nori::resource::find("alias/../shared.nori::value")};
    ASSERT_TRUE(absolute_value) << (absolute_value ? "" : nori::resource::to_string(absolute_value.error()));
    ASSERT_TRUE(relative_value);
    ASSERT_TRUE(alias_value);
    EXPECT_EQ(*absolute_value, *relative_value);
    EXPECT_EQ(*absolute_value, *alias_value);
    EXPECT_EQ(nori::resource::path_of(nori::resource::parent_of(*absolute_value)), bound_resource_path(directory_ / "shared.nori"));
    EXPECT_EQ(nori::resource::get<std::int32_t>(*absolute_value).value(), 42);
}

TEST_F(path_resolution_test, parent_navigation_cannot_escape_root)
{
    const nori::resource::handle root{nori::resource::create_root()};
    const nori::resource::handle parent{nori::resource::create(root, "parent", nori::resource::empty).value()};
    const nori::resource::handle child{nori::resource::create(parent, "child", std::int32_t{42}).value()};
    EXPECT_EQ(nori::resource::find(child, ".."), parent);
    EXPECT_EQ(nori::resource::find(child, "../.."), root);
    EXPECT_EQ(nori::resource::find(child, "../../..").error(), nori::resource::error_code::invalid_path);
    EXPECT_EQ(nori::resource::find(root, "..").error(), nori::resource::error_code::invalid_path);
}

TEST_F(path_resolution_test, malformed_subpath_segments_report_invalid_path)
{
    const nori::resource::handle root{nori::resource::create_root()};
    const nori::resource::handle child{nori::resource::create(root, "child", nori::resource::empty).value()};
    ASSERT_TRUE(child);

    for (const auto target : {"child//missing", "child/missing.nori"})
    {
        const auto malformed{nori::resource::find(root, target)};
        ASSERT_FALSE(malformed) << target;
        EXPECT_EQ(malformed.error(), nori::resource::error_code::invalid_path) << target;
    }

    const auto missing{nori::resource::find(root, "child/missing")};
    ASSERT_FALSE(missing);
    EXPECT_EQ(missing.error(), nori::resource::error_code::not_found);
}

TEST_F(path_resolution_test, relative_lookup_resolves_dot_and_parent_segments)
{
    const nori::resource::handle root{nori::resource::create_root()};
    const nori::resource::handle child{nori::resource::create(root, "child", nori::resource::empty).value()};
    const nori::resource::handle sibling{nori::resource::create(root, "sibling", nori::resource::empty).value()};
    ASSERT_TRUE(child);
    ASSERT_TRUE(sibling);

    EXPECT_EQ(nori::resource::find(root, "./child/.."), root);
    EXPECT_EQ(nori::resource::find(root, "child/../sibling"), sibling);
    for (const auto target : {"missing/..", "missing/../child", "missing/../../..", "child/missing/.."})
    {
        const auto missing{nori::resource::find(root, target)};
        ASSERT_FALSE(missing) << target;
        EXPECT_EQ(missing.error(), nori::resource::error_code::not_found) << target;
    }

    EXPECT_EQ(nori::resource::find(child, "."), child);
    const auto detached_missing{nori::resource::find(child, "missing/../..")};
    ASSERT_FALSE(detached_missing);
    EXPECT_EQ(detached_missing.error(), nori::resource::error_code::not_found);
}

TEST_F(path_resolution_test, lazy_navigation_returns_to_parent_before_resolving_sibling)
{
    const nori::resource::handle root{nori::resource::create_root()};
    const nori::resource::handle branch{nori::resource::create(root, "branch", nori::resource::empty).value()};
    ASSERT_TRUE(nori::resource::create(branch, "left", nori::resource::empty));
    ASSERT_TRUE(nori::resource::create(branch, "right", std::int32_t{42}));
    ASSERT_TRUE(nori::resource::save_as(root, "navigation.nori"));
    ASSERT_TRUE(nori::resource::remove(root));

    EXPECT_EQ(nori::resource::get<std::int32_t>("navigation.nori::branch/left/../right"), 42);
}
} // namespace
