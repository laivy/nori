#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include "protocol.hpp"

namespace
{
TEST(protocol_test, response)
{
    nlohmann::ordered_json success(nori::cli::make_response(nlohmann::ordered_json{{"type", "string"}, {"value", "hero"}}));
    EXPECT_EQ(success.dump(), R"({"result":{"type":"string","value":"hero"}})");

    nlohmann::ordered_json failure(nori::cli::make_response(std::unexpected{nori::cli::error_code::not_found}));
    EXPECT_EQ(failure.dump(), R"({"error":{"code":"not_found"}})");
}

TEST(protocol_test, unknown_method)
{
    const auto unknown{nori::cli::execute(nlohmann::json{{"method", "bogus"}, {"params", nlohmann::json::object()}})};
    ASSERT_FALSE(unknown);
    EXPECT_EQ(unknown.error(), nori::cli::error_code::unknown_method);
}
} // namespace
