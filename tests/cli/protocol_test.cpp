#include <string>
#include <vector>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include "protocol.hpp"

namespace
{
TEST(protocol_test, serialize_response_wraps_success_in_a_result_object)
{
    const std::string success{nori::cli::serialize_response(nlohmann::ordered_json{{"type", "string"}, {"value", "hero"}})};
    EXPECT_EQ(success, R"({"result":{"type":"string","value":"hero"}})");
}

TEST(protocol_test, serialize_response_wraps_failure_in_an_error_object)
{
    const std::string failure{nori::cli::serialize_response(std::unexpected{nori::cli::error{.code = nori::cli::error_code::not_found}})};
    EXPECT_EQ(failure, R"({"error":{"code":"not_found"}})");

    const std::string partial{nori::cli::serialize_response(std::unexpected{nori::cli::error{.code = nori::cli::error_code::partial_failure}})};
    EXPECT_EQ(partial, R"({"error":{"code":"partial_failure"}})");
}

TEST(protocol_test, serialize_response_preserves_diagnostics_with_special_characters)
{
    const std::string response{nori::cli::serialize_response(std::unexpected{nori::cli::error{
        .code = nori::cli::error_code::invalid_format,
        .data = {{"diagnostics", "model.glb: \"bad mesh\"\n"}}
    }})};
    const nlohmann::json parsed(nlohmann::json::parse(response, nullptr, false));
    const nlohmann::json expected{
        {"error", {{"code", "invalid_format"}, {"data", {{"diagnostics", "model.glb: \"bad mesh\"\n"}}}}}
    };
    EXPECT_EQ(parsed, expected) << response;
}

TEST(protocol_test, serialize_response_replaces_invalid_utf8_in_diagnostics)
{
    const std::string response{nori::cli::serialize_response(std::unexpected{nori::cli::error{
        .code = nori::cli::error_code::invalid_format,
        .data = {{"diagnostics", "invalid byte: \xff"}}
    }})};
    const nlohmann::json parsed(nlohmann::json::parse(response, nullptr, false));
    const nlohmann::json expected{
        {"error", {{"code", "invalid_format"}, {"data", {{"diagnostics", "invalid byte: \xef\xbf\xbd"}}}}}
    };
    EXPECT_EQ(parsed, expected) << response;
}

TEST(protocol_test, execute_rejects_unknown_method)
{
    const auto unknown{nori::cli::execute(nlohmann::json{{"method", "bogus"}, {"params", nlohmann::json::object()}})};
    ASSERT_FALSE(unknown);
    EXPECT_EQ(unknown.error().code, nori::cli::error_code::unknown_method);
}

TEST(protocol_test, execute_rejects_malformed_requests)
{
    const std::vector<nlohmann::json> requests{
        nlohmann::json::array(),
        nlohmann::json{{"method", "get"}},
        nlohmann::json{{"method", "get"}, {"params", nlohmann::json::object()}, {"extra", true}},
        nlohmann::json{{"method", 1}, {"params", nlohmann::json::object()}},
        nlohmann::json{{"params", nlohmann::json::object()}},
        nlohmann::json{{"method", "get"}, {"params", nlohmann::json::array()}},
    };

    for (const nlohmann::json& request : requests)
    {
        const auto result{nori::cli::execute(request)};
        ASSERT_FALSE(result) << request.dump();
        EXPECT_EQ(result.error().code, nori::cli::error_code::invalid_request) << request.dump();
    }
}
} // namespace
