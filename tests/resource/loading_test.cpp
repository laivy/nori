#include <algorithm>
#include <array>
#include <barrier>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <ostream>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <nori/resource.hpp>

#include "resource_test_helpers.hpp"

namespace
{
class loading_test : public resource_test_base
{
};

TEST_F(loading_test, empty_document_reopens_without_children)
{
    const nori::resource::handle root{create_resource("empty-root.nori")};
    ASSERT_TRUE(nori::resource::load(root));
    ASSERT_TRUE(nori::resource::save(root));

    nori::resource::shutdown();
    ASSERT_TRUE(nori::resource::initialize(directory_));

    const auto reloaded{nori::resource::find("empty-root.nori")};
    ASSERT_TRUE(reloaded);
    EXPECT_TRUE(children_of_or_fail(*reloaded).empty());
}

TEST_F(loading_test, document_unload_allows_reopen)
{
    const nori::resource::handle source{nori::resource::create_root()};
    const nori::resource::handle first{nori::resource::create(source, "first", "saved").value()};
    const nori::resource::handle second{nori::resource::create(source, "second", nori::resource::empty).value()};
    ASSERT_TRUE(first);
    ASSERT_TRUE(second);
    ASSERT_TRUE(nori::resource::save_as(source, "tree.nori"));
    ASSERT_TRUE(nori::resource::remove(source));

    const nori::resource::handle loaded{nori::resource::find("tree.nori").value()};
    const std::vector<nori::resource::handle> children{children_of_or_fail(loaded)};
    ASSERT_EQ(children.size(), 2);
    EXPECT_EQ(nori::resource::name_of(children.front()), "first");
    EXPECT_EQ(nori::resource::name_of(children.back()), "second");
    ASSERT_TRUE(nori::resource::unload(loaded));
    const nori::resource::handle reloaded_root{nori::resource::find("tree.nori").value()};
    ASSERT_NE(reloaded_root, loaded);
    ASSERT_TRUE(nori::resource::load(reloaded_root));
    const std::vector<nori::resource::handle> reloaded{children_of_or_fail(reloaded_root)};
    ASSERT_EQ(reloaded.size(), 2);
    EXPECT_NE(reloaded.front(), children.front());
    EXPECT_EQ(nori::resource::get<std::string>(reloaded.front()).value(), "saved");
}

TEST_F(loading_test, document_unload_invalidates_all_handles)
{
    const nori::resource::handle document{nori::resource::create_root()};
    const nori::resource::handle child{nori::resource::create(document, "child", std::int32_t{7}).value()};
    ASSERT_TRUE(child);
    ASSERT_TRUE(nori::resource::save_as(document, "unload-root.nori"));
    ASSERT_TRUE(nori::resource::unload(document));
    const nori::resource::handle loaded{nori::resource::find("unload-root.nori").value()};
    const nori::resource::handle loaded_child{nori::resource::find(loaded, "child").value()};
    EXPECT_NE(loaded, document);
    EXPECT_NE(loaded_child, child);
    EXPECT_EQ(nori::resource::get<std::int32_t>(loaded_child).value(), 7);
    const nori::resource::handle created{nori::resource::create_root()};
    ASSERT_TRUE(nori::resource::remove(created));
}

TEST_F(loading_test, lazy_lookup_reuses_ancestor_handles)
{
    const nori::resource::handle source{nori::resource::create_root()};
    const nori::resource::handle branch{nori::resource::create(source, "branch", nori::resource::empty).value()};
    const nori::resource::handle value{nori::resource::create(branch, "value", std::int32_t{42}).value()};
    ASSERT_TRUE(branch);
    ASSERT_TRUE(value);
    ASSERT_TRUE(nori::resource::save_as(source, "tree.nori"));
    ASSERT_TRUE(nori::resource::remove(source));

    const nori::resource::handle loaded_value{nori::resource::find("tree.nori::branch/value").value()};
    const nori::resource::handle loaded_branch{
        nori::resource::parent_of(loaded_value)
    };
    const nori::resource::handle root{nori::resource::parent_of(loaded_branch)};
    EXPECT_EQ(nori::resource::find(root, "branch").value(), loaded_branch);
    EXPECT_EQ(nori::resource::find(loaded_branch, "value").value(), loaded_value);
    ASSERT_TRUE(nori::resource::unload(loaded_value));
    EXPECT_EQ(nori::resource::find(loaded_value, nori::resource::path{}).value(), loaded_value);
    EXPECT_EQ(nori::resource::get<std::int32_t>(loaded_value).value(), 42);
    EXPECT_FALSE(nori::resource::find(root, "branch/branch"));
}

TEST_F(loading_test, lazy_lookup_resolves_parent_segments)
{
    const nori::resource::handle root{create_resource("lazy-dotdot.nori")};
    const nori::resource::handle child{create_resource("lazy-dotdot.nori::child")};
    const nori::resource::handle nested{create_resource("lazy-dotdot.nori::child/nested")};
    const nori::resource::handle sibling{create_resource("lazy-dotdot.nori::sibling")};
    ASSERT_TRUE(nori::resource::set(child, std::string_view{"child"}));
    ASSERT_TRUE(nori::resource::set(nested, std::int32_t{42}));
    ASSERT_TRUE(nori::resource::set(sibling, std::string_view{"sibling"}));
    ASSERT_TRUE(nori::resource::save_as(root, directory_ / "lazy-dotdot.nori"));

    nori::resource::shutdown();
    ASSERT_TRUE(nori::resource::initialize(directory_));

    const auto fresh_missing{nori::resource::find("lazy-dotdot.nori::child/missing/../..")};
    ASSERT_FALSE(fresh_missing);
    EXPECT_EQ(fresh_missing.error(), nori::resource::error_code::not_found);

    const auto fresh_parent{nori::resource::find("lazy-dotdot.nori::child/./nested/../..")};
    ASSERT_TRUE(fresh_parent);
    const auto loaded_root{nori::resource::find("lazy-dotdot.nori")};
    ASSERT_TRUE(loaded_root);
    EXPECT_EQ(*fresh_parent, *loaded_root);

    const auto loaded_sibling{nori::resource::find(*loaded_root, "sibling")};
    ASSERT_TRUE(loaded_sibling);
    EXPECT_EQ(nori::resource::find(*loaded_root, "child/nested/../../sibling"), loaded_sibling);

    const auto loaded_child{nori::resource::find(*loaded_root, "child/nested/..")};
    ASSERT_TRUE(loaded_child);
    EXPECT_EQ(nori::resource::find(*loaded_root, "child"), loaded_child);
    EXPECT_EQ(nori::resource::find(*loaded_root, "child/../child"), loaded_child);

    const auto partial_missing{nori::resource::find(*loaded_child, "missing/..")};
    ASSERT_FALSE(partial_missing);
    EXPECT_EQ(partial_missing.error(), nori::resource::error_code::not_found);

    EXPECT_EQ(nori::resource::find(*loaded_child, "../sibling"), loaded_sibling);
    EXPECT_EQ(nori::resource::get<std::string>(*loaded_sibling).value(), "sibling");

    ASSERT_TRUE(nori::resource::load(*loaded_root));
    const auto materialized_missing{nori::resource::find(*loaded_child, "missing/..")};
    ASSERT_FALSE(materialized_missing);
    EXPECT_EQ(materialized_missing.error(), nori::resource::error_code::not_found);
    EXPECT_EQ(nori::resource::find(*loaded_root, "child/nested/../../sibling"), loaded_sibling);
}

TEST_F(loading_test, lazy_lookup_preserves_saved_sibling_order)
{
    const nori::resource::handle root{create_resource("lazy.nori")};
    const nori::resource::handle top_first{create_resource("lazy.nori::top_first")};
    const nori::resource::handle parent{create_resource("lazy.nori::parent")};
    const nori::resource::handle top_last{create_resource("lazy.nori::top_last")};
    const nori::resource::handle first{create_resource("lazy.nori::parent/first")};
    const nori::resource::handle second{create_resource("lazy.nori::parent/second")};
    const nori::resource::handle third{create_resource("lazy.nori::parent/third")};
    ASSERT_TRUE(nori::resource::set(top_first, std::string{"top_first"}));
    ASSERT_TRUE(nori::resource::set(parent, std::int32_t{7}));
    ASSERT_TRUE(nori::resource::set(top_last, std::string{"top_last"}));
    ASSERT_TRUE(nori::resource::set(first, std::string{"first"}));
    ASSERT_TRUE(nori::resource::set(second, std::string{"second"}));
    ASSERT_TRUE(nori::resource::set(third, std::string{"third"}));
    ASSERT_TRUE(nori::resource::save_as(root, directory_ / "lazy.nori"));

    nori::resource::shutdown();
    ASSERT_TRUE(nori::resource::initialize(directory_));

    const auto loaded_second{nori::resource::find("lazy.nori::parent/second")};
    ASSERT_TRUE(loaded_second);
    EXPECT_EQ(nori::resource::get<std::string>(*loaded_second).value(), "second");

    const nori::resource::handle placeholder_parent{nori::resource::parent_of(*loaded_second)};
    const auto loaded_parent{nori::resource::find("lazy.nori::parent")};
    ASSERT_TRUE(loaded_parent);
    EXPECT_EQ(*loaded_parent, placeholder_parent);
    EXPECT_EQ(nori::resource::get<std::int32_t>(*loaded_parent).value(), 7);

    const std::vector<nori::resource::handle> loaded_children{children_of_or_fail(*loaded_parent)};
    ASSERT_EQ(loaded_children.size(), 3);
    EXPECT_EQ(nori::resource::name_of(loaded_children[0]), "first");
    EXPECT_EQ(nori::resource::name_of(loaded_children[1]), "second");
    EXPECT_EQ(nori::resource::name_of(loaded_children[2]), "third");

    const auto loaded_root{nori::resource::find("lazy.nori")};
    ASSERT_TRUE(loaded_root);
    const std::vector<nori::resource::handle> top_level{children_of_or_fail(*loaded_root)};
    ASSERT_EQ(top_level.size(), 3);
    EXPECT_EQ(nori::resource::name_of(top_level[0]), "top_first");
    EXPECT_EQ(nori::resource::name_of(top_level[1]), "parent");
    EXPECT_EQ(nori::resource::name_of(top_level[2]), "top_last");
}

TEST_F(loading_test, documents_in_different_directories_keep_distinct_roots)
{
    std::filesystem::create_directories(directory_ / "first");
    std::filesystem::create_directories(directory_ / "second");
    const nori::resource::handle first{nori::resource::create_root()};
    const nori::resource::handle second{nori::resource::create_root()};
    const nori::resource::handle first_value{nori::resource::create(first, "value", std::int32_t{1}).value()};
    const nori::resource::handle second_value{nori::resource::create(second, "value", std::int32_t{2}).value()};
    ASSERT_TRUE(first);
    ASSERT_TRUE(second);
    ASSERT_TRUE(first_value);
    ASSERT_TRUE(second_value);
    ASSERT_TRUE(nori::resource::save_as(first, "first/shared.nori"));
    ASSERT_TRUE(nori::resource::save_as(second, "second/shared.nori"));
    nori::resource::shutdown();
    ASSERT_TRUE(nori::resource::initialize(directory_));

    const auto loaded_first{nori::resource::find("first/shared.nori")};
    const auto loaded_second{nori::resource::find("second/shared.nori")};
    ASSERT_TRUE(loaded_first);
    ASSERT_TRUE(loaded_second);
    EXPECT_NE(*loaded_first, *loaded_second);
    EXPECT_FALSE(nori::resource::parent_of(*loaded_first));
    EXPECT_FALSE(nori::resource::parent_of(*loaded_second));
    EXPECT_EQ(nori::resource::path_of(*loaded_first), bound_resource_path(directory_ / "first/shared.nori"));
    EXPECT_EQ(nori::resource::path_of(*loaded_second), bound_resource_path(directory_ / "second/shared.nori"));
    EXPECT_EQ(nori::resource::get<std::int32_t>(*loaded_first, "value").value(), 1);
    EXPECT_EQ(nori::resource::get<std::int32_t>(*loaded_second, "value").value(), 2);
    EXPECT_EQ(nori::resource::find("first/../first/shared.nori").value(), *loaded_first);
    EXPECT_EQ(nori::resource::find("second/../second/shared.nori").value(), *loaded_second);
}

TEST_F(loading_test, queries_do_not_decode_descendants)
{
    const nori::resource::handle document{nori::resource::create_root()};
    const nori::resource::handle parent{nori::resource::create(document, "parent", std::int32_t{7}).value()};
    const nori::resource::handle child{nori::resource::create(parent, "broken", nori::resource::image{nori::resource::image_format::rgba8_unorm, 1, 1, 1, std::vector<std::byte>(4)}).value()};
    ASSERT_TRUE(parent);
    ASSERT_TRUE(child);
    ASSERT_TRUE(nori::resource::save_as(document, "lazy-value.nori"));
    nori::resource::shutdown();
    const std::filesystem::path file{directory_ / "lazy-value.nori"};
    std::filesystem::resize_file(file, std::filesystem::file_size(file) - 1);
    ASSERT_TRUE(nori::resource::initialize(directory_));
    const auto loaded{nori::resource::find("lazy-value.nori::parent")};
    ASSERT_TRUE(loaded) << (loaded ? "" : nori::resource::to_string(loaded.error()));
    EXPECT_EQ(nori::resource::get<std::int32_t>(*loaded).value(), 7);
    const std::vector<nori::resource::handle> children{children_of_or_fail(*loaded)};
    ASSERT_EQ(children.size(), 1);
    EXPECT_EQ(nori::resource::type_of(children[0]), nori::resource::property_type::image);
    EXPECT_EQ(nori::resource::get<nori::resource::image>(children[0]).error(), nori::resource::error_code::io_failure);
    const nori::resource::handle loaded_document{
        nori::resource::parent_of(*loaded)
    };
    const auto failed_load{nori::resource::load(loaded_document)};
    ASSERT_FALSE(failed_load);
    EXPECT_EQ(failed_load.error(), nori::resource::error_code::io_failure);
}

TEST_F(loading_test, position_completes_only_parent_child_list)
{
    const std::filesystem::path file{directory_ / "position.nori"};
    const std::vector<fixture_property> properties{
        {0, "branch", nori::resource::empty_t{}},
        {1, "first", std::string{"first value"}},
        {1, "last", std::string{"last value"}},
        {2, "child", std::string{"child value"}},
    };
    ASSERT_TRUE(save_fixture(file, properties));

    const nori::resource::handle last{nori::resource::find("position.nori::branch/last").value()};
    ASSERT_EQ(nori::resource::position_of(last), 1);
    ASSERT_TRUE(std::filesystem::remove(file));
    EXPECT_EQ(nori::resource::get<std::string>(last).error(), nori::resource::error_code::io_failure);
    EXPECT_EQ(nori::resource::position_of(last), 1);
}

TEST_F(loading_test, metadata_and_value_loading_remain_independent)
{
    const std::filesystem::path file{directory_ / "metadata.nori"};
    {
        std::vector<fixture_property> encoded_properties;
        encoded_properties.push_back({0, "branch", nori::resource::empty_t{}});
        encoded_properties.push_back({1, "first", std::int32_t{42}});
        encoded_properties.push_back({1, "last", std::string{"payload"}});
        ASSERT_TRUE(save_fixture(file, encoded_properties));
    }

    const nori::resource::handle last{nori::resource::find("metadata.nori::branch/last").value()};
    const nori::resource::handle branch{
        nori::resource::parent_of(last)
    };
    const std::vector<nori::resource::handle> children{children_of_or_fail(branch)};
    ASSERT_EQ(children.size(), 2);
    EXPECT_EQ(children.back(), last);
    EXPECT_EQ(nori::resource::name_of(children.front()), "first");
    EXPECT_EQ(nori::resource::type_of(branch), nori::resource::property_type::empty);
    EXPECT_EQ(nori::resource::type_of(last), nori::resource::property_type::string);

    ASSERT_TRUE(std::filesystem::remove(file));
    EXPECT_EQ(nori::resource::get<std::int32_t>(children.front()).value(), 42);
    EXPECT_EQ(nori::resource::get<std::string>(branch).error(), nori::resource::error_code::type_mismatch);
    EXPECT_EQ(nori::resource::get<std::string>(last).error(), nori::resource::error_code::io_failure);
    EXPECT_EQ(nori::resource::type_of(last), nori::resource::property_type::string);
    EXPECT_EQ(children_of_or_fail(branch), children);

    ASSERT_TRUE(nori::resource::unload(branch));
    EXPECT_EQ(nori::resource::find("metadata.nori::branch").value(), branch);
    EXPECT_EQ(nori::resource::type_of(branch), nori::resource::property_type::empty);
    const std::vector<nori::resource::handle> reloaded{children_of_or_fail(branch)};
    ASSERT_EQ(reloaded.size(), 2);
    EXPECT_NE(reloaded.back(), last);
    EXPECT_EQ(nori::resource::name_of(reloaded.back()), "last");
    EXPECT_EQ(nori::resource::get<std::int32_t>(reloaded.front()).value(), 42);
}

TEST_F(loading_test, loading_a_value_keeps_its_child_list_incomplete)
{
    const std::filesystem::path file{directory_ / "value-before-children.nori"};
    {
        std::vector<fixture_property> encoded_properties;
        encoded_properties.push_back({0, "branch", std::string{"branch payload"}});
        encoded_properties.push_back({1, "first", std::string{"unread payload"}});
        encoded_properties.push_back({1, "last", nori::resource::image{nori::resource::image_format::rgba8_unorm, 1, 1, 1, std::vector<std::byte>(4, std::byte{7})}});
        ASSERT_TRUE(save_fixture(file, encoded_properties));
    }
    const nori::resource::handle last{nori::resource::find("value-before-children.nori::branch/last").value()};
    const nori::resource::handle branch{
        nori::resource::parent_of(last)
    };
    const nori::resource::image_view before{nori::resource::get<nori::resource::image_view>(last).value()};
    EXPECT_EQ(nori::resource::get<std::string>(branch).value(), "branch payload");
    const std::vector<nori::resource::handle> children{children_of_or_fail(branch)};
    ASSERT_EQ(children.size(), 2);
    EXPECT_EQ(nori::resource::name_of(children.front()), "first");
    EXPECT_EQ(children.back(), last);
    EXPECT_EQ(nori::resource::get<nori::resource::image_view>(last).value().data.data(), before.data.data());
    ASSERT_TRUE(std::filesystem::remove(file));
    EXPECT_EQ(nori::resource::get<std::string>(branch).value(), "branch payload");
    EXPECT_EQ(children_of_or_fail(branch), children);
    EXPECT_EQ(nori::resource::get<std::string>(children.front()).error(), nori::resource::error_code::io_failure);
    EXPECT_EQ(nori::resource::get<nori::resource::image_view>(last).value().data.data(), before.data.data());
}

TEST_F(loading_test, value_loading_allows_file_size_changes_when_the_payload_is_readable)
{
    const std::filesystem::path file{directory_ / "extended.nori"};
    const std::array properties{fixture_property{0, "text", std::string{"payload"}}};
    ASSERT_TRUE(save_fixture(file, properties));
    const auto target{nori::resource::find("extended.nori::text")};
    ASSERT_TRUE(target);

    std::filesystem::resize_file(file, std::filesystem::file_size(file) + 1);
    EXPECT_EQ(nori::resource::get<std::string>(*target), "payload");
}

TEST_F(loading_test, explicit_load_preserves_changes_and_loads_all_values)
{
    const nori::resource::handle document{nori::resource::create_root()};
    const nori::resource::handle first{nori::resource::create(document, "first", std::string_view{"original"}).value()};
    const nori::resource::handle second{nori::resource::create(document, "second", std::string_view{"payload"}).value()};
    ASSERT_TRUE(first);
    ASSERT_TRUE(second);
    ASSERT_TRUE(nori::resource::save_as(document, "full-load.nori"));
    nori::resource::shutdown();
    ASSERT_TRUE(nori::resource::initialize(directory_));

    const nori::resource::handle loaded{nori::resource::find("full-load.nori").value()};
    const nori::resource::handle edited{nori::resource::find(loaded, "first").value()};
    ASSERT_TRUE(nori::resource::load(loaded));
    ASSERT_TRUE(nori::resource::set(edited, std::string_view{"edited"}));
    ASSERT_TRUE(nori::resource::load(loaded));
    ASSERT_TRUE(nori::resource::load(loaded));
    ASSERT_TRUE(std::filesystem::remove(directory_ / "full-load.nori"));
    EXPECT_EQ(nori::resource::get<std::string>(edited).value(), "edited");
    EXPECT_EQ(nori::resource::get<std::string>(loaded, "second").value(), "payload");
}

TEST_F(loading_test, subtree_load_reads_pool_values_and_leaves_siblings_unloaded)
{
    const std::filesystem::path file{directory_ / "subtree-pool.nori"};
    {
        std::vector<fixture_property> encoded_properties;
        encoded_properties.push_back({0, "menu", std::string{"menu payload"}});
        encoded_properties.push_back({1, "title", std::string{"title payload"}});
        encoded_properties.push_back({1, "binary", nori::resource::binary{{std::byte{42}}}});
        encoded_properties.push_back({1, "icon", nori::resource::image{nori::resource::image_format::rgba8_unorm, 1, 1, 1, std::vector<std::byte>(4, std::byte{7})}});
        encoded_properties.push_back({0, "other", std::string{"other payload"}});
        ASSERT_TRUE(save_fixture(file, encoded_properties));
    }
    const nori::resource::handle menu{nori::resource::find("subtree-pool.nori::menu").value()};
    const nori::resource::handle binary{nori::resource::find(menu, "binary").value()};
    const nori::resource::binary_view before{nori::resource::get<nori::resource::binary_view>(binary).value()};
    ASSERT_TRUE(nori::resource::load(menu));
    ASSERT_TRUE(std::filesystem::remove(file));

    EXPECT_EQ(nori::resource::get<std::string>(menu).value(), "menu payload");
    EXPECT_EQ(nori::resource::get<std::string>(menu, "title").value(), "title payload");
    EXPECT_EQ(nori::resource::find(menu, "binary").value(), binary);
    EXPECT_EQ(nori::resource::get<nori::resource::binary_view>(binary).value().data.data(), before.data.data());
    const nori::resource::image_view icon{nori::resource::get<nori::resource::image_view>(menu, "icon").value()};
    EXPECT_EQ(icon.width, 1u);
    EXPECT_EQ(icon.data.size(), 4u);
    EXPECT_EQ(icon.data.front(), std::byte{7});
    const nori::resource::handle other{nori::resource::find(nori::resource::root_of(menu), "other").value()};
    EXPECT_EQ(nori::resource::type_of(other), nori::resource::property_type::string);
    EXPECT_EQ(nori::resource::get<std::string>(other).error(), nori::resource::error_code::io_failure);
}

TEST_F(loading_test, full_load_matches_values_to_nodes_across_partially_loaded_branches)
{
    const std::filesystem::path file{directory_ / "mixed.nori"};
    {
        std::vector<fixture_property> encoded_properties;
        encoded_properties.push_back({0, "left", std::int32_t{11}});
        encoded_properties.push_back({1, "cached", nori::resource::binary{.data = {std::byte{1}, std::byte{2}}}});
        encoded_properties.push_back({1, "pending", std::string{"left payload"}});
        encoded_properties.push_back({2, "empty", nori::resource::empty_t{}});
        encoded_properties.push_back({0, "middle", std::int64_t{22}});
        encoded_properties.push_back({1, "first", false});
        encoded_properties.push_back({1, "second", nori::resource::image{nori::resource::image_format::rgba8_unorm, 1, 1, 1, std::vector<std::byte>(4, std::byte{3})}});
        encoded_properties.push_back({0, "right", std::string{"right payload"}});
        encoded_properties.push_back({1, "leaf", 3.5f});
        ASSERT_TRUE(save_fixture(file, encoded_properties));
    }

    const nori::resource::handle leaf{nori::resource::find("mixed.nori::right/leaf").value()};
    EXPECT_EQ(nori::resource::get<float>(leaf).value(), 3.5f);
    const nori::resource::handle right{nori::resource::parent_of(leaf)};
    EXPECT_EQ(children_of_or_fail(right), std::vector{leaf});
    const nori::resource::handle pending{nori::resource::find("mixed.nori::left/pending").value()};
    const nori::resource::handle left{
        nori::resource::parent_of(pending)
    };
    const nori::resource::handle cached{nori::resource::find(left, "cached").value()};
    const nori::resource::binary_view before{nori::resource::get<nori::resource::binary_view>(cached).value()};
    const nori::resource::handle middle{nori::resource::find("mixed.nori::middle").value()};
    EXPECT_EQ(nori::resource::get<std::int64_t>(middle).value(), 22);
    const nori::resource::handle root{nori::resource::root_of(left)};
    ASSERT_TRUE(nori::resource::load(root));
    ASSERT_TRUE(std::filesystem::remove(file));
    EXPECT_EQ(children_of_or_fail(root), (std::vector{left, middle, right}));
    EXPECT_EQ(children_of_or_fail(left), (std::vector{cached, pending}));
    EXPECT_EQ(nori::resource::get<std::int32_t>(left).value(), 11);
    EXPECT_EQ(nori::resource::get<std::string>(pending).value(), "left payload");
    EXPECT_EQ(nori::resource::type_of(nori::resource::find(pending, "empty").value()), nori::resource::property_type::empty);
    EXPECT_EQ(nori::resource::get<std::int64_t>(middle).value(), 22);
    EXPECT_FALSE(nori::resource::get<bool>(middle, "first").value());
    const nori::resource::image_view image{nori::resource::get<nori::resource::image_view>(middle, "second").value()};
    EXPECT_EQ(image.width, 1u);
    EXPECT_EQ(image.data.size(), 4u);
    EXPECT_EQ(image.data.front(), std::byte{3});
    EXPECT_EQ(nori::resource::get<std::string>(right).value(), "right payload");
    EXPECT_EQ(nori::resource::find(right, "leaf").value(), leaf);
    EXPECT_EQ(nori::resource::get<float>(leaf).value(), 3.5f);
    EXPECT_EQ(nori::resource::get<nori::resource::binary_view>(cached).value().data.data(), before.data.data());
    EXPECT_TRUE(nori::resource::load(root));
}

TEST_F(loading_test, deep_full_load_preserves_cached_values_and_handles)
{
    constexpr std::uint32_t depth{4096};
    const std::filesystem::path file{directory_ / "deep.nori"};
    {
        std::vector<fixture_property> encoded_properties;
        encoded_properties.push_back({0, "cached", nori::resource::binary{.data = std::vector<std::byte>(1024 * 1024, std::byte{42})}});
        for (std::uint32_t index{0}; index < depth; ++index)
        {
            encoded_properties.push_back({index, "node", static_cast<std::int32_t>(index)});
        }
        ASSERT_TRUE(save_fixture(file, encoded_properties));
    }
    const nori::resource::handle document{nori::resource::find("deep.nori").value()};
    const nori::resource::handle cached{nori::resource::find(document, "cached").value()};
    const nori::resource::binary_view before{nori::resource::get<nori::resource::binary_view>(cached).value()};
    const nori::resource::handle branch{nori::resource::find(document, "node/node").value()};
    ASSERT_TRUE(nori::resource::load(document));
    EXPECT_EQ(nori::resource::find(document, "node/node").value(), branch);
    EXPECT_EQ(nori::resource::get<nori::resource::binary_view>(cached).value().data.data(), before.data.data());
    ASSERT_TRUE(std::filesystem::remove(file));
    nori::resource::handle current{nori::resource::find(document, "node").value()};
    for (std::uint32_t index{0}; index < depth; ++index)
    {
        EXPECT_EQ(nori::resource::get<std::int32_t>(current).value(), static_cast<std::int32_t>(index));
        if (index + 1 < depth)
        {
            current = nori::resource::find(current, "node").value();
        }
    }
    EXPECT_TRUE(children_of_or_fail(current).empty());
}

TEST_F(loading_test, unbound_subtree_cannot_be_unloaded)
{
    const nori::resource::handle owner_root{nori::resource::create_root()};
    const nori::resource::handle root{nori::resource::create(owner_root, "root", std::int32_t{7}).value()};
    const nori::resource::handle child{nori::resource::create(root, "child", std::int32_t{42}).value()};
    ASSERT_TRUE(root);
    ASSERT_TRUE(child);

    const auto unloaded{nori::resource::unload(root)};
    ASSERT_FALSE(unloaded);
    EXPECT_EQ(unloaded.error(), nori::resource::error_code::invalid_relationship);
    EXPECT_EQ(nori::resource::get<std::int32_t>(root).value(), 7);
    EXPECT_EQ(nori::resource::find(root, "child").value(), child);
    EXPECT_EQ(nori::resource::get<std::int32_t>(child).value(), 42);
    const auto child_unloaded{nori::resource::unload(child)};
    ASSERT_FALSE(child_unloaded);
    EXPECT_EQ(child_unloaded.error(), nori::resource::error_code::invalid_relationship);
    EXPECT_EQ(nori::resource::get<std::int32_t>(child).value(), 42);
}

TEST_F(loading_test, subtree_unload_reloads_file_contents)
{
    const nori::resource::handle document{nori::resource::create_root()};
    const nori::resource::handle parent{nori::resource::create(document, "parent", std::int32_t{7}).value()};
    const nori::resource::handle child{nori::resource::create(parent, "child", "preserved").value()};
    ASSERT_TRUE(parent);
    ASSERT_TRUE(child);
    ASSERT_TRUE(nori::resource::save_as(document, "subtree.nori"));
    ASSERT_TRUE(nori::resource::unload(document));

    const nori::resource::handle loaded_parent{nori::resource::find("subtree.nori::parent").value()};
    const nori::resource::handle loaded_child{nori::resource::find(loaded_parent, "child").value()};
    EXPECT_EQ(nori::resource::get<std::int32_t>(loaded_parent).value(), 7);
    EXPECT_EQ(nori::resource::get<std::string>(loaded_child).value(), "preserved");
    ASSERT_TRUE(nori::resource::unload(loaded_parent));
    EXPECT_EQ(nori::resource::find("subtree.nori::parent").value(), loaded_parent);
    EXPECT_EQ(nori::resource::type_of(loaded_parent), nori::resource::property_type::int32);
    EXPECT_EQ(nori::resource::get<std::int32_t>(loaded_parent).value(), 7);
    const nori::resource::handle reloaded_child{nori::resource::find(loaded_parent, "child").value()};
    EXPECT_NE(reloaded_child, loaded_child);
    EXPECT_EQ(nori::resource::get<std::string>(reloaded_child).value(), "preserved");
    EXPECT_EQ(children_of_or_fail(loaded_parent), (std::vector{reloaded_child}));
    ASSERT_TRUE(nori::resource::unload(loaded_parent));
    EXPECT_EQ(nori::resource::get<std::string>(loaded_parent, "child").value(), "preserved");
}

TEST_F(loading_test, unloaded_subtree_keeps_root_handle_and_reloads_children)
{
    nori::resource::handle root{create_resource("handle-load.nori")};
    nori::resource::handle branch{create_resource("handle-load.nori::branch")};
    nori::resource::handle value{create_resource("handle-load.nori::branch/value")};
    ASSERT_TRUE(nori::resource::set(branch, std::int32_t{7}));
    ASSERT_TRUE(nori::resource::set(value, std::string_view{"preserved"}));
    ASSERT_TRUE(nori::resource::load(root));
    ASSERT_TRUE(nori::resource::save(root));
    ASSERT_TRUE(nori::resource::unload(root));
    root = nori::resource::find("handle-load.nori").value();
    branch = nori::resource::find(root, "branch").value();
    value = nori::resource::find(root, "branch/value").value();

    ASSERT_TRUE(nori::resource::unload(branch));
    EXPECT_EQ(nori::resource::type_of(branch), nori::resource::property_type::int32);
    EXPECT_EQ(nori::resource::get<std::int32_t>(branch).value(), 7);

    const std::vector<nori::resource::handle> loaded_children{children_of_or_fail(branch)};
    ASSERT_EQ(loaded_children.size(), 1u);
    EXPECT_NE(loaded_children.front(), value);
    EXPECT_EQ(nori::resource::get<std::string>(loaded_children.front()).value(), "preserved");
}

TEST_F(loading_test, subtree_unload_preserves_other_subtrees)
{
    const nori::resource::handle document{nori::resource::create_root()};
    const nori::resource::handle first{nori::resource::create(document, "first", std::int32_t{7}).value()};
    const nori::resource::handle second{nori::resource::create(document, "second", std::int32_t{8}).value()};
    const nori::resource::handle child{nori::resource::create(second, "child", "other subtree").value()};
    ASSERT_TRUE(first);
    ASSERT_TRUE(second);
    ASSERT_TRUE(child);
    ASSERT_TRUE(nori::resource::save_as(document, "siblings.nori"));
    ASSERT_TRUE(nori::resource::unload(document));

    const nori::resource::handle loaded{nori::resource::find("siblings.nori").value()};
    const nori::resource::handle loaded_first{nori::resource::find(loaded, "first").value()};
    const nori::resource::handle loaded_second{nori::resource::find(loaded, "second").value()};
    const nori::resource::handle loaded_child{nori::resource::find(loaded_second, "child").value()};
    EXPECT_EQ(nori::resource::get<std::string>(loaded_child).value(), "other subtree");
    ASSERT_TRUE(nori::resource::unload(loaded_first));
    EXPECT_EQ(children_of_or_fail(loaded), (std::vector{loaded_first, loaded_second}));
    EXPECT_EQ(nori::resource::find(loaded_second, "child").value(), loaded_child);
    ASSERT_TRUE(std::filesystem::remove(directory_ / "siblings.nori"));
    EXPECT_EQ(nori::resource::get<std::string>(loaded_child).value(), "other subtree");
}

TEST_F(loading_test, repeated_subtree_unload_preserves_the_target_and_clears_descendants)
{
    const std::filesystem::path file{directory_ / "repeated-unload.nori"};
    {
        std::vector<fixture_property> encoded_properties;
        encoded_properties.push_back({0, "branch", std::string{"branch payload"}});
        encoded_properties.push_back({1, "child", std::int32_t{42}});
        ASSERT_TRUE(save_fixture(file, encoded_properties));
    }
    const nori::resource::handle child{nori::resource::find("repeated-unload.nori::branch/child").value()};
    const nori::resource::handle branch{
        nori::resource::parent_of(child)
    };
    const nori::resource::handle root{nori::resource::root_of(branch)};
    ASSERT_TRUE(nori::resource::unload(branch));
    ASSERT_TRUE(nori::resource::unload(branch));
    EXPECT_EQ(nori::resource::find(root, "branch").value(), branch);
    EXPECT_EQ(nori::resource::type_of(branch), nori::resource::property_type::string);
    const std::vector<nori::resource::handle> children{children_of_or_fail(branch)};
    ASSERT_EQ(children.size(), 1);
    EXPECT_NE(children.front(), child);
    EXPECT_EQ(nori::resource::get<std::int32_t>(children.front()).value(), 42);
    EXPECT_EQ(nori::resource::get<std::string>(branch).value(), "branch payload");
    ASSERT_TRUE(nori::resource::unload(root));
    ASSERT_TRUE(std::filesystem::remove(file));

    const nori::resource::handle memory_root{nori::resource::create_root()};
    const nori::resource::handle memory{nori::resource::create(memory_root, "memory", std::int32_t{7}).value()};
    EXPECT_TRUE(children_of_or_fail(memory).empty());
    EXPECT_EQ(nori::resource::get<std::int32_t>(memory).value(), 7);
}

TEST_F(loading_test, empty_child_lists_remain_complete_across_unload_and_full_load)
{
    const nori::resource::handle document{nori::resource::create_root()};
    const nori::resource::handle branch{nori::resource::create(document, "branch", nori::resource::empty).value()};
    const nori::resource::handle vacant{nori::resource::create(document, "vacant", nori::resource::empty).value()};
    const nori::resource::handle leaf{nori::resource::create(branch, "leaf", "payload").value()};
    ASSERT_TRUE(branch);
    ASSERT_TRUE(vacant);
    ASSERT_TRUE(leaf);
    ASSERT_TRUE(nori::resource::save_as(document, "empty-children.nori"));
    ASSERT_TRUE(nori::resource::unload(document));

    const nori::resource::handle root{nori::resource::find("empty-children.nori").value()};
    const std::vector<nori::resource::handle> children{children_of_or_fail(root)};
    ASSERT_EQ(children.size(), 2);
    EXPECT_EQ(nori::resource::name_of(children.front()), "branch");
    EXPECT_EQ(nori::resource::name_of(children.back()), "vacant");
    EXPECT_TRUE(children_of_or_fail(children.back()).empty());
    ASSERT_TRUE(nori::resource::unload(children.back()));
    EXPECT_TRUE(children_of_or_fail(children.back()).empty());
    ASSERT_TRUE(nori::resource::load(root));
    EXPECT_EQ(nori::resource::get<std::string>(children.front(), "leaf").value(), "payload");

    ASSERT_TRUE(nori::resource::unload(children.front()));
    ASSERT_TRUE(nori::resource::load(root));
    ASSERT_TRUE(std::filesystem::remove(directory_ / "empty-children.nori"));
    ASSERT_TRUE(nori::resource::load(root));
    EXPECT_EQ(children_of_or_fail(root), children);
    EXPECT_TRUE(children_of_or_fail(children.back()).empty());
    EXPECT_TRUE(children_of_or_fail(nori::resource::find(children.front(), "leaf").value()).empty());
    EXPECT_EQ(nori::resource::get<std::string>(children.front(), "leaf").value(), "payload");
}

TEST_F(loading_test, reloading_an_unloaded_sibling_restores_its_position)
{
    nori::resource::handle root{create_resource("unload-order.nori")};
    nori::resource::handle first{create_resource("unload-order.nori::first")};
    nori::resource::handle middle{create_resource("unload-order.nori::middle")};
    nori::resource::handle last{create_resource("unload-order.nori::last")};
    ASSERT_TRUE(nori::resource::load(root));
    ASSERT_TRUE(nori::resource::save(root));
    ASSERT_TRUE(nori::resource::unload(root));
    root = nori::resource::find("unload-order.nori").value();
    first = nori::resource::find(root, "first").value();
    middle = nori::resource::find(root, "middle").value();
    last = nori::resource::find(root, "last").value();

    ASSERT_TRUE(nori::resource::unload(middle));
    const std::vector<nori::resource::handle> unloaded_children{children_of_or_fail(root)};
    ASSERT_EQ(unloaded_children.size(), 3u);
    EXPECT_EQ(unloaded_children[0], first);
    EXPECT_EQ(unloaded_children[1], middle);
    EXPECT_EQ(unloaded_children[2], last);

    const auto reloaded_middle{nori::resource::find("unload-order.nori::middle")};
    ASSERT_TRUE(reloaded_middle);
    EXPECT_EQ(*reloaded_middle, middle);

    const std::vector<nori::resource::handle> restored_children{children_of_or_fail(root)};
    ASSERT_EQ(restored_children.size(), 3u);
    EXPECT_EQ(restored_children[0], first);
    EXPECT_EQ(restored_children[1], *reloaded_middle);
    EXPECT_EQ(restored_children[2], last);
    ASSERT_TRUE(nori::resource::load(root));
    EXPECT_TRUE(nori::resource::save(root));
}

TEST_F(loading_test, full_load_preserves_sibling_handles_after_partial_reload)
{
    nori::resource::handle root{create_resource("unload-multiple.nori")};
    nori::resource::handle first{create_resource("unload-multiple.nori::first")};
    nori::resource::handle second{create_resource("unload-multiple.nori::second")};
    nori::resource::handle third{create_resource("unload-multiple.nori::third")};
    nori::resource::handle fourth{create_resource("unload-multiple.nori::fourth")};
    ASSERT_TRUE(nori::resource::load(root));
    ASSERT_TRUE(nori::resource::save(root));
    ASSERT_TRUE(nori::resource::unload(root));
    root = nori::resource::find("unload-multiple.nori").value();
    first = nori::resource::find(root, "first").value();
    second = nori::resource::find(root, "second").value();
    third = nori::resource::find(root, "third").value();
    fourth = nori::resource::find(root, "fourth").value();

    ASSERT_TRUE(nori::resource::unload(second));
    ASSERT_TRUE(nori::resource::unload(fourth));

    const auto reloaded_second{nori::resource::find("unload-multiple.nori::second")};
    ASSERT_TRUE(reloaded_second);
    EXPECT_EQ(*reloaded_second, second);

    ASSERT_TRUE(nori::resource::load(root));
    const auto loaded_save{nori::resource::save(root)};
    ASSERT_TRUE(loaded_save);

    const auto reloaded_fourth{nori::resource::find("unload-multiple.nori::fourth")};
    ASSERT_TRUE(reloaded_fourth);
    EXPECT_EQ(*reloaded_fourth, fourth);

    const std::vector<nori::resource::handle> children{children_of_or_fail(root)};
    ASSERT_EQ(children.size(), 4u);
    EXPECT_EQ(children[0], first);
    EXPECT_EQ(children[1], *reloaded_second);
    EXPECT_EQ(children[2], third);
    EXPECT_EQ(children[3], *reloaded_fourth);
    ASSERT_TRUE(nori::resource::load(root));
    EXPECT_TRUE(nori::resource::save(root));
}

TEST_F(loading_test, full_load_preserves_subtree_unload)
{
    const nori::resource::handle document{nori::resource::create_root()};
    const nori::resource::handle parent{nori::resource::create(document, "parent", "parent value").value()};
    const nori::resource::handle child{nori::resource::create(parent, "child", "child value").value()};
    ASSERT_TRUE(parent);
    ASSERT_TRUE(child);
    ASSERT_TRUE(nori::resource::save_as(document, "full-read.nori"));
    ASSERT_TRUE(nori::resource::unload(document));

    const nori::resource::handle loaded{nori::resource::find("full-read.nori").value()};
    ASSERT_TRUE(nori::resource::load(loaded));
    const nori::resource::handle loaded_parent{nori::resource::find(loaded, "parent").value()};
    const nori::resource::handle loaded_child{nori::resource::find(loaded_parent, "child").value()};
    ASSERT_TRUE(nori::resource::unload(loaded_parent));
    const nori::resource::handle reloaded_child{nori::resource::find(loaded_parent, "child").value()};
    EXPECT_NE(reloaded_child, loaded_child);
    EXPECT_EQ(nori::resource::get<std::string>(loaded_parent).value(), "parent value");
    EXPECT_EQ(nori::resource::get<std::string>(reloaded_child).value(), "child value");
}

TEST_F(loading_test, full_load_and_save_preserve_unloaded_subtree_handle)
{
    const nori::resource::handle root{create_resource("reload-state.nori")};
    const nori::resource::handle parent{create_resource("reload-state.nori::parent")};
    const nori::resource::handle child{create_resource("reload-state.nori::parent/child")};
    ASSERT_TRUE(nori::resource::set(parent, std::int32_t{7}));
    ASSERT_TRUE(nori::resource::set(child, std::string_view{"value"}));
    ASSERT_TRUE(nori::resource::save_as(root, directory_ / "reload-state.nori"));

    nori::resource::shutdown();
    ASSERT_TRUE(nori::resource::initialize(directory_));

    const auto loaded_root{nori::resource::find("reload-state.nori")};
    ASSERT_TRUE(loaded_root);
    const auto loaded_parent{nori::resource::find("reload-state.nori::parent")};
    ASSERT_TRUE(loaded_parent);
    ASSERT_TRUE(nori::resource::unload(*loaded_parent));

    ASSERT_TRUE(nori::resource::load(*loaded_root));
    ASSERT_TRUE(nori::resource::save(*loaded_root));

    const auto reloaded_parent{nori::resource::find("reload-state.nori::parent")};
    ASSERT_TRUE(reloaded_parent);
    EXPECT_EQ(*reloaded_parent, *loaded_parent);
    ASSERT_TRUE(nori::resource::load(*loaded_root));
    ASSERT_TRUE(nori::resource::save(*loaded_root));
}

TEST_F(loading_test, setting_new_property_preserves_existing_file_values)
{
    const nori::resource::handle root{create_resource("existing.nori")};
    const nori::resource::handle preserved{create_resource("existing.nori::preserved")};
    ASSERT_TRUE(nori::resource::set(preserved, std::int32_t{1}));
    ASSERT_TRUE(nori::resource::load(root));
    ASSERT_TRUE(nori::resource::save(root));

    nori::resource::shutdown();
    ASSERT_TRUE(nori::resource::initialize(directory_));

    const nori::resource::handle added{create_resource("existing.nori::added")};
    ASSERT_TRUE(nori::resource::set(added, std::int32_t{2}));
    EXPECT_EQ(nori::resource::get<std::int32_t>("existing.nori::preserved").value(), 1);
    EXPECT_EQ(nori::resource::get<std::int32_t>("existing.nori::added").value(), 2);
}

TEST_F(loading_test, creating_new_property_preserves_existing_file_values)
{
    const nori::resource::handle root{create_resource("create-existing.nori")};
    const nori::resource::handle preserved{create_resource("create-existing.nori::preserved")};
    ASSERT_TRUE(nori::resource::set(preserved, std::int32_t{1}));
    ASSERT_TRUE(nori::resource::load(root));
    ASSERT_TRUE(nori::resource::save(root));

    nori::resource::shutdown();
    ASSERT_TRUE(nori::resource::initialize(directory_));

    const auto reloaded_root{nori::resource::find("create-existing.nori")};
    ASSERT_TRUE(reloaded_root);
    const auto added{nori::resource::create(*reloaded_root, "added", nori::resource::empty)};
    ASSERT_TRUE(added);
    ASSERT_TRUE(nori::resource::set(*added, std::int32_t{2}));
    ASSERT_TRUE(nori::resource::save(*reloaded_root));

    nori::resource::shutdown();
    ASSERT_TRUE(nori::resource::initialize(directory_));

    EXPECT_EQ(nori::resource::get<std::int32_t>("create-existing.nori::preserved").value(), 1);
    EXPECT_EQ(nori::resource::get<std::int32_t>("create-existing.nori::added").value(), 2);
}

TEST_F(loading_test, editing_a_lazy_document_detects_name_conflicts_and_preserves_siblings)
{
    const std::filesystem::path file{directory_ / "lazy-edit.nori"};
    const std::array properties{
        fixture_property{0, "value", std::int32_t{7}},
        fixture_property{0, "sibling", std::int32_t{11}},
    };
    ASSERT_TRUE(save_fixture(file, properties));

    nori::resource::handle root{nori::resource::find("lazy-edit.nori").value()};
    const auto added{nori::resource::create(root, "sibling", std::int32_t{9})};
    ASSERT_FALSE(added);
    EXPECT_EQ(added.error(), nori::resource::error_code::name_conflict);
    ASSERT_TRUE(nori::resource::unload(root));

    const nori::resource::handle value{nori::resource::find("lazy-edit.nori::value").value()};
    root = nori::resource::root_of(value);
    const auto renamed{nori::resource::rename(value, "sibling")};
    ASSERT_FALSE(renamed);
    EXPECT_EQ(renamed.error(), nori::resource::error_code::name_conflict);
    ASSERT_TRUE(nori::resource::unload(root));

    const nori::resource::handle reloaded{nori::resource::find("lazy-edit.nori::value").value()};
    root = nori::resource::root_of(reloaded);
    ASSERT_TRUE(nori::resource::set(reloaded, std::int32_t{9}));
    ASSERT_TRUE(nori::resource::save(root));
    ASSERT_TRUE(nori::resource::unload(root));

    EXPECT_EQ(nori::resource::get<std::int32_t>("lazy-edit.nori::value").value(), 9);
    EXPECT_EQ(nori::resource::get<std::int32_t>("lazy-edit.nori::sibling").value(), 11);
}

TEST_F(loading_test, same_name_rename_and_root_reorder_do_not_load_values)
{
    const std::filesystem::path file{directory_ / "metadata-only.nori"};
    ASSERT_TRUE(save_fixture(file, std::array{fixture_property{0, "value", std::string{"payload"}}}));
    const nori::resource::handle value{nori::resource::find("metadata-only.nori::value").value()};
    const nori::resource::handle root{nori::resource::root_of(value)};
    std::filesystem::rename(file, directory_ / "hidden.nori");

    EXPECT_TRUE(nori::resource::rename(value, "value"));
    EXPECT_EQ(nori::resource::reorder(root, 0), std::unexpected{nori::resource::error_code::invalid_relationship});
    EXPECT_EQ(nori::resource::rename(value, "new"), std::unexpected{nori::resource::error_code::io_failure});
}

TEST_F(loading_test, failed_write_preparation_can_be_retried)
{
    const std::filesystem::path file{directory_ / "write-retry.nori"};
    const std::filesystem::path hidden{directory_ / "write-retry-hidden.nori"};
    const std::array properties{
        fixture_property{0, "value", std::int32_t{7}},
        fixture_property{0, "sibling", std::string{"preserved"}},
    };
    ASSERT_TRUE(save_fixture(file, properties));
    const nori::resource::handle value{nori::resource::find("write-retry.nori::value").value()};
    const nori::resource::handle root{nori::resource::root_of(value)};
    ASSERT_EQ(nori::resource::get<std::int32_t>(value), 7);

    std::filesystem::rename(file, hidden);
    const auto edit{nori::resource::set(value, std::int32_t{9})};
    ASSERT_FALSE(edit);
    EXPECT_EQ(edit.error(), nori::resource::error_code::io_failure);
    EXPECT_EQ(nori::resource::get<std::int32_t>(value), 7);
    const auto saved{nori::resource::save(root)};
    ASSERT_FALSE(saved);
    EXPECT_EQ(saved.error(), nori::resource::error_code::io_failure);
    EXPECT_FALSE(std::filesystem::exists(file));

    std::filesystem::rename(hidden, file);
    ASSERT_TRUE(nori::resource::set(value, std::int32_t{9}));
    ASSERT_TRUE(nori::resource::save(root));
    ASSERT_TRUE(nori::resource::unload(root));
    EXPECT_EQ(nori::resource::get<std::int32_t>("write-retry.nori::value"), 9);
    EXPECT_EQ(nori::resource::get<std::string>("write-retry.nori::sibling"), "preserved");
}

TEST_F(loading_test, subtree_unload_requires_saving_pending_edits)
{
    const nori::resource::handle root{nori::resource::create_root()};
    const nori::resource::handle node{nori::resource::create(root, "old", std::int32_t{42}).value()};
    ASSERT_TRUE(nori::resource::save_as(root, "renamed.nori"));
    ASSERT_TRUE(nori::resource::reorder(node, 0));
    ASSERT_TRUE(nori::resource::rename(node, "old"));
    ASSERT_TRUE(nori::resource::unload(node));
    ASSERT_TRUE(nori::resource::rename(node, "new"));

    const auto res{nori::resource::unload(node)};
    ASSERT_FALSE(res);
    EXPECT_EQ(res.error(), nori::resource::error_code::unsaved_changes);
    EXPECT_EQ(nori::resource::get<std::int32_t>(node), 42);

    ASSERT_TRUE(nori::resource::save(root));
    ASSERT_TRUE(nori::resource::unload(node));
    EXPECT_EQ(nori::resource::get<std::int32_t>(node), 42);
}

TEST_F(loading_test, child_name_lookup_tracks_runtime_changes)
{
    const nori::resource::handle document{nori::resource::create_root()};
    const nori::resource::handle value{nori::resource::create(document, "value", std::int32_t{7}).value()};
    ASSERT_TRUE(value);
    ASSERT_TRUE(nori::resource::save_as(document, "names.nori"));
    EXPECT_EQ(nori::resource::find(document, "value").value(), value);
    ASSERT_TRUE(nori::resource::rename(value, "renamed"));
    EXPECT_FALSE(nori::resource::find(document, "value"));
    EXPECT_EQ(nori::resource::find(document, "renamed").value(), value);
    const nori::resource::handle added{nori::resource::create(document, "value", std::int32_t{9}).value()};
    ASSERT_TRUE(added);
    EXPECT_EQ(nori::resource::find(document, "value").value(), added);
    ASSERT_TRUE(nori::resource::remove(added));
    EXPECT_FALSE(nori::resource::find(document, "value"));
    const nori::resource::handle holding{nori::resource::create(document, "holding", nori::resource::empty).value()};
    ASSERT_TRUE(nori::resource::move(value, holding));
    EXPECT_FALSE(nori::resource::find(document, "renamed"));
    ASSERT_TRUE(nori::resource::move(value, document));
    EXPECT_EQ(nori::resource::find(document, "renamed").value(), value);
    ASSERT_TRUE(nori::resource::unload(document));
    EXPECT_EQ(nori::resource::get<std::int32_t>("names.nori::value").value(), 7);
}

TEST_F(loading_test, materialized_missing_path_is_not_reloaded)
{
    const nori::resource::handle root{create_resource("runtime-remove.nori")};
    const nori::resource::handle child{create_resource("runtime-remove.nori::child")};
    ASSERT_TRUE(nori::resource::set(child, std::int32_t{7}));
    ASSERT_TRUE(nori::resource::load(root));
    ASSERT_TRUE(nori::resource::save(root));

    ASSERT_TRUE(nori::resource::remove(child));
    const auto missing{nori::resource::find("runtime-remove.nori::child")};
    ASSERT_FALSE(missing);
    EXPECT_EQ(missing.error(), nori::resource::error_code::not_found);

    ASSERT_TRUE(nori::resource::load(root));
    ASSERT_TRUE(nori::resource::save(root));
    ASSERT_TRUE(nori::resource::unload(root));
    EXPECT_EQ(nori::resource::find("runtime-remove.nori::child").error(), nori::resource::error_code::not_found);
}

TEST_F(loading_test, loaded_children_keep_runtime_value_changes)
{
    const nori::resource::handle root{create_resource("lazy-modified.nori")};
    const nori::resource::handle parent{create_resource("lazy-modified.nori::parent")};
    const nori::resource::handle first{create_resource("lazy-modified.nori::parent/first")};
    const nori::resource::handle second{create_resource("lazy-modified.nori::parent/second")};
    ASSERT_TRUE(nori::resource::set(parent, std::int32_t{7}));
    ASSERT_TRUE(nori::resource::set(first, std::string{"first"}));
    ASSERT_TRUE(nori::resource::set(second, std::string{"second"}));
    ASSERT_TRUE(nori::resource::save_as(root, directory_ / "lazy-modified.nori"));

    nori::resource::shutdown();
    ASSERT_TRUE(nori::resource::initialize(directory_));

    const auto loaded_second{nori::resource::find("lazy-modified.nori::parent/second")};
    ASSERT_TRUE(loaded_second);
    ASSERT_TRUE(nori::resource::load(nori::resource::find("lazy-modified.nori").value()));
    ASSERT_TRUE(nori::resource::set(*loaded_second, std::string_view{"modified"}));

    const nori::resource::handle placeholder_parent{nori::resource::parent_of(*loaded_second)};
    ASSERT_TRUE(nori::resource::set(placeholder_parent, std::int32_t{99}));

    const auto loaded_root{nori::resource::find("lazy-modified.nori")};
    ASSERT_TRUE(loaded_root);
    EXPECT_EQ(nori::resource::get<std::int32_t>(placeholder_parent).value(), 99);
    EXPECT_EQ(nori::resource::get<std::string>(*loaded_second).value(), "modified");

    const std::vector<nori::resource::handle> loaded_children{children_of_or_fail(placeholder_parent)};
    ASSERT_EQ(loaded_children.size(), 2);
    EXPECT_EQ(nori::resource::name_of(loaded_children[0]), "first");
    EXPECT_EQ(nori::resource::name_of(loaded_children[1]), "second");
    EXPECT_EQ(nori::resource::get<std::string>(loaded_children[0]).value(), "first");
}

const std::array loaded_subtree_properties{
    fixture_property{0, "source", std::int32_t{7}},
    fixture_property{1, "child", std::string{"preserved"}},
    fixture_property{0, "destination", nori::resource::empty}
};

TEST_F(loading_test, renaming_a_loaded_subtree_updates_its_lookup_path)
{
    ASSERT_TRUE(save_fixture(directory_ / "subtree.nori", loaded_subtree_properties));
    const auto source{nori::resource::find("subtree.nori::source")};
    ASSERT_TRUE(source);
    ASSERT_TRUE(nori::resource::load(nori::resource::root_of(*source)));

    ASSERT_TRUE(nori::resource::rename(*source, "renamed"));
    const auto old_name{nori::resource::find("subtree.nori::source")};
    ASSERT_FALSE(old_name);
    EXPECT_EQ(old_name.error(), nori::resource::error_code::not_found);
    EXPECT_EQ(nori::resource::get<std::string>("subtree.nori::renamed/child"), std::string{"preserved"});
}

TEST_F(loading_test, copying_a_loaded_subtree_attaches_a_copy_to_the_destination)
{
    ASSERT_TRUE(save_fixture(directory_ / "subtree.nori", loaded_subtree_properties));
    const auto source{nori::resource::find("subtree.nori::source")};
    const auto destination{nori::resource::find("subtree.nori::destination")};
    ASSERT_TRUE(source);
    ASSERT_TRUE(destination);
    ASSERT_TRUE(nori::resource::load(nori::resource::root_of(*source)));

    const auto copied{nori::resource::copy(*source, *destination)};
    ASSERT_TRUE(copied);
    EXPECT_EQ(nori::resource::parent_of(*copied), *destination);
    EXPECT_NE(*copied, *source);
    EXPECT_EQ(nori::resource::get<std::string>(*copied, "child"), std::string{"preserved"});
}

TEST_F(loading_test, a_moved_loaded_subtree_can_be_saved_at_its_new_path)
{
    ASSERT_TRUE(save_fixture(directory_ / "subtree.nori", loaded_subtree_properties));
    const auto source{nori::resource::find("subtree.nori::source")};
    const auto destination{nori::resource::find("subtree.nori::destination")};
    ASSERT_TRUE(source);
    ASSERT_TRUE(destination);
    const nori::resource::handle root{nori::resource::root_of(*source)};
    ASSERT_TRUE(nori::resource::load(root));

    ASSERT_EQ(nori::resource::move(*source, *destination), *source);
    EXPECT_EQ(nori::resource::find("subtree.nori::destination/source"), *source);
    ASSERT_TRUE(nori::resource::load(root));
    ASSERT_TRUE(nori::resource::save(root));
    ASSERT_TRUE(nori::resource::unload(root));

    EXPECT_EQ(nori::resource::get<std::string>("subtree.nori::destination/source/child"), std::string{"preserved"});
}

TEST_F(loading_test, copying_a_loaded_document_creates_a_complete_independent_copy)
{
    const std::filesystem::path file{directory_ / "partial-copy.nori"};
    {
        std::vector<fixture_property> encoded_properties;
        encoded_properties.push_back({0, "branch", std::string{"branch payload"}});
        encoded_properties.push_back({1, "first", std::string{"first payload"}});
        encoded_properties.push_back({1, "nested", nori::resource::empty_t{}});
        encoded_properties.push_back({2, "leaf", std::string{"leaf payload"}});
        ASSERT_TRUE(save_fixture(file, encoded_properties));
    }

    const nori::resource::handle first{nori::resource::find("partial-copy.nori::branch/first").value()};
    const nori::resource::handle branch{nori::resource::parent_of(first)};
    EXPECT_EQ(nori::resource::get<std::string>(first).value(), "first payload");
    ASSERT_TRUE(nori::resource::load(nori::resource::root_of(branch)));
    const nori::resource::handle destination{nori::resource::create_root()};
    const auto copy{nori::resource::copy(branch, destination)};
    ASSERT_TRUE(copy);
    EXPECT_EQ(nori::resource::parent_of(*copy), destination);
    EXPECT_EQ(nori::resource::root_of(*copy), destination);
    EXPECT_EQ(nori::resource::path_of(*copy), nori::resource::path{"branch"});

    ASSERT_TRUE(nori::resource::load(*copy));
    EXPECT_EQ(nori::resource::get<std::string>(*copy).value(), "branch payload");
    const std::vector<nori::resource::handle> children{children_of_or_fail(*copy)};
    ASSERT_EQ(children.size(), 2);
    EXPECT_EQ(nori::resource::name_of(children.front()), "first");
    EXPECT_EQ(nori::resource::name_of(children.back()), "nested");
    EXPECT_EQ(nori::resource::get<std::string>(children.front()).value(), "first payload");
    EXPECT_EQ(nori::resource::get<std::string>(children.back(), "leaf").value(), "leaf payload");
    EXPECT_TRUE(std::filesystem::exists(file));
    EXPECT_TRUE(children_of_or_fail(children.front()).empty());
    EXPECT_TRUE(children_of_or_fail(nori::resource::find(children.back(), "leaf").value()).empty());
}

TEST_F(loading_test, copied_subtree_survives_source_document_unload)
{
    const nori::resource::handle source{nori::resource::create_root()};
    const nori::resource::handle destination{nori::resource::create_root()};
    const nori::resource::handle parent{nori::resource::create(source, "parent", std::int32_t{7}).value()};
    const nori::resource::handle child{nori::resource::create(parent, "child", "preserved").value()};
    ASSERT_TRUE(parent);
    ASSERT_TRUE(child);
    ASSERT_TRUE(nori::resource::save_as(source, "source.nori"));
    ASSERT_TRUE(nori::resource::save_as(destination, "destination.nori"));
    ASSERT_TRUE(nori::resource::unload(source));
    ASSERT_TRUE(nori::resource::unload(destination));

    const nori::resource::handle loaded_source{nori::resource::find("source.nori").value()};
    const nori::resource::handle loaded_destination{nori::resource::find("destination.nori").value()};
    ASSERT_TRUE(nori::resource::load(loaded_source));
    ASSERT_TRUE(nori::resource::load(loaded_destination));
    const nori::resource::handle loaded_parent{nori::resource::find(loaded_source, "parent").value()};
    const auto copied_parent{nori::resource::copy(loaded_parent, loaded_destination)};
    ASSERT_TRUE(copied_parent);
    const nori::resource::handle copied_child{nori::resource::find(*copied_parent, "child").value()};
    ASSERT_TRUE(nori::resource::set(copied_child, "edited"));
    ASSERT_TRUE(nori::resource::unload(loaded_source));
    const nori::resource::handle reloaded_parent{nori::resource::find("source.nori::parent").value()};
    EXPECT_NE(reloaded_parent, loaded_parent);
    EXPECT_EQ(nori::resource::get<std::string>(reloaded_parent, "child").value(), "preserved");
    ASSERT_TRUE(nori::resource::save(loaded_destination));
    ASSERT_TRUE(nori::resource::unload(loaded_destination));
    EXPECT_EQ(nori::resource::get<std::int32_t>("destination.nori::parent").value(), 7);
    EXPECT_EQ(nori::resource::get<std::string>("destination.nori::parent/child").value(), "edited");
}

TEST_F(loading_test, copy_merges_and_appends_to_loaded_destination)
{
    const nori::resource::handle source_root{nori::resource::create_root()};
    const nori::resource::handle source{nori::resource::create(source_root, "existing", "new").value()};
    const std::filesystem::path file{directory_ / "copy-destination.nori"};
    const std::array properties{
        fixture_property{0, "existing", std::string{"old"}},
        fixture_property{0, "last", std::int32_t{7}},
    };
    ASSERT_TRUE(save_fixture(file, properties));
    const nori::resource::handle destination{nori::resource::find("copy-destination.nori").value()};
    ASSERT_TRUE(nori::resource::load(destination));

    const auto conflict{nori::resource::copy(source, destination)};
    ASSERT_TRUE(conflict);
    EXPECT_EQ(nori::resource::get<std::string>(destination, "existing").value(), "new");
    ASSERT_TRUE(nori::resource::rename(source, "appended"));
    const auto copied{nori::resource::copy(source, destination)};
    ASSERT_TRUE(copied);
    const std::vector<nori::resource::handle> children{children_of_or_fail(destination)};
    ASSERT_EQ(children.size(), 3u);
    EXPECT_EQ(nori::resource::name_of(children[0]), "existing");
    EXPECT_EQ(nori::resource::name_of(children[1]), "last");
    EXPECT_EQ(children[2], *copied);
    EXPECT_EQ(nori::resource::get<std::string>(*copied).value(), "new");
}

TEST_F(loading_test, cross_hierarchy_copy_only_loads_the_copied_subtree)
{
    const std::filesystem::path file{directory_ / "copy-only-subtree.nori"};
    const std::array properties{
        fixture_property{0, "branch", std::int32_t{7}},
        fixture_property{1, "leaf", std::string{"available"}},
        fixture_property{0, "broken", nori::resource::image{nori::resource::image_format::rgba8_unorm, 1, 1, 1, std::vector<std::byte>(4)}},
    };
    ASSERT_TRUE(save_fixture(file, properties));
    std::filesystem::resize_file(file, std::filesystem::file_size(file) - 1);

    const auto branch{nori::resource::find("copy-only-subtree.nori::branch")};
    ASSERT_TRUE(branch);
    const nori::resource::handle source_root{nori::resource::root_of(*branch)};
    const nori::resource::handle destination{nori::resource::create_root()};
    const auto copied{nori::resource::copy(*branch, destination)};
    ASSERT_TRUE(copied);
    EXPECT_EQ(nori::resource::get<std::int32_t>(*copied).value(), 7);
    EXPECT_EQ(nori::resource::get<std::string>(*copied, "leaf").value(), "available");
    EXPECT_EQ(nori::resource::get<nori::resource::image>(source_root, "broken").error(), nori::resource::error_code::io_failure);
}

TEST_F(loading_test, cross_hierarchy_move_preserves_loaded_source_siblings)
{
    const std::filesystem::path file{directory_ / "copy-subtree.nori"};
    const std::array properties{
        fixture_property{0, "branch", std::int32_t{7}},
        fixture_property{1, "leaf", std::string{"available"}},
        fixture_property{0, "broken", nori::resource::image{nori::resource::image_format::rgba8_unorm, 1, 1, 1, std::vector<std::byte>(4)}},
    };
    ASSERT_TRUE(save_fixture(file, properties));
    const auto branch{nori::resource::find("copy-subtree.nori::branch")};
    ASSERT_TRUE(branch);
    ASSERT_EQ(nori::resource::get<std::int32_t>(*branch).value(), 7);

    const nori::resource::handle destination{nori::resource::create_root()};
    const nori::resource::handle source_root{
        nori::resource::root_of(*branch)
    };
    const auto copied{nori::resource::move(*branch, destination)};
    ASSERT_TRUE(copied);
    EXPECT_EQ(nori::resource::get<std::string>(*copied, "leaf").value(), "available");
    const auto broken{nori::resource::find(source_root, "broken")};
    ASSERT_TRUE(broken);
    EXPECT_TRUE(nori::resource::get<nori::resource::image>(*broken));
}

TEST_F(loading_test, cross_hierarchy_move_is_not_recreated_by_later_source_loading)
{
    const std::filesystem::path file{directory_ / "move-partial.nori"};
    const std::array properties{
        fixture_property{0, "parent", nori::resource::empty_t{}},
        fixture_property{1, "branch", std::int32_t{7}},
        fixture_property{2, "leaf", std::string{"preserved"}},
        fixture_property{1, "sibling", std::int32_t{42}},
        fixture_property{0, "other", std::string{"unloaded"}},
    };
    ASSERT_TRUE(save_fixture(file, properties));
    const nori::resource::handle branch{nori::resource::find("move-partial.nori::parent/branch").value()};
    const nori::resource::handle source_root{
        nori::resource::root_of(branch)
    };
    const nori::resource::handle destination{nori::resource::create_root()};
    ASSERT_TRUE(nori::resource::load(source_root));
    const auto moved{nori::resource::move(branch, destination)};
    ASSERT_TRUE(moved);
    EXPECT_FALSE(nori::resource::find(source_root, "parent/branch"));
    ASSERT_TRUE(nori::resource::load(source_root));
    EXPECT_FALSE(nori::resource::find(source_root, "parent/branch"));
    EXPECT_EQ(nori::resource::get<std::int32_t>(source_root, "parent/sibling").value(), 42);
    EXPECT_EQ(nori::resource::get<std::string>(source_root, "other").value(), "unloaded");
    ASSERT_TRUE(nori::resource::save(source_root));
    ASSERT_TRUE(nori::resource::unload(source_root));
    EXPECT_FALSE(nori::resource::find("move-partial.nori::parent/branch"));
    EXPECT_EQ(nori::resource::get<std::string>(*moved, "leaf").value(), "preserved");
}

TEST_F(loading_test, save_as_switches_lazy_reads_to_the_new_file_path)
{
    const nori::resource::handle root{nori::resource::create_root()};
    const nori::resource::handle value{nori::resource::create(root, "value", std::int32_t{42}).value()};
    ASSERT_TRUE(value);

    const std::filesystem::path original_file{directory_ / "path-switch-original.nori"};
    const std::filesystem::path destination_file{directory_ / "path-switch-destination.nori"};
    ASSERT_TRUE(nori::resource::save_as(root, original_file));
    ASSERT_TRUE(nori::resource::unload(value));
    EXPECT_EQ(nori::resource::get<std::int32_t>(value).value(), 42);

    ASSERT_TRUE(nori::resource::save_as(root, destination_file));
    const std::array replacement{fixture_property{0, "value", std::int32_t{99}}};
    const std::filesystem::path replacement_file{directory_ / "path-switch-replacement.nori"};
    ASSERT_TRUE(save_fixture(replacement_file, replacement));
    std::filesystem::copy_file(replacement_file, destination_file, std::filesystem::copy_options::overwrite_existing);

    ASSERT_TRUE(nori::resource::unload(value));
    const auto reloaded{nori::resource::get<std::int32_t>(value)};
    ASSERT_TRUE(reloaded);
    EXPECT_EQ(*reloaded, 99);
}

TEST_F(loading_test, same_hierarchy_move_preserves_loaded_source_after_changing_its_file_path)
{
    const std::filesystem::path file{directory_ / "move-lazy.nori"};
    const std::array properties{
        fixture_property{0, "source", std::int32_t{7}},
        fixture_property{1, "leaf", std::string{"preserved"}},
        fixture_property{0, "destination", nori::resource::empty_t{}},
    };
    ASSERT_TRUE(save_fixture(file, properties));
    const nori::resource::handle source{nori::resource::find("move-lazy.nori::source").value()};
    const nori::resource::handle root{
        nori::resource::root_of(source)
    };
    const nori::resource::handle destination{nori::resource::find(root, "destination").value()};
    ASSERT_TRUE(nori::resource::load(root));
    const auto moved{nori::resource::move(source, destination)};
    ASSERT_TRUE(moved);
    EXPECT_EQ(*moved, source);
    EXPECT_EQ(nori::resource::get<std::string>(source, "leaf").value(), "preserved");
    ASSERT_TRUE(nori::resource::load(root));
    EXPECT_FALSE(nori::resource::find(root, "source"));
    ASSERT_TRUE(nori::resource::save(root));
    ASSERT_TRUE(nori::resource::unload(root));
    EXPECT_FALSE(nori::resource::find("move-lazy.nori::source"));
    EXPECT_EQ(nori::resource::get<std::string>("move-lazy.nori::destination/source/leaf").value(), "preserved");
}

TEST_F(loading_test, failed_parent_navigation_leaves_document_unbound)
{
    const nori::resource::handle root{create_resource("failed-navigation.nori")};
    create_resource("failed-navigation.nori::child");
    ASSERT_TRUE(nori::resource::save(root));

    nori::resource::shutdown();
    ASSERT_TRUE(nori::resource::initialize(directory_));

    const auto missing{nori::resource::find("failed-navigation.nori::child/missing/../..")};
    ASSERT_FALSE(missing);
    EXPECT_EQ(missing.error(), nori::resource::error_code::not_found);
    ASSERT_TRUE(std::filesystem::remove(directory_ / "failed-navigation.nori"));
    const auto reopened{nori::resource::find("failed-navigation.nori")};
    ASSERT_FALSE(reopened);
    EXPECT_EQ(reopened.error(), nori::resource::error_code::not_found);
}

TEST_F(loading_test, failed_subtree_reload_preserves_parent_link)
{
    nori::resource::handle root{create_resource("placeholder-reload.nori")};
    nori::resource::handle child{create_resource("placeholder-reload.nori::child")};
    ASSERT_TRUE(nori::resource::set(child, std::string_view{"saved"}));
    ASSERT_TRUE(nori::resource::save_as(root, directory_ / "placeholder-reload.nori"));
    ASSERT_TRUE(nori::resource::unload(root));
    root = nori::resource::find("placeholder-reload.nori").value();
    child = nori::resource::find(root, "child").value();

    ASSERT_TRUE(nori::resource::unload(child));

    const std::filesystem::path file{directory_ / "placeholder-reload.nori"};
    {
        std::ofstream out{file, std::ios::binary};
        constexpr std::array invalid_signature{'b', 'a', 'd', '!'};
        out.write(invalid_signature.data(), invalid_signature.size());
    }

    const auto failed{nori::resource::get<std::string>(child)};
    ASSERT_FALSE(failed);
    EXPECT_EQ(failed.error(), nori::resource::error_code::io_failure);
    EXPECT_EQ(nori::resource::parent_of(child), root);

    write_single_property_file(
        file,
        1,
        0,
        static_cast<std::uint8_t>(nori::resource::property_type::int32),
        "child",
        42
    );
    nori::resource::shutdown();
    ASSERT_TRUE(nori::resource::initialize(directory_));
    const auto reloaded{nori::resource::find("placeholder-reload.nori::child")};
    ASSERT_TRUE(reloaded);
    EXPECT_EQ(nori::resource::type_of(*reloaded), nori::resource::property_type::int32);
    EXPECT_EQ(nori::resource::get<std::int32_t>(*reloaded).value(), 42);
}

TEST_F(loading_test, failed_value_read_can_be_retried_after_restoring_the_file)
{
    const std::filesystem::path file{directory_ / "retry.nori"};
    const std::array properties{fixture_property{0, "text", std::string{"payload"}}};
    ASSERT_TRUE(save_fixture(file, properties));
    const std::vector<char> original_bytes{file_bytes(file)};
    const auto target{nori::resource::find("retry.nori::text")};
    ASSERT_TRUE(target);
    const std::filesystem::path hidden{directory_ / "hidden.nori"};
    std::filesystem::rename(file, hidden);
    const auto missing{nori::resource::get<std::string>(*target)};
    ASSERT_FALSE(missing);
    EXPECT_EQ(missing.error(), nori::resource::error_code::io_failure);

    std::filesystem::rename(hidden, file);
    const std::uintmax_t size{std::filesystem::file_size(file)};
    std::filesystem::resize_file(file, size - 1);
    for (int attempt{0}; attempt < 2; ++attempt)
    {
        const auto changed{nori::resource::get<std::string>(*target)};
        ASSERT_FALSE(changed);
        EXPECT_EQ(changed.error(), nori::resource::error_code::io_failure);
    }
    {
        std::ofstream bytes{file, std::ios::binary | std::ios::trunc};
        bytes.write(original_bytes.data(), static_cast<std::streamsize>(original_bytes.size()));
    }
    EXPECT_EQ(nori::resource::get<std::string>(*target), "payload");
}

TEST_F(loading_test, failed_metadata_read_can_be_retried_after_restoring_the_file)
{
    const std::filesystem::path file{directory_ / "metadata-retry.nori"};
    const nori::resource::handle root{nori::resource::create_root()};
    const nori::resource::handle branch{nori::resource::create(root, "branch", nori::resource::empty).value()};
    const nori::resource::handle leaf{nori::resource::create(branch, "leaf", std::int32_t{42}).value()};
    ASSERT_TRUE(branch);
    ASSERT_TRUE(leaf);
    ASSERT_TRUE(nori::resource::save_as(root, file));
    const std::vector<char> original_bytes{file_bytes(file)};
    ASSERT_TRUE(nori::resource::unload(branch));

    const std::filesystem::path hidden{directory_ / "metadata-retry-hidden.nori"};
    std::filesystem::rename(file, hidden);
    const auto missing{nori::resource::find(branch, "leaf")};
    ASSERT_FALSE(missing);
    EXPECT_EQ(missing.error(), nori::resource::error_code::not_found);

    std::filesystem::rename(hidden, file);
    const auto retried{nori::resource::find(branch, "leaf")};
    ASSERT_TRUE(retried);
    EXPECT_EQ(nori::resource::name_of(*retried), "leaf");
    EXPECT_EQ(nori::resource::get<std::int32_t>(*retried).value(), 42);
    EXPECT_EQ(file_bytes(file), original_bytes);
}

TEST_F(loading_test, child_list_read_errors_can_be_retried_after_unload)
{
    const std::filesystem::path file{directory_ / "position-retry.nori"};
    const nori::resource::handle root{nori::resource::create_root()};
    const nori::resource::handle branch{nori::resource::create(root, "branch", std::int32_t{5}).value()};
    const nori::resource::handle leaf{nori::resource::create(branch, "leaf", std::int32_t{42}).value()};
    ASSERT_TRUE(branch);
    ASSERT_TRUE(leaf);
    ASSERT_TRUE(nori::resource::save_as(root, file));
    ASSERT_TRUE(nori::resource::unload(branch));

    const std::filesystem::path hidden{directory_ / "position-retry-hidden.nori"};
    std::filesystem::rename(file, hidden);
    const auto failed_children{nori::resource::children_of(branch)};
    ASSERT_FALSE(failed_children);
    EXPECT_EQ(failed_children.error(), nori::resource::error_code::not_found);
    std::filesystem::rename(hidden, file);
    const auto retried_children{nori::resource::children_of(branch)};
    ASSERT_TRUE(retried_children);
    ASSERT_EQ(retried_children->size(), 1u);
    const nori::resource::handle reloaded_leaf{retried_children->front()};
    EXPECT_EQ(nori::resource::find(branch, "leaf"), reloaded_leaf);
    EXPECT_EQ(nori::resource::get<std::int32_t>(reloaded_leaf).value(), 42);
    const auto retried{nori::resource::position_of(reloaded_leaf)};
    ASSERT_TRUE(retried);
    EXPECT_EQ(*retried, 0u);
}

TEST_F(loading_test, full_load_failure_preserves_memory_state)
{
    const nori::resource::handle document{nori::resource::create_root()};
    const nori::resource::handle broken{nori::resource::create(document, "broken", nori::resource::image{nori::resource::image_format::rgba8_unorm, 1, 1, 1, std::vector<std::byte>(4)}).value()};
    const nori::resource::handle first{nori::resource::create(document, "first", "cached").value()};
    const nori::resource::handle second{nori::resource::create(document, "second", "staged").value()};
    ASSERT_TRUE(broken);
    ASSERT_TRUE(first);
    ASSERT_TRUE(second);
    ASSERT_TRUE(nori::resource::save_as(document, "failed-load.nori"));
    ASSERT_TRUE(nori::resource::unload(document));
    const nori::resource::handle loaded{nori::resource::find("failed-load.nori").value()};
    const nori::resource::handle loaded_first{nori::resource::find(loaded, "first").value()};
    EXPECT_EQ(nori::resource::get<std::string>(loaded_first).value(), "cached");
    std::filesystem::resize_file(directory_ / "failed-load.nori", std::filesystem::file_size(directory_ / "failed-load.nori") - 1);
    const auto failed{nori::resource::load(loaded)};
    ASSERT_FALSE(failed);
    EXPECT_EQ(failed.error(), nori::resource::error_code::io_failure);
    EXPECT_EQ(nori::resource::find(loaded, "first").value(), loaded_first);
    ASSERT_TRUE(std::filesystem::remove(directory_ / "failed-load.nori"));
    EXPECT_EQ(nori::resource::get<std::string>(loaded_first).value(), "cached");
    EXPECT_EQ(nori::resource::get<std::string>(loaded, "second").error(), nori::resource::error_code::io_failure);
}

TEST_F(loading_test, failed_load_preserves_cached_values_before_retry)
{
    const std::filesystem::path file{directory_ / "staged.nori"};
    {
        std::vector<fixture_property> encoded_properties;
        encoded_properties.push_back({0, "branch", std::string{"branch payload"}});
        encoded_properties.push_back({1, "pending", std::string{"child payload"}});
        encoded_properties.push_back({1, "cached", nori::resource::binary{.data = {std::byte{42}}}});
        encoded_properties.push_back({1, "empty", nori::resource::empty_t{}});
        encoded_properties.push_back({1, "icon", nori::resource::image{nori::resource::image_format::rgba8_unorm, 1, 1, 1, std::vector<std::byte>(4, std::byte{7})}});
        encoded_properties.push_back({1, "broken", nori::resource::image{nori::resource::image_format::rgba8_unorm, 1, 1, 1, std::vector<std::byte>(4)}});
        ASSERT_TRUE(save_fixture(file, encoded_properties));
    }
    const std::vector<char> original_bytes{file_bytes(file)};
    const nori::resource::handle cached{nori::resource::find("staged.nori::branch/cached").value()};
    const nori::resource::binary_view before{nori::resource::get<nori::resource::binary_view>(cached).value()};
    const nori::resource::handle branch{
        nori::resource::parent_of(cached)
    };
    const nori::resource::handle root{
        nori::resource::root_of(branch)
    };
    const nori::resource::handle icon{nori::resource::find(branch, "icon").value()};
    const nori::resource::image_view icon_before{nori::resource::get<nori::resource::image_view>(icon).value()};

    std::filesystem::resize_file(file, original_bytes.size() - 1);
    const auto failed{nori::resource::load(root)};
    ASSERT_FALSE(failed);
    EXPECT_EQ(failed.error(), nori::resource::error_code::io_failure);
    const std::filesystem::path hidden{directory_ / "hidden.nori"};
    std::filesystem::rename(file, hidden);
    EXPECT_EQ(nori::resource::get<std::string>(branch).error(), nori::resource::error_code::io_failure);
    EXPECT_EQ(nori::resource::get<std::string>(branch, "pending").error(), nori::resource::error_code::io_failure);
    EXPECT_EQ(nori::resource::find(branch, "cached").value(), cached);
    EXPECT_EQ(nori::resource::get<nori::resource::binary_view>(cached).value().data.data(), before.data.data());
    EXPECT_EQ(nori::resource::get<nori::resource::image_view>(icon).value().data.data(), icon_before.data.data());

    std::filesystem::rename(hidden, file);
    {
        std::ofstream bytes{file, std::ios::binary | std::ios::trunc};
        bytes.write(original_bytes.data(), static_cast<std::streamsize>(original_bytes.size()));
    }
    ASSERT_TRUE(nori::resource::load(root));
    ASSERT_TRUE(std::filesystem::remove(file));
    EXPECT_EQ(nori::resource::get<nori::resource::image_view>(branch, "broken").value().width, 1u);
    EXPECT_EQ(nori::resource::get<std::string>(branch).value(), "branch payload");
    EXPECT_EQ(nori::resource::get<std::string>(branch, "pending").value(), "child payload");
    EXPECT_EQ(nori::resource::type_of(nori::resource::find(branch, "empty").value()), nori::resource::property_type::empty);
    EXPECT_EQ(nori::resource::get<nori::resource::binary_view>(cached).value().data.data(), before.data.data());
    EXPECT_EQ(nori::resource::get<nori::resource::image_view>(icon).value().data.data(), icon_before.data.data());
    EXPECT_EQ(nori::resource::get<nori::resource::image_view>(icon).value().data.front(), std::byte{7});
}

TEST_F(loading_test, failed_load_can_be_repaired_and_retried)
{
    const std::filesystem::path file{directory_ / "partial.nori"};
    {
        std::vector<fixture_property> encoded_properties;
        encoded_properties.push_back({0, "branch", std::int32_t{10}});
        encoded_properties.push_back({1, "first", std::int32_t{42}});
        encoded_properties.push_back({1, "second", nori::resource::image{nori::resource::image_format::rgba8_unorm, 1, 1, 1, std::vector<std::byte>(4)}});
        ASSERT_TRUE(save_fixture(file, encoded_properties));
    }
    const std::vector<char> original_bytes{file_bytes(file)};
    const auto branch{nori::resource::find("partial.nori::branch")};
    ASSERT_TRUE(branch);
    const nori::resource::handle first{nori::resource::find(*branch, "first").value()};
    const nori::resource::handle second{nori::resource::find(*branch, "second").value()};
    EXPECT_EQ(nori::resource::get<std::int32_t>(first).value(), 42);
    const nori::resource::handle root{nori::resource::parent_of(*branch)};
    std::filesystem::resize_file(file, original_bytes.size() - 1);
    const auto failed{nori::resource::load(root)};
    ASSERT_FALSE(failed);
    EXPECT_EQ(failed.error(), nori::resource::error_code::io_failure);
    EXPECT_EQ(nori::resource::find(*branch, "first").value(), first);
    EXPECT_EQ(nori::resource::find(*branch, "second").value(), second);
    EXPECT_EQ(nori::resource::get<std::int32_t>(*branch).value(), 10);
    EXPECT_EQ(nori::resource::get<std::int32_t>(first).value(), 42);
    {
        std::ofstream bytes{file, std::ios::binary | std::ios::trunc};
        bytes.write(original_bytes.data(), static_cast<std::streamsize>(original_bytes.size()));
    }
    ASSERT_TRUE(nori::resource::load(root));
    ASSERT_TRUE(nori::resource::set(first, std::int32_t{43}));
    const auto copy{nori::resource::copy(*branch, nori::resource::create_root())};
    ASSERT_TRUE(copy);
    EXPECT_EQ(nori::resource::get<std::int32_t>(*copy, "first").value(), 43);
    EXPECT_EQ(nori::resource::get<nori::resource::image_view>(*copy, "second").value().width, 1u);
    nori::resource::shutdown();
}

TEST_F(loading_test, load_failure_before_copy_preserves_source_and_destination)
{
    const std::filesystem::path file{directory_ / "copy-retry.nori"};
    const std::array properties{
        fixture_property{0, "branch", std::int32_t{7}},
        fixture_property{1, "leaf", std::string{"available"}},
    };
    ASSERT_TRUE(save_fixture(file, properties));
    const auto branch{nori::resource::find("copy-retry.nori::branch")};
    ASSERT_TRUE(branch);
    ASSERT_TRUE(nori::resource::unload(*branch));
    const nori::resource::handle root{nori::resource::root_of(*branch)};
    const std::vector<nori::resource::handle> original_children{children_of_or_fail(root)};
    ASSERT_EQ(original_children.size(), 1);
    EXPECT_EQ(original_children.front(), *branch);

    const nori::resource::handle destination{nori::resource::create_root()};
    const std::filesystem::path hidden{directory_ / "copy-retry-hidden.nori"};
    std::filesystem::rename(file, hidden);
    const auto failed{nori::resource::copy(*branch, destination)};
    ASSERT_FALSE(failed);
    EXPECT_EQ(failed.error(), nori::resource::error_code::io_failure);
    EXPECT_TRUE(children_of_or_fail(destination).empty());
    EXPECT_EQ(children_of_or_fail(root), original_children);
    EXPECT_EQ(nori::resource::parent_of(*branch), root);

    std::filesystem::rename(hidden, file);
    const auto copied{nori::resource::copy(*branch, destination)};
    ASSERT_TRUE(copied);
    EXPECT_EQ(nori::resource::parent_of(*copied), destination);
    EXPECT_EQ(nori::resource::root_of(*copied), destination);
    EXPECT_EQ(nori::resource::get<std::string>(*copied, "leaf").value(), "available");
    EXPECT_EQ(children_of_or_fail(root), original_children);
}

TEST_F(loading_test, load_failure_before_move_preserves_source_and_can_be_retried)
{
    const std::filesystem::path file{directory_ / "copy-retry.nori"};
    const std::array properties{
        fixture_property{0, "branch", std::int32_t{7}},
        fixture_property{1, "leaf", std::string{"available"}},
    };
    ASSERT_TRUE(save_fixture(file, properties));
    const std::vector<char> original_bytes{file_bytes(file)};
    const auto branch{nori::resource::find("copy-retry.nori::branch")};
    ASSERT_TRUE(branch);
    ASSERT_TRUE(nori::resource::unload(*branch));

    const std::filesystem::path hidden{directory_ / "copy-retry-hidden.nori"};
    std::filesystem::rename(file, hidden);
    const nori::resource::handle destination{nori::resource::create_root()};
    const auto failed{nori::resource::move(*branch, destination)};
    ASSERT_FALSE(failed);
    EXPECT_EQ(failed.error(), nori::resource::error_code::io_failure);
    EXPECT_TRUE(children_of_or_fail(destination).empty());
    EXPECT_EQ(nori::resource::parent_of(*branch), nori::resource::root_of(*branch));
    EXPECT_EQ(nori::resource::name_of(*branch), "branch");

    std::filesystem::rename(hidden, file);
    const nori::resource::handle source_root{
        nori::resource::root_of(*branch)
    };
    const auto copied{nori::resource::move(*branch, destination)};
    ASSERT_TRUE(copied);
    EXPECT_TRUE(children_of_or_fail(source_root).empty());
    EXPECT_EQ(nori::resource::get<std::string>(*copied, "leaf").value(), "available");
    EXPECT_EQ(file_bytes(file), original_bytes);
}

TEST_F(loading_test, move_leaves_the_source_in_place_if_destination_load_fails)
{
    const std::filesystem::path file{directory_ / "move-destination.nori"};
    const std::filesystem::path hidden{directory_ / "move-destination-hidden.nori"};
    const std::array properties{
        fixture_property{0, "existing", std::string{"preserved"}},
    };
    ASSERT_TRUE(save_fixture(file, properties));
    const nori::resource::handle destination{nori::resource::find("move-destination.nori").value()};
    const nori::resource::handle root{nori::resource::create_root()};
    const nori::resource::handle child{nori::resource::create(root, "moved", true).value()};

    std::filesystem::rename(file, hidden);
    const auto moved{nori::resource::move(child, destination)};
    ASSERT_FALSE(moved);
    EXPECT_EQ(moved.error(), nori::resource::error_code::io_failure);
    EXPECT_EQ(nori::resource::parent_of(child), root);

    std::filesystem::rename(hidden, file);
    ASSERT_TRUE(nori::resource::move(child, destination));
    EXPECT_EQ(nori::resource::get<bool>(destination, "moved"), true);
    EXPECT_EQ(nori::resource::get<std::string>(destination, "existing"), "preserved");
    EXPECT_TRUE(children_of_or_fail(root).empty());
}

TEST_F(loading_test, load_failure_before_merge_preserves_values_views_and_links)
{
    for (const bool consume_source : {false, true})
    {
        const std::string name{consume_source ? "merge-move.nori" : "merge-copy.nori"};
        const std::filesystem::path file{directory_ / name};
        const std::array properties{
            fixture_property{0, "branch", std::int32_t{7}},
            fixture_property{1, "incoming", std::string{"new"}},
        };
        ASSERT_TRUE(save_fixture(file, properties));
        const nori::resource::handle source{nori::resource::find(name + "::branch").value()};
        const nori::resource::handle source_root{nori::resource::root_of(source)};
        ASSERT_EQ(children_of_or_fail(source_root).size(), 1u);
        const nori::resource::handle root{nori::resource::create_root()};
        const nori::resource::handle target{nori::resource::create(root, "branch", nori::resource::binary{{std::byte{42}}}).value()};
        const nori::resource::handle kept{nori::resource::create(target, "kept", true).value()};
        const nori::resource::binary_view view{nori::resource::get<nori::resource::binary_view>(target).value()};
        const std::filesystem::path hidden{directory_ / (name + ".hidden")};
        std::filesystem::rename(file, hidden);

        const auto failed{nori::resource::load(source_root)};
        ASSERT_FALSE(failed);
        EXPECT_EQ(failed.error(), nori::resource::error_code::io_failure);
        EXPECT_EQ(nori::resource::parent_of(source), source_root);
        EXPECT_EQ(nori::resource::get<nori::resource::binary_view>(target).value().data.data(), view.data.data());
        EXPECT_EQ(view.data.front(), std::byte{42});
        EXPECT_EQ(children_of_or_fail(root), std::vector{target});
        EXPECT_EQ(children_of_or_fail(target), std::vector{kept});

        std::filesystem::rename(hidden, file);
        ASSERT_TRUE(nori::resource::load(source_root));
        const auto retried{consume_source ? nori::resource::move(source, root) : nori::resource::copy(source, root)};
        ASSERT_TRUE(retried);
        EXPECT_EQ(*retried, target);
        EXPECT_EQ(nori::resource::get<std::int32_t>(target).value(), 7);
        EXPECT_TRUE(nori::resource::get<bool>(target, "kept").value());
        EXPECT_EQ(nori::resource::get<std::string>(target, "incoming").value(), "new");
        if (consume_source)
        {
            EXPECT_TRUE(children_of_or_fail(source_root).empty());
        }
        else
        {
            EXPECT_EQ(nori::resource::parent_of(source), source_root);
        }
    }
}

TEST_F(loading_test, reverse_lazy_lookup_preserves_handles_and_views_when_completing_children)
{
    constexpr std::size_t child_count{256};
    constexpr std::size_t missing_index{child_count / 2};
    const std::filesystem::path file{directory_ / "reverse.nori"};
    {
        std::vector<fixture_property> encoded_properties;
        encoded_properties.push_back({0, "branch", nori::resource::empty_t{}});
        encoded_properties.push_back({1, "child_0", nori::resource::binary{.data = {std::byte{42}}}});
        for (std::size_t index{1}; index < child_count; ++index)
        {
            encoded_properties.push_back({1, "child_" + std::to_string(index), static_cast<std::int32_t>(index)});
        }
        ASSERT_TRUE(save_fixture(file, encoded_properties));
    }

    for (const bool full_load : {false, true})
    {
        const nori::resource::handle root{nori::resource::find("reverse.nori").value()};
        const nori::resource::handle branch{nori::resource::find(root, "branch").value()};
        std::vector<nori::resource::handle> existing(child_count);
        for (std::size_t index{child_count}; index > 0; --index)
        {
            if (index - 1 != missing_index)
            {
                existing[index - 1] = nori::resource::find(branch, "child_" + std::to_string(index - 1)).value();
            }
        }
        const auto before{nori::resource::get<nori::resource::binary_view>(existing.front()).value()};
        if (full_load)
        {
            ASSERT_TRUE(nori::resource::load(root));
        }
        const std::vector<nori::resource::handle> children{children_of_or_fail(branch)};
        ASSERT_EQ(children.size(), child_count);
        for (std::size_t index{0}; index < child_count; ++index)
        {
            EXPECT_EQ(nori::resource::name_of(children[index]), "child_" + std::to_string(index));
            EXPECT_EQ(nori::resource::parent_of(children[index]), branch);
            if (existing[index])
            {
                EXPECT_EQ(children[index], existing[index]);
            }
            if (index != 0)
            {
                EXPECT_EQ(nori::resource::get<std::int32_t>(children[index]).value(), static_cast<std::int32_t>(index));
            }
        }
        EXPECT_EQ(nori::resource::get<nori::resource::binary_view>(children.front()).value().data.data(), before.data.data());
        EXPECT_EQ(nori::resource::get<nori::resource::binary_view>(children.front()).value().data.front(), std::byte{42});
        EXPECT_EQ(children_of_or_fail(branch), children);
        EXPECT_EQ(nori::resource::find(branch, "child_" + std::to_string(missing_index)).value(), children[missing_index]);
        ASSERT_TRUE(nori::resource::unload(root));
    }
}

TEST_F(loading_test, concurrent_copies_and_reads_share_a_lazy_source)
{
    constexpr std::size_t copy_count{4};
    constexpr std::size_t child_count{64};
    const std::filesystem::path file{directory_ / "concurrent-copy.nori"};
    const std::string payload(4096, 'x');
    std::vector<fixture_property> properties{{0, "branch", std::int32_t{7}}};
    for (std::size_t index{0}; index < child_count; ++index)
    {
        properties.push_back({1, "child_" + std::to_string(index), payload});
    }
    ASSERT_TRUE(save_fixture(file, properties));
    const nori::resource::handle source{nori::resource::find("concurrent-copy.nori::branch").value()};

    std::barrier start{static_cast<std::ptrdiff_t>(copy_count + 1)};
    std::array<nori::resource::handle, copy_count> destinations;
    std::array<nori::resource::result<nori::resource::handle>, copy_count> copies;
    std::array<std::thread, copy_count> workers;
    for (std::size_t index{0}; index < copy_count; ++index)
    {
        destinations[index] = nori::resource::create_root();
        workers[index] = std::thread{[&start, &copies, source, &destinations, index]()
        {
            start.arrive_and_wait();
            copies[index] = nori::resource::copy(source, destinations[index]);
        }};
    }

    start.arrive_and_wait();
    const auto child{nori::resource::find(source, "child_0")};
    const auto children{nori::resource::children_of(source)};
    for (auto& worker : workers)
    {
        worker.join();
    }

    ASSERT_TRUE(child);
    ASSERT_TRUE(children);
    ASSERT_EQ(children->size(), child_count);
    EXPECT_EQ(children->front(), *child);
    EXPECT_EQ(nori::resource::get<std::string>(*child), payload);
    for (std::size_t index{0}; index < copy_count; ++index)
    {
        const auto& res{copies[index]};
        ASSERT_TRUE(res);
        EXPECT_EQ(nori::resource::parent_of(*res), destinations[index]);
        EXPECT_EQ(children_of_or_fail(*res).size(), child_count);
        EXPECT_EQ(nori::resource::get<std::string>(*res, "child_0"), payload);
    }
}

TEST_F(loading_test, concurrent_lazy_reads_merge_children_and_preserve_borrowed_views)
{
    constexpr std::size_t worker_count{8};
    const std::filesystem::path file{directory_ / "concurrent-lazy.nori"};
    std::vector<fixture_property> properties{
        {0, "branch", std::int32_t{7}},
        {1, "binary", nori::resource::binary{.data = {std::byte{1}, std::byte{2}, std::byte{3}}}},
        {1, "image", nori::resource::image{
                         .format = nori::resource::image_format::rgba8_unorm,
                         .width = 1,
                         .height = 1,
                         .mip_levels = 1,
                         .data = {std::byte{4}, std::byte{5}, std::byte{6}, std::byte{7}},
                     }},
    };
    for (std::size_t index{0}; index < 32; ++index)
    {
        properties.push_back({1, "child_" + std::to_string(index), static_cast<std::int32_t>(index)});
    }
    ASSERT_TRUE(save_fixture(file, properties));

    const std::filesystem::path other_file{directory_ / "concurrent-other.nori"};
    std::vector<fixture_property> other_properties{{0, "branch", std::int32_t{11}}};
    for (std::size_t index{0}; index < 32; ++index)
    {
        other_properties.push_back({1, "other_" + std::to_string(index), static_cast<std::int32_t>(index)});
    }
    ASSERT_TRUE(save_fixture(other_file, other_properties));

    const nori::resource::handle branch{nori::resource::find("concurrent-lazy.nori::branch").value()};
    const nori::resource::handle other_branch{nori::resource::find("concurrent-other.nori::branch").value()};
    const nori::resource::handle binary{nori::resource::find(branch, "binary").value()};
    const nori::resource::binary_view before{nori::resource::get<nori::resource::binary_view>(binary).value()};
    const std::vector<std::byte> before_data{before.data.begin(), before.data.end()};
    const nori::resource::handle image{nori::resource::find(branch, "image").value()};
    const nori::resource::image_view image_before{nori::resource::get<nori::resource::image_view>(image).value()};
    const std::vector<std::byte> image_before_data{image_before.data.begin(), image_before.data.end()};

    std::barrier start{static_cast<std::ptrdiff_t>(worker_count)};
    std::array<nori::resource::result<nori::resource::handle>, worker_count> handles;
    std::array<nori::resource::handle, worker_count> parents;
    std::array<std::vector<nori::resource::handle>, worker_count> child_lists;
    std::array<std::int32_t, worker_count> values{};
    std::array<std::thread, worker_count> workers;
    for (std::size_t index{0}; index < worker_count; ++index)
    {
        workers[index] = std::thread{[&start, &parents, branch, other_branch, &handles, &child_lists, &values, index]()
        {
            start.arrive_and_wait();
            parents[index] = index % 2 == 0 ? branch : other_branch;
            const std::string_view child_name{index % 2 == 0 ? "child_0" : "other_0"};
            handles[index] = nori::resource::find(parents[index], child_name);
            child_lists[index] = children_of_or_fail(parents[index]);
            values[index] = nori::resource::get<std::int32_t>(parents[index]).value();
        }};
    }
    for (auto& worker : workers)
    {
        worker.join();
    }

    for (std::size_t index{0}; index < worker_count; ++index)
    {
        ASSERT_TRUE(handles[index]);
        EXPECT_EQ(nori::resource::name_of(*handles[index]), index % 2 == 0 ? "child_0" : "other_0");
        EXPECT_EQ(*handles[index], *handles[index % 2 == 0 ? 0 : 1]);
        EXPECT_EQ(values[index], index % 2 == 0 ? 7 : 11);
        ASSERT_EQ(child_lists[index].size(), index % 2 == 0 ? 34u : 32u);
        if (index % 2 == 0)
        {
            EXPECT_EQ(child_lists[index][0], binary);
            EXPECT_EQ(child_lists[index][1], image);
        }
        for (std::size_t child_index{0}; child_index < child_lists[index].size(); ++child_index)
        {
            const std::string expected_name{index % 2 == 0 ? (child_index == 0 ? "binary" : child_index == 1 ? "image" :
                                                                                                               "child_" + std::to_string(child_index - 2)) :
                                                             "other_" + std::to_string(child_index)};
            EXPECT_EQ(nori::resource::name_of(child_lists[index][child_index]), expected_name);
        }
    }
    EXPECT_EQ(nori::resource::get<nori::resource::binary_view>(binary).value().data.data(), before.data.data());
    EXPECT_TRUE(std::ranges::equal(nori::resource::get<nori::resource::binary_view>(binary).value().data, before_data));
    const nori::resource::image_view image_after{nori::resource::get<nori::resource::image_view>(image).value()};
    EXPECT_EQ(image_after.data.data(), image_before.data.data());
    EXPECT_EQ(image_after.format, image_before.format);
    EXPECT_EQ(image_after.width, image_before.width);
    EXPECT_EQ(image_after.height, image_before.height);
    EXPECT_EQ(image_after.mip_levels, image_before.mip_levels);
    EXPECT_TRUE(std::ranges::equal(image_after.data, image_before_data));
}
} // namespace
