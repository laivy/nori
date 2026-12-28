#include <filesystem>
#include <string>
#include <string_view>
#include <utility>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include "cli_test_helpers.hpp"

namespace
{
nlohmann::json request(std::string_view method, nlohmann::json params)
{
    return nlohmann::json{{"method", method}, {"params", std::move(params)}};
}

class batch_test : public cli_test_fixture
{
};

TEST_F(batch_test, applies_commands_in_order_across_files)
{
    const std::string lhs_value{lhs_ + "::value"};
    const std::string rhs_folder{rhs_ + "::folder"};
    const std::string rhs_value{rhs_folder + "/value"};
    const auto result{call("batch", {{"operations", nlohmann::json::array({request("set", {{"path", lhs_value}, {"type", "int32"}, {"value", 10}}), request("get", {{"path", lhs_value}}), request("move", {{"source", lhs_value}, {"destination", rhs_folder}}), request("exists", {{"path", lhs_value}}), request("get", {{"path", rhs_value}})})}})};
    ASSERT_TRUE(result) << nori::cli::serialize_response(result);
    EXPECT_EQ(result->dump(), R"([null,{"type":"int32","value":10},null,false,{"type":"int32","value":10}])");
    EXPECT_EQ(call("exists", {{"path", lhs_value}}).value(), false);
    EXPECT_EQ(call("get", {{"path", rhs_value}}).value().at("value"), 10);
}

TEST_F(batch_test, move_to_current_parent_skips_saving_a_read_only_document)
{
    const std::string value{lhs_ + "::value"};
    ASSERT_TRUE(call("set", {{"path", value}, {"type", "int32"}, {"value", 10}}));
    std::error_code ec;
    const std::filesystem::perms permissions{std::filesystem::status(lhs_path_, ec).permissions()};
    ASSERT_FALSE(ec);
    std::filesystem::permissions(lhs_path_, std::filesystem::perms::owner_read, ec);
    ASSERT_FALSE(ec);
    const auto result{call("batch", {{"operations", nlohmann::json::array({request("move", {{"source", value}, {"destination", lhs_}}), request("get", {{"path", value}})})}})};
    std::filesystem::permissions(lhs_path_, permissions, ec);
    ASSERT_FALSE(ec);
    ASSERT_TRUE(result) << nori::cli::serialize_response(result);
    EXPECT_EQ(result->dump(), R"([null,{"type":"int32","value":10}])");
}

#ifdef _WIN32
TEST_F(batch_test, new_document_shares_edits_across_case_variants)
{
    const auto result{call("batch", {{"operations", nlohmann::json::array({request("set", {{"path", "Scene.nori::a"}, {"type", "int32"}, {"value", 1}}), request("get", {{"path", "scene.nori::a"}}), request("set", {{"path", "scene.nori::b"}, {"type", "int32"}, {"value", 2}})})}})};
    ASSERT_TRUE(result) << nori::cli::serialize_response(result);
    EXPECT_EQ(result->at(1).at("value"), 1);
    EXPECT_EQ(call("get", {{"path", "Scene.nori::a"}}).value().at("value"), 1);
    EXPECT_EQ(call("get", {{"path", "Scene.nori::b"}}).value().at("value"), 2);
}
#endif

TEST_F(batch_test, command_failure_keeps_existing_files_and_does_not_create_directories)
{
    const std::string value{lhs_ + "::value"};
    ASSERT_TRUE(call("set", {{"path", value}, {"type", "int32"}, {"value", 10}}));
    const auto result{call("batch", {{"operations", nlohmann::json::array({request("del", {{"path", lhs_}}), request("set", {{"path", "new-dir/new.nori::value"}, {"type", "empty"}}), request("get", {{"path", value}})})}})};
    ASSERT_FALSE(result);
    EXPECT_EQ(nlohmann::json::parse(nori::cli::serialize_response(result)),
        nlohmann::json({{"error", {{"code", "not_found"}, {"data", {{"operation_index", 2}, {"path", value}}}}}}));
    EXPECT_EQ(call("get", {{"path", value}}).value().at("value"), 10);
    EXPECT_FALSE(std::filesystem::exists("new-dir"));
}

TEST_F(batch_test, supports_recreating_a_deleted_document)
{
    const std::string value{lhs_ + "::value"};
    ASSERT_TRUE(call("set", {{"path", value}, {"type", "int32"}, {"value", 10}}));
    const auto result{call("batch", {{"operations", nlohmann::json::array({request("del", {{"path", lhs_}}), request("exists", {{"path", lhs_}}), request("set", {{"path", lhs_ + "::new"}, {"type", "empty"}}), request("exists", {{"path", lhs_}})})}})};
    ASSERT_TRUE(result) << nori::cli::serialize_response(result);
    EXPECT_EQ(result->dump(), "[null,false,null,true]");
    EXPECT_EQ(call("exists", {{"path", value}}).value(), false);
    EXPECT_EQ(call("exists", {{"path", lhs_ + "::new"}}).value(), true);
}

TEST_F(batch_test, removing_one_hard_link_keeps_the_other_accessible)
{
    const std::string lhs_value{lhs_ + "::value"};
    const std::string rhs_value{rhs_ + "::value"};
    ASSERT_TRUE(call("set", {{"path", lhs_value}, {"type", "int32"}, {"value", 10}}));
    std::error_code ec;
    std::filesystem::create_hard_link(lhs_path_, rhs_path_, ec);
    ASSERT_FALSE(ec) << ec.message();

    const auto result{call("batch", {{"operations", nlohmann::json::array({request("del", {{"path", lhs_}}), request("get", {{"path", rhs_value}}), request("set", {{"path", lhs_value}, {"type", "int32"}, {"value", 20}}), request("get", {{"path", rhs_value}})})}})};
    ASSERT_TRUE(result) << nori::cli::serialize_response(result);
    EXPECT_EQ(result->dump(), R"([null,{"type":"int32","value":10},null,{"type":"int32","value":10}])");
    EXPECT_EQ(call("get", {{"path", lhs_value}}).value().at("value"), 20);
    EXPECT_EQ(call("get", {{"path", rhs_value}}).value().at("value"), 10);
}

TEST_F(batch_test, restores_files_when_a_later_replacement_fails)
{
    const std::string lhs_value{lhs_ + "::value"};
    const std::string rhs_value{rhs_ + "::value"};
    ASSERT_TRUE(call("set", {{"path", lhs_value}, {"type", "int32"}, {"value", 10}}));
    ASSERT_TRUE(call("set", {{"path", rhs_value}, {"type", "int32"}, {"value", 20}}));
    std::error_code ec;
    std::filesystem::permissions(rhs_path_, std::filesystem::perms::owner_read, std::filesystem::perm_options::replace, ec);
    ASSERT_FALSE(ec) << ec.message();

    const auto result{call("batch", {{"operations", nlohmann::json::array({request("del", {{"path", lhs_}}), request("set", {{"path", rhs_value}, {"type", "int32"}, {"value", 30}})})}})};

    std::filesystem::permissions(rhs_path_, std::filesystem::perms::owner_write, std::filesystem::perm_options::add, ec);
    ASSERT_FALSE(ec) << ec.message();
    ASSERT_FALSE(result);
    EXPECT_EQ(result.error().code, nori::cli::error_code::io_error);
    EXPECT_EQ(call("get", {{"path", lhs_value}}).value().at("value"), 10);
    EXPECT_EQ(call("get", {{"path", rhs_value}}).value().at("value"), 20);
}

TEST_F(batch_test, validates_the_batch_shape_and_rejects_nested_batches)
{
    EXPECT_EQ(call("batch", nlohmann::json::array()).error().code, nori::cli::error_code::invalid_request);
    EXPECT_EQ(call("batch", {{"operations", nlohmann::json::object()}}).error().code, nori::cli::error_code::invalid_argument);
    EXPECT_EQ(call("batch", {{"operations", nlohmann::json::array()}}).value().dump(), "[]");

    const auto nested{call("batch", {{"operations", nlohmann::json::array({request("batch", {{"operations", nlohmann::json::array()}})})}})};
    ASSERT_FALSE(nested);
    EXPECT_EQ(nested.error().code, nori::cli::error_code::invalid_argument);
    EXPECT_EQ(nested.error().data.at("operation_index"), 0);
}

TEST_F(batch_test, batch_and_single_set_respect_custom_resource_root_path)
{
    const std::filesystem::path custom_root{workdir_ / "custom-root"};
    std::error_code ec;
    std::filesystem::create_directories(custom_root, ec);
    ASSERT_FALSE(ec);
    ASSERT_TRUE(nori::resource::initialize(custom_root));

    ASSERT_TRUE(call("set", {{"path", "nested/single.nori::value"}, {"type", "int32"}, {"value", 7}}));
    EXPECT_TRUE(std::filesystem::exists(custom_root / "nested/single.nori"));
    EXPECT_FALSE(std::filesystem::exists(workdir_ / "nested"));

    const auto batch_ok{call("batch", {{"operations", nlohmann::json::array({request("set", {{"path", "nested/batch.nori::value"}, {"type", "int32"}, {"value", 42}}), request("get", {{"path", "nested/batch.nori::value"}}), request("del", {{"path", "nested/single.nori"}})})}})};
    ASSERT_TRUE(batch_ok) << nori::cli::serialize_response(batch_ok);
    EXPECT_EQ(batch_ok->dump(), R"([null,{"type":"int32","value":42},null])");
    EXPECT_TRUE(std::filesystem::exists(custom_root / "nested/batch.nori"));
    EXPECT_FALSE(std::filesystem::exists(custom_root / "nested/single.nori"));
    EXPECT_FALSE(std::filesystem::exists(workdir_ / "nested"));
    EXPECT_EQ(call("exists", {{"path", "nested/single.nori"}}).value(), false);
    EXPECT_EQ(call("get", {{"path", "nested/batch.nori::value"}}).value().at("value"), 42);

    std::filesystem::permissions(custom_root / "nested/batch.nori", std::filesystem::perms::owner_read, std::filesystem::perm_options::replace, ec);
    ASSERT_FALSE(ec);
    const auto rollback{call("batch", {{"operations", nlohmann::json::array({request("set", {{"path", "rolled-back/new.nori::v"}, {"type", "empty"}}), request("set", {{"path", "nested/batch.nori::value"}, {"type", "int32"}, {"value", 99}})})}})};
    std::filesystem::permissions(custom_root / "nested/batch.nori", std::filesystem::perms::owner_write, std::filesystem::perm_options::add, ec);
    ASSERT_FALSE(ec);
    ASSERT_FALSE(rollback);
    EXPECT_EQ(rollback.error().code, nori::cli::error_code::io_error);
    EXPECT_FALSE(std::filesystem::exists(custom_root / "rolled-back"));
    EXPECT_EQ(call("get", {{"path", "nested/batch.nori::value"}}).value().at("value"), 42);
}
} // namespace
