#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <optional>
#include <regex>
#include <stdexcept>
#include <string>
#include <thread>

#include <PixelLink/Test/TestFramework.hpp>
#include <PixelLink/Utils/ApplicationLog.hpp>
#include <PixelLink/Utils/Logger.hpp>

namespace {
namespace fs = std::filesystem;
using PixelLink::Utils::ApplicationLog;
using PixelLink::Utils::GetLogger;

struct Fixture {
    fs::path path;
    Fixture() {
        const auto prefix = "pixellink-logging-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
        const fs::path name = fs::path(std::u8string(u8"中文日志"));
        for (unsigned suffix = 0;; ++suffix) {
            const auto candidate = fs::temp_directory_path() / (prefix + "-" + std::to_string(suffix));
            if (fs::create_directory(candidate)) { path = candidate / name; fs::create_directory(path); break; }
        }
    }
    ~Fixture() { std::error_code ignored; fs::remove_all(path.parent_path(), ignored); }
};

std::optional<std::string> Environment() {
#ifdef _WIN32
    char* value = nullptr; std::size_t count = 0;
    if (_dupenv_s(&value, &count, "SPDLOG_LEVEL") != 0) throw std::runtime_error("Could not read SPDLOG_LEVEL");
    std::optional<std::string> result;
    if (value) result = value;
    std::free(value); return result;
#else
    const auto* value = std::getenv("SPDLOG_LEVEL");
    return value ? std::optional<std::string>(value) : std::nullopt;
#endif
}
void SetEnvironment(const std::optional<std::string>& value) {
#ifdef _WIN32
    if (_putenv_s("SPDLOG_LEVEL", value ? value->c_str() : "") != 0) throw std::runtime_error("Could not set SPDLOG_LEVEL");
#else
    const int result = value ? setenv("SPDLOG_LEVEL", value->c_str(), 1) : unsetenv("SPDLOG_LEVEL");
    if (result != 0) throw std::runtime_error("Could not set SPDLOG_LEVEL");
#endif
}
struct EnvironmentGuard {
    std::optional<std::string> original = Environment();
    ~EnvironmentGuard() { try { SetEnvironment(original); } catch (...) {} }
};

std::string Read(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) throw std::runtime_error("Could not read logging fixture");
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}
void HasLifecycle(const std::string& log, const int exitCode) {
    CHECK(log.find("[info ") != std::string::npos);
    CHECK(log.find("Application started:") != std::string::npos);
    CHECK(log.find("Application stopped:") != std::string::npos);
    CHECK(log.find("exit_code=" + std::to_string(exitCode)) != std::string::npos);
    CHECK(std::regex_search(log, std::regex(R"(start_time=\d{4}-\d{2}-\d{2} \d{2}:\d{2}:\d{2}\.\d{3})")));
    CHECK(std::regex_search(log, std::regex(R"(stop_time=\d{4}-\d{2}-\d{2} \d{2}:\d{2}:\d{2}\.\d{3})")));
    std::smatch duration;
    CHECK(std::regex_search(log, duration, std::regex(R"(duration_seconds=(\d+\.\d{3}))")));
    CHECK(std::stod(duration[1]) >= 0);
}

void LevelsAndDistinctFiles() {
    Fixture fixture;
    fs::path first, second;
    SetEnvironment("debug");
    {
        ApplicationLog log(fixture.path); first = log.Path();
        CHECK(Read(first).find("Application started:") != std::string::npos);
        GetLogger().debug("DEBUG_MARKER"); GetLogger().info("INFO_MARKER");
        GetLogger().warn("WARN_MARKER"); GetLogger().error("ERROR_MARKER");
        CHECK(Read(first).find("ERROR_MARKER") != std::string::npos); // Error flushes while the session is live.
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
        log.Finish(); log.Finish(); // Explicit completion and destruction are idempotent.
    }
    const auto firstText = Read(first); HasLifecycle(firstText, 0);
    CHECK(firstText.find("[debug ") != std::string::npos); CHECK(firstText.find("[warning ") != std::string::npos);
    CHECK(firstText.find("[error ") != std::string::npos); CHECK(firstText.find("DEBUG_MARKER") != std::string::npos);
    CHECK(firstText.find("Application stopped:") == firstText.rfind("Application stopped:"));
    SetEnvironment("warn");
    {
        ApplicationLog log(fixture.path); second = log.Path();
        GetLogger().debug("HIDDEN_DEBUG"); GetLogger().info("HIDDEN_INFO"); GetLogger().warn("VISIBLE_WARNING");
        log.SetExitCode(7);
    }
    CHECK(first != second); CHECK(Read(first) == firstText);
    const auto secondText = Read(second); HasLifecycle(secondText, 7);
    CHECK(secondText.find("HIDDEN_DEBUG") == std::string::npos); CHECK(secondText.find("HIDDEN_INFO") == std::string::npos);
    CHECK(secondText.find("VISIBLE_WARNING") != std::string::npos);
    for (unsigned i = 0; i < 12; ++i) { ApplicationLog log(fixture.path); }
    CHECK(std::distance(fs::directory_iterator(fixture.path), fs::directory_iterator{}) == 14);
}

void ExceptionAndCaughtFailure() {
    Fixture fixture; fs::path unwound, caught;
    SetEnvironment("off");
    try {
        ApplicationLog log(fixture.path); unwound = log.Path();
        throw std::runtime_error("Synthetic startup exception");
    } catch (const std::runtime_error&) {}
    const auto exceptionText = Read(unwound); HasLifecycle(exceptionText, 1);
    CHECK(exceptionText.find("exception unwinding") != std::string::npos);
    CHECK(exceptionText.find("[error ") != std::string::npos);
    {
        ApplicationLog log(fixture.path); caught = log.Path();
        try { throw std::runtime_error("CAUGHT_FAILURE_MARKER"); }
        catch (const std::exception& error) { log.Fail(error.what()); }
        CHECK(Read(caught).find("CAUGHT_FAILURE_MARKER") != std::string::npos);
    }
    HasLifecycle(Read(caught), 1);
}

void PreserveExistingLogger() {
    Fixture fixture; SetEnvironment("debug");
    const auto outer = fixture.path.parent_path() / "test-runner.log";
    PixelLink::Utils::InitializeLogger("LoggingTestOuter", outer);
    auto* logger = &GetLogger(); GetLogger().info("OUTER_BEFORE");
    fs::path application;
    {
        ApplicationLog log(fixture.path / "application"); application = log.Path();
        GetLogger().info("INNER_MARKER");
    }
    CHECK(&GetLogger() == logger); GetLogger().info("OUTER_AFTER");
    PixelLink::Utils::ShutdownLogger();
    const auto outerText = Read(outer), innerText = Read(application);
    CHECK(outerText.find("OUTER_BEFORE") != std::string::npos); CHECK(outerText.find("OUTER_AFTER") != std::string::npos);
    CHECK(outerText.find("INNER_MARKER") == std::string::npos); CHECK(innerText.find("INNER_MARKER") != std::string::npos);
    CHECK(innerText.find("OUTER_AFTER") == std::string::npos);
}
}

int main() {
    EnvironmentGuard environment;
    try {
        LevelsAndDistinctFiles(); ExceptionAndCaughtFailure(); PreserveExistingLogger();
        std::cout << "Application logging tests passed: distinct files, Unicode paths, lifecycle, levels, exceptions and logger restoration.\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Application logging tests failed: " << error.what() << '\n';
        return 1;
    }
}
