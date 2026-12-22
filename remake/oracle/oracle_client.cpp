#include "oracle_client.hpp"

#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <vector>

extern char** environ;

namespace remake::oracle {

namespace {

using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

constexpr auto kTick = std::chrono::microseconds(16667);  // 60 ticks a second
constexpr int kReplyTimeoutMs = 10000;
constexpr int kFastForwardChunk = 60;

// Commands and answers over the socket that is dwc-native's standard input and output (src/app/control.hpp).
class Connection {
public:
    explicit Connection(int fd) : fd_(fd) {}

    // The answer without its "> ". Empty optional: dwc-native answered "error: ..." (it is still there), or it is gone
    // or silent for 10 s (then `alive` turns false).
    std::optional<std::string> ask(const std::string& command) {
        if (!alive) return std::nullopt;
        const std::string line = command + "\n";
        for (size_t sent = 0; sent < line.size();) {
            const ssize_t n = send(fd_, line.data() + sent, line.size() - sent, MSG_NOSIGNAL);  // no SIGPIPE
            if (n < 0 && errno == EINTR) continue;
            if (n <= 0) return gone();
            sent += size_t(n);
        }
        for (;;) {
            const size_t end = buffer_.find('\n');
            if (end != std::string::npos) {
                std::string reply = buffer_.substr(0, end);
                buffer_.erase(0, end + 1);
                if (reply.rfind("> ", 0) != 0) continue;  // not an answer
                reply.erase(0, 2);
                if (reply.rfind("error", 0) == 0) return std::nullopt;
                return reply;
            }
            pollfd p{fd_, POLLIN, 0};
            const int ready = poll(&p, 1, kReplyTimeoutMs);
            if (ready < 0 && errno == EINTR) continue;
            if (ready <= 0) {
                silent = ready == 0;
                return gone();
            }
            char chunk[4096];
            const ssize_t n = recv(fd_, chunk, sizeof chunk, 0);
            if (n < 0 && errno == EINTR) continue;
            if (n <= 0) return gone();
            buffer_.append(chunk, size_t(n));
        }
    }

    bool alive = true;
    bool silent = false;  // stopped answering, rather than closing the connection

private:
    std::optional<std::string> gone() {
        alive = false;
        return std::nullopt;
    }

    int fd_;
    std::string buffer_;
};

// Main RAM through the protocol's `read`.
class ProtocolReader : public RamReader {
public:
    explicit ProtocolReader(Connection& connection) : connection_(connection) {}

    std::vector<uint8_t> read(uint32_t address, uint32_t size) override {
        char command[48];
        std::snprintf(command, sizeof command, "read %08x %u", address, size);
        const std::optional<std::string> hex = connection_.ask(command);
        if (!hex || hex->size() != 2 * size_t(size)) return {};
        std::vector<uint8_t> bytes(size);
        for (uint32_t i = 0; i < size; i++) {
            unsigned value = 0;
            if (std::sscanf(hex->c_str() + 2 * i, "%2x", &value) != 1) return {};
            bytes[i] = uint8_t(value);
        }
        return bytes;
    }

private:
    Connection& connection_;
};

std::string last_line(const std::filesystem::path& path) {
    std::ifstream in(path);
    std::string line, last;
    while (std::getline(in, line))
        if (!line.empty()) last = line;
    return last;
}

std::string describe(int status) {
    if (WIFSIGNALED(status)) return "killed by signal " + std::to_string(WTERMSIG(status));
    if (WIFEXITED(status)) return "exited with status " + std::to_string(WEXITSTATUS(status));
    return "ended";
}

// Waits up to `limit` for the process to end; then kills it. Never signals a pid <= 0 (that would reach every process
// of the user, or the whole process group).
int reap(pid_t pid, std::chrono::milliseconds limit) {
    int status = 0;
    if (pid <= 0) return status;
    const auto end = Clock::now() + limit;
    for (;;) {
        const pid_t r = waitpid(pid, &status, WNOHANG);
        if (r == pid || (r < 0 && errno != EINTR)) return status;
        if (Clock::now() >= end) break;
        std::this_thread::sleep_for(10ms);
    }
    kill(pid, SIGKILL);
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
    }
    return status;
}

}  // namespace

OracleClient::~OracleClient() {
    stop();
}

bool OracleClient::start(const OracleConfig& config, std::string& error) {
    if (thread_.joinable()) stop();  // a previous game, ended or not
    namespace fs = std::filesystem;
    std::error_code ec;
    if (access(config.dwc_native.c_str(), X_OK) != 0) {
        error = "dwc-native not found or not executable: " + config.dwc_native.string();
        return false;
    }
    if (!fs::is_regular_file(config.rom, ec)) {
        error = "ROM not found: " + config.rom.string();
        return false;
    }
    if (!fs::is_regular_file(config.save, ec)) {
        error = "save not found: " + config.save.string();
        return false;
    }
    if (!config.input_script.empty() && !fs::is_regular_file(config.input_script, ec)) {
        error = "input script not found: " + config.input_script.string();
        return false;
    }

    std::string pattern = (fs::temp_directory_path(ec) / "dwc-remake-oracle-XXXXXX").string();
    if (!mkdtemp(pattern.data())) {
        error = "cannot make a temporary folder: " + std::string(std::strerror(errno));
        return false;
    }
    work_ = pattern;
    const fs::path save_copy = work_ / "save.sav", log = work_ / "dwc-native.log";
    if (!fs::copy_file(config.save, save_copy, fs::copy_options::overwrite_existing, ec)) {
        error = "cannot copy the save: " + ec.message();
        fs::remove_all(work_, ec);
        return false;
    }

    int sockets[2];
    if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, sockets) != 0) {
        error = "socketpair: " + std::string(std::strerror(errno));
        fs::remove_all(work_, ec);
        return false;
    }
    std::vector<std::string> args = {config.dwc_native.string(), config.rom.string(), "--headless", "--control",
                                     "--save", save_copy.string()};
    if (!config.input_script.empty()) {
        args.push_back("--input");
        args.push_back(config.input_script.string());
    }
    std::vector<char*> argv;
    for (std::string& a : args) argv.push_back(a.data());
    argv.push_back(nullptr);

    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_adddup2(&actions, sockets[1], 0);
    posix_spawn_file_actions_adddup2(&actions, sockets[1], 1);
    posix_spawn_file_actions_addopen(&actions, 2, log.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
    pid_t pid = -1;
    const int rc = posix_spawn(&pid, config.dwc_native.c_str(), &actions, nullptr, argv.data(), environ);
    posix_spawn_file_actions_destroy(&actions);
    close(sockets[1]);
    if (rc != 0 || pid <= 0) {
        error = "cannot start " + config.dwc_native.string() + ": " + std::strerror(rc);
        close(sockets[0]);
        fs::remove_all(work_, ec);
        return false;
    }

    config_ = config;
    fd_ = sockets[0];
    pid_ = pid;
    reaped_ = false;
    stopping_ = false;
    set_speed(config.speed);
    {
        std::lock_guard lock(mutex_);
        latest_.reset();
        error_.clear();
    }
    running_ = true;
    thread_ = std::thread(&OracleClient::loop, this);
    return true;
}

void OracleClient::loop() {
    Connection connection(fd_);
    bool fast = config_.fast_forward_limit > 0;
    auto next = Clock::now();
    while (!stopping_) {
        const int frames = fast ? kFastForwardChunk : speed_.load();
        const std::optional<std::string> ran = connection.ask("run " + std::to_string(frames));
        unsigned long long frame = 0;
        if (!ran || std::sscanf(ran->c_str(), "frame %llu", &frame) != 1) {
            if (!stopping_) stopped(connection.silent ? "dwc-native stopped answering" : "dwc-native stopped");
            return;
        }
        ProtocolReader reader(connection);
        FarmSnapshot snapshot = read_farm(reader, frame);
        if (!connection.alive) {
            if (!stopping_) stopped(connection.silent ? "dwc-native stopped answering" : "dwc-native stopped");
            return;
        }
        {
            std::lock_guard lock(mutex_);
            latest_ = snapshot;
        }
        if (fast && (snapshot.scene == config_.fast_forward_to_scene || frame >= config_.fast_forward_limit)) {
            fast = false;
            next = Clock::now();
        }
        if (!fast) {
            next += kTick;
            const auto now = Clock::now();
            if (next < now - 250ms) next = now;  // fell behind: do not try to catch up
            std::this_thread::sleep_until(next);
        }
    }
}

void OracleClient::stopped(const std::string& why) {
    std::string message = why;
    if (!reaped_) {
        message += ": " + describe(reap(pid_, 200ms));
        reaped_ = true;
    }
    if (const std::string last = last_line(work_ / "dwc-native.log"); !last.empty()) message += " (" + last + ")";
    {
        std::lock_guard lock(mutex_);
        error_ = message;
    }
    running_ = false;
}

std::optional<FarmSnapshot> OracleClient::latest() const {
    std::lock_guard lock(mutex_);
    return latest_;
}

void OracleClient::set_speed(int frames_per_tick) {
    speed_ = std::clamp(frames_per_tick, 1, 16);
}

bool OracleClient::running() const {
    return running_;
}

std::string OracleClient::error() const {
    std::lock_guard lock(mutex_);
    return error_;
}

pid_t OracleClient::pid() const {
    return pid_;
}

void OracleClient::stop() {
    stopping_ = true;
    if (fd_ >= 0) shutdown(fd_, SHUT_WR);  // the end of dwc-native's input: it ends the game
    if (thread_.joinable()) thread_.join();
    if (!reaped_ && pid_ > 0) reap(pid_, 2000ms);
    reaped_ = true;
    if (fd_ >= 0) close(fd_);
    fd_ = -1;
    pid_ = -1;
    running_ = false;
    if (!work_.empty()) {
        std::error_code ec;
        std::filesystem::remove_all(work_, ec);
        work_.clear();
    }
}

}  // namespace remake::oracle
