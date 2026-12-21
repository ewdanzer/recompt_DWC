#include "save.hpp"

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string_view>
#include <unistd.h>

namespace fs = std::filesystem;

namespace app {

namespace {

constexpr std::string_view kSignature = "DIGICHMP";  // the first bytes the game writes to a new save chip

// A save of this game, or a chip nothing was written to.
bool is_save(const std::vector<uint8_t>& d) {
    if (d.size() >= kSignature.size() && std::memcmp(d.data(), kSignature.data(), kSignature.size()) == 0) return true;
    const auto all = [&](uint8_t v) { return std::all_of(d.begin(), d.end(), [v](uint8_t b) { return b == v; }); };
    return all(0xFF) || all(0x00);
}

}  // namespace

bool SaveFile::open(const fs::path& path, std::string& error) {
    path_ = path;
    data_.clear();
    known_ = true;
    const auto fail = [&](const std::string& why) {
        error = "the save " + path_.string() + ": " + why;
        return false;
    };
    // Follow links by hand: the file one leads to may not exist yet.
    std::error_code ec;
    for (int links = 0; fs::is_symlink(fs::symlink_status(path_, ec)); links++) {
        if (links == 40) return fail("too many symbolic links");
        const fs::path to = fs::read_symlink(path_, ec);
        if (ec) return fail(ec.message());
        path_ = to.is_absolute() ? to : path_.parent_path() / to;
    }

    const fs::file_status status = fs::status(path_, ec);
    if (status.type() == fs::file_type::none) return fail(ec.message());
    const fs::path folder = path_.has_parent_path() ? path_.parent_path() : fs::path(".");
    if (access(folder.c_str(), W_OK | X_OK) != 0)
        return fail("cannot write to the folder " + folder.string() + ": " + std::strerror(errno));
    if (!fs::exists(status)) return true;
    if (!fs::is_regular_file(status)) return fail("not a file");
    if (access(path_.c_str(), W_OK) != 0) return fail(std::string("cannot write to it: ") + std::strerror(errno));
    std::ifstream f(path_, std::ios::binary);
    if (!f) return fail(std::string("cannot read it: ") + std::strerror(errno));
    data_.assign(std::istreambuf_iterator<char>(f), {});
    if (f.bad()) return fail("cannot read it");
    known_ = is_save(data_);
    return true;
}

bool SaveFile::write(const uint8_t* data, size_t size, std::string& error) {
    // Written next to the old one and renamed over it, so a crash of the program never leaves half a file.
    const fs::path tmp = path_.string() + ".tmp";
    std::error_code ec;
    const auto fail = [&](const std::string& why) {
        fs::remove(tmp, ec);
        error = "cannot write the save " + path_.string() + ": " + why;
        return false;
    };
    errno = 0;
    std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
    f.write(reinterpret_cast<const char*>(data), std::streamsize(size));
    f.close();
    if (!f) return fail(errno ? std::strerror(errno) : "write error");
    if (!known_) {
        fs::path keep = path_.string() + ".bak";
        for (int n = 2; fs::exists(fs::symlink_status(keep, ec)); n++) keep = path_.string() + ".bak" + std::to_string(n);
        fs::rename(path_, keep, ec);
        if (ec) return fail(ec.message());
        known_ = true;
    }
    fs::rename(tmp, path_, ec);
    if (ec) return fail(ec.message());
    return true;
}

}  // namespace app
