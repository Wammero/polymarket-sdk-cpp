#pragma once

#include <cstdint>
#include <expected>
#include <string>
#include <string_view>
#include <utility>

namespace polymarket {

// Error category — matches Rust SDK Kind enum.
// Non-exhaustive by convention: switch should have a default.
enum class ErrorKind : uint8_t {
    Status,           // HTTP non-2xx response
    Validation,       // Bad input / invalid state in SDK
    Synchronization,  // Concurrent access conflict
    Internal,         // Dependency failure (curl, JSON parse, signing, etc.)
    WebSocket,        // WS connection/protocol error
    Geoblock,         // Geographic restriction
};

inline const char* to_string(ErrorKind k) {
    switch (k) {
        case ErrorKind::Status:          return "Status";
        case ErrorKind::Validation:      return "Validation";
        case ErrorKind::Synchronization: return "Synchronization";
        case ErrorKind::Internal:        return "Internal";
        case ErrorKind::WebSocket:       return "WebSocket";
        case ErrorKind::Geoblock:        return "Geoblock";
    }
    return "Unknown";
}

// Main error type — struct + kind, like Rust SDK.
// Lightweight: kind enum + string message + optional HTTP status code.
// No heap allocation for small messages (SSO covers most error strings).
class Error {
public:
    // --- Construction ---

    Error(ErrorKind kind, std::string message) noexcept
        : kind_(kind), message_(std::move(message)) {}

    // HTTP status error (Rust: Error::status)
    Error(int status_code, std::string method, std::string path, std::string message) noexcept
        : kind_(ErrorKind::Status)
        , message_(std::move(message))
        , status_code_(status_code)
        , http_method_(std::move(method))
        , http_path_(std::move(path)) {}

    // --- Factory methods (match Rust SDK) ---

    static Error status(int code, std::string method, std::string path, std::string msg) {
        return Error(code, std::move(method), std::move(path), std::move(msg));
    }

    static Error validation(std::string reason) {
        return Error(ErrorKind::Validation, std::move(reason));
    }

    static Error internal(std::string reason) {
        return Error(ErrorKind::Internal, std::move(reason));
    }

    static Error websocket(std::string reason) {
        return Error(ErrorKind::WebSocket, std::move(reason));
    }

    static Error geoblock(std::string ip, std::string country, std::string region) {
        return Error(ErrorKind::Geoblock,
            "blocked: ip=" + ip + " country=" + country + " region=" + region);
    }

    static Error synchronization() {
        return Error(ErrorKind::Synchronization,
            "multiple threads attempting concurrent login/logout");
    }

    // --- Accessors ---

    ErrorKind kind() const noexcept { return kind_; }
    const std::string& message() const noexcept { return message_; }
    std::string_view what() const noexcept { return message_; }

    // HTTP-specific (only meaningful when kind == Status)
    int status_code() const noexcept { return status_code_; }
    const std::string& http_method() const noexcept { return http_method_; }
    const std::string& http_path() const noexcept { return http_path_; }

    // --- Categorization (match Rust SDK pattern) ---

    bool is_status() const noexcept { return kind_ == ErrorKind::Status; }
    bool is_validation() const noexcept { return kind_ == ErrorKind::Validation; }
    bool is_internal() const noexcept { return kind_ == ErrorKind::Internal; }
    bool is_websocket() const noexcept { return kind_ == ErrorKind::WebSocket; }
    bool is_geoblock() const noexcept { return kind_ == ErrorKind::Geoblock; }

    // Retryable: network errors, not validation/auth errors
    bool is_retryable() const noexcept {
        return kind_ == ErrorKind::Internal || kind_ == ErrorKind::WebSocket;
    }

    bool is_not_found() const noexcept {
        return kind_ == ErrorKind::Status && status_code_ == 404;
    }

    bool is_rate_limited() const noexcept {
        return kind_ == ErrorKind::Status && status_code_ == 429;
    }

    bool is_unauthorized() const noexcept {
        return kind_ == ErrorKind::Status && status_code_ == 401;
    }

private:
    ErrorKind   kind_;
    std::string message_;
    int         status_code_ = 0;
    std::string http_method_;
    std::string http_path_;
};

// Result<T> — the return type for all SDK operations.
// Uses C++23 std::expected (monadic, zero-overhead vs exceptions).
// Mirrors Rust's Result<T, Error>.
template<typename T>
using Result = std::expected<T, Error>;

} // namespace polymarket
