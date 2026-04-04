// Unit tests for error.hpp: Error constructors, factory methods,
// categorization predicates, and to_string(ErrorKind).

#include <catch2/catch_test_macros.hpp>
#include <polymarket/error.hpp>

using namespace polymarket;

// ============================================================
// to_string(ErrorKind)
// ============================================================

TEST_CASE("to_string ErrorKind Status", "[error][kind]") {
    REQUIRE(std::string_view(to_string(ErrorKind::Status)) == "Status");
}

TEST_CASE("to_string ErrorKind out-of-range returns Unknown", "[error][kind]") {
    // Hits the default return "Unknown" at error.hpp:31
    auto k = static_cast<ErrorKind>(255);
    REQUIRE(std::string_view(to_string(k)) == "Unknown");
}

TEST_CASE("to_string ErrorKind Validation", "[error][kind]") {
    REQUIRE(std::string_view(to_string(ErrorKind::Validation)) == "Validation");
}

TEST_CASE("to_string ErrorKind Synchronization", "[error][kind]") {
    REQUIRE(std::string_view(to_string(ErrorKind::Synchronization)) == "Synchronization");
}

TEST_CASE("to_string ErrorKind Internal", "[error][kind]") {
    REQUIRE(std::string_view(to_string(ErrorKind::Internal)) == "Internal");
}

TEST_CASE("to_string ErrorKind WebSocket", "[error][kind]") {
    REQUIRE(std::string_view(to_string(ErrorKind::WebSocket)) == "WebSocket");
}

TEST_CASE("to_string ErrorKind Geoblock", "[error][kind]") {
    REQUIRE(std::string_view(to_string(ErrorKind::Geoblock)) == "Geoblock");
}

// ============================================================
// Constructor: Error(ErrorKind, string)
// ============================================================

TEST_CASE("Error kind+message constructor sets fields", "[error][ctor]") {
    Error e(ErrorKind::Validation, "bad input");
    REQUIRE(e.kind() == ErrorKind::Validation);
    REQUIRE(e.message() == "bad input");
    REQUIRE(e.what() == "bad input");
    REQUIRE(e.status_code() == 0);
    REQUIRE(e.http_method().empty());
    REQUIRE(e.http_path().empty());
}

// ============================================================
// Constructor: Error(int, string, string, string) — HTTP status
// ============================================================

TEST_CASE("Error HTTP status constructor sets all fields", "[error][ctor]") {
    Error e(404, "GET", "/markets/1", "Not Found");
    REQUIRE(e.kind() == ErrorKind::Status);
    REQUIRE(e.status_code() == 404);
    REQUIRE(e.http_method() == "GET");
    REQUIRE(e.http_path() == "/markets/1");
    REQUIRE(e.message() == "Not Found");
}

TEST_CASE("Error HTTP status 500 sets kind Status", "[error][ctor]") {
    Error e(500, "POST", "/order", "Internal Server Error");
    REQUIRE(e.kind() == ErrorKind::Status);
    REQUIRE(e.is_status());
    REQUIRE(e.status_code() == 500);
}

// ============================================================
// Factory methods
// ============================================================

TEST_CASE("Error::validation factory", "[error][factory]") {
    auto e = Error::validation("missing required field");
    REQUIRE(e.kind() == ErrorKind::Validation);
    REQUIRE(e.message() == "missing required field");
    REQUIRE(e.is_validation());
}

TEST_CASE("Error::internal factory", "[error][factory]") {
    auto e = Error::internal("curl failed: connection refused");
    REQUIRE(e.kind() == ErrorKind::Internal);
    REQUIRE(e.is_internal());
    REQUIRE(e.message().find("curl failed") != std::string::npos);
}

TEST_CASE("Error::websocket factory", "[error][factory]") {
    auto e = Error::websocket("connection lost unexpectedly");
    REQUIRE(e.kind() == ErrorKind::WebSocket);
    REQUIRE(e.is_websocket());
    REQUIRE(e.message() == "connection lost unexpectedly");
}

TEST_CASE("Error::status factory", "[error][factory]") {
    auto e = Error::status(429, "POST", "/order", "Too Many Requests");
    REQUIRE(e.kind() == ErrorKind::Status);
    REQUIRE(e.is_status());
    REQUIRE(e.status_code() == 429);
    REQUIRE(e.http_method() == "POST");
    REQUIRE(e.http_path() == "/order");
    REQUIRE(e.message() == "Too Many Requests");
}

TEST_CASE("Error::geoblock factory encodes ip+country+region", "[error][factory]") {
    auto e = Error::geoblock("1.2.3.4", "US", "NY");
    REQUIRE(e.kind() == ErrorKind::Geoblock);
    REQUIRE(e.is_geoblock());
    REQUIRE(e.message().find("1.2.3.4") != std::string::npos);
    REQUIRE(e.message().find("US") != std::string::npos);
    REQUIRE(e.message().find("NY") != std::string::npos);
}

TEST_CASE("Error::synchronization factory", "[error][factory]") {
    auto e = Error::synchronization();
    REQUIRE(e.kind() == ErrorKind::Synchronization);
    REQUIRE(!e.message().empty());
}

// ============================================================
// is_retryable
// ============================================================

TEST_CASE("Error::is_retryable true for Internal", "[error][retryable]") {
    auto e = Error::internal("curl failed");
    REQUIRE(e.is_retryable());
}

TEST_CASE("Error::is_retryable true for WebSocket", "[error][retryable]") {
    auto e = Error::websocket("dropped");
    REQUIRE(e.is_retryable());
}

TEST_CASE("Error::is_retryable false for Validation", "[error][retryable]") {
    auto e = Error::validation("bad input");
    REQUIRE(!e.is_retryable());
}

TEST_CASE("Error::is_retryable false for Status", "[error][retryable]") {
    auto e = Error::status(400, "POST", "/order", "Bad Request");
    REQUIRE(!e.is_retryable());
}

TEST_CASE("Error::is_retryable false for Geoblock", "[error][retryable]") {
    auto e = Error::geoblock("1.2.3.4", "US", "NY");
    REQUIRE(!e.is_retryable());
}

// ============================================================
// HTTP-specific predicates
// ============================================================

TEST_CASE("Error::is_not_found true for 404", "[error][http]") {
    auto e = Error::status(404, "GET", "/markets/xyz", "Not Found");
    REQUIRE(e.is_not_found());
}

TEST_CASE("Error::is_not_found false for 200", "[error][http]") {
    auto e = Error::status(200, "GET", "/markets", "OK");
    REQUIRE(!e.is_not_found());
}

TEST_CASE("Error::is_not_found false for Internal", "[error][http]") {
    auto e = Error::internal("curl error");
    REQUIRE(!e.is_not_found());
}

TEST_CASE("Error::is_rate_limited true for 429", "[error][http]") {
    auto e = Error::status(429, "GET", "/book", "Rate Limited");
    REQUIRE(e.is_rate_limited());
}

TEST_CASE("Error::is_rate_limited false for 404", "[error][http]") {
    auto e = Error::status(404, "GET", "/book", "Not Found");
    REQUIRE(!e.is_rate_limited());
}

TEST_CASE("Error::is_unauthorized true for 401", "[error][http]") {
    auto e = Error::status(401, "POST", "/order", "Unauthorized");
    REQUIRE(e.is_unauthorized());
}

TEST_CASE("Error::is_unauthorized false for 403", "[error][http]") {
    auto e = Error::status(403, "POST", "/order", "Forbidden");
    REQUIRE(!e.is_unauthorized());
}

// ============================================================
// Cross-checks: negative cases for is_X predicates
// ============================================================

TEST_CASE("Error::is_status false for non-status", "[error][classify]") {
    REQUIRE(!Error::internal("fail").is_status());
    REQUIRE(!Error::validation("bad").is_status());
    REQUIRE(!Error::websocket("dropped").is_status());
}

TEST_CASE("Error::is_internal false for status and validation", "[error][classify]") {
    REQUIRE(!Error::status(500, "GET", "/", "err").is_internal());
    REQUIRE(!Error::validation("bad").is_internal());
}

TEST_CASE("Error::is_geoblock false for non-geoblock", "[error][classify]") {
    REQUIRE(!Error::internal("fail").is_geoblock());
    REQUIRE(!Error::status(403, "GET", "/", "forbidden").is_geoblock());
}

TEST_CASE("Error::is_websocket false for non-websocket", "[error][classify]") {
    REQUIRE(!Error::validation("bad").is_websocket());
    REQUIRE(!Error::internal("fail").is_websocket());
}

TEST_CASE("Error::is_validation false for non-validation", "[error][classify]") {
    REQUIRE(!Error::internal("fail").is_validation());
    REQUIRE(!Error::status(400, "POST", "/", "bad").is_validation());
}

// ============================================================
// Result<T> — basic usage (std::expected integration)
// ============================================================

TEST_CASE("Result<int> with value", "[error][result]") {
    Result<int> r = 42;
    REQUIRE(r.has_value());
    REQUIRE(*r == 42);
}

TEST_CASE("Result<int> with error", "[error][result]") {
    Result<int> r = std::unexpected(Error::internal("oops"));
    REQUIRE(!r.has_value());
    REQUIRE(r.error().is_internal());
    REQUIRE(r.error().message() == "oops");
}

TEST_CASE("Result<std::string> error kind preserved", "[error][result]") {
    Result<std::string> r = std::unexpected(Error::validation("invalid token"));
    REQUIRE(!r.has_value());
    REQUIRE(r.error().kind() == ErrorKind::Validation);
    REQUIRE(r.error().is_validation());
}
