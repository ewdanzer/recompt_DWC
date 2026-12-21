// The cartridge's save on disk (src/app/save.cpp): whatever is at its path, nothing of the user's is lost.
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

#include "save.hpp"

namespace fs = std::filesystem;

static int failures = 0;
#define CHECK(cond)                                                                \
    do {                                                                           \
        if (!(cond)) {                                                             \
            std::fprintf(stderr, "%s:%d: CHECK(%s)\n", __FILE__, __LINE__, #cond); \
            failures++;                                                            \
        }                                                                          \
    } while (0)

static void put(const fs::path& p, const std::string& s) { std::ofstream(p, std::ios::binary) << s; }
static std::string get(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), {}};
}
static bool write(app::SaveFile& s, const std::string& bytes, std::string& error) {
    return s.write(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size(), error);
}
static size_t files_in(const fs::path& dir) {
    return size_t(std::distance(fs::directory_iterator(dir), fs::directory_iterator()));
}

int main() {
    char name[] = "/tmp/dwc_save_XXXXXX";
    const fs::path dir = mkdtemp(name);
    const std::string old_save = "DIGICHMP old save", new_save = "DIGICHMP new save";
    std::string error;

    {  // no save yet: an empty one, created by the first write, with nothing left beside it
        app::SaveFile s;
        CHECK(s.open(dir / "a.sav", error) && s.data().empty() && s.known());
        CHECK(!fs::exists(dir / "a.sav"));
        CHECK(write(s, new_save, error) && get(dir / "a.sav") == new_save);
        CHECK(files_in(dir) == 1);
    }
    {  // a save is read, and replaced by the next one
        put(dir / "a.sav", old_save);
        app::SaveFile s;
        CHECK(s.open(dir / "a.sav", error) && s.data() == std::vector<uint8_t>(old_save.begin(), old_save.end()) && s.known());
        CHECK(write(s, new_save, error) && get(dir / "a.sav") == new_save);
        CHECK(files_in(dir) == 1);
    }
    {  // a symbolic link stays one: the file it leads to is the save, there already or not
        fs::create_directory(dir / "real");
        for (const bool exists : {true, false}) {
            const fs::path target = dir / "real" / (exists ? "b.sav" : "c.sav"), link = dir / (exists ? "b.sav" : "c.sav");
            if (exists) put(target, old_save);
            fs::create_symlink(fs::path("real") / target.filename(), link);
            app::SaveFile s;
            CHECK(s.open(link, error) && s.data().empty() != exists);
            CHECK(write(s, new_save, error) && fs::is_symlink(link) && get(target) == new_save);
        }
        fs::create_symlink("loop.sav", dir / "loop.sav");
        app::SaveFile s;
        CHECK(!s.open(dir / "loop.sav", error));
    }
    {  // something that is not a save of this game is kept, never under a name already taken
        put(dir / "d.sav", "holiday photo");
        put(dir / "d.sav.bak", "an older backup");
        app::SaveFile s;
        CHECK(s.open(dir / "d.sav", error) && !s.known());
        CHECK(get(dir / "d.sav") == "holiday photo");  // until the game saves
        CHECK(write(s, old_save, error) && write(s, new_save, error));
        CHECK(get(dir / "d.sav") == new_save && get(dir / "d.sav.bak") == "an older backup");
        CHECK(get(dir / "d.sav.bak2") == "holiday photo" && !fs::exists(dir / "d.sav.bak3"));
    }
    for (const std::string& blank : {std::string(), std::string(8192, '\xff'), std::string(8192, '\0')}) {
        put(dir / "e.sav", blank);  // an erased chip: nothing to keep
        app::SaveFile s;
        CHECK(s.open(dir / "e.sav", error) && s.known());
        CHECK(write(s, new_save, error) && !fs::exists(dir / "e.sav.bak"));
    }

    // What cannot be read or written stops the game before it starts, and says which file.
    const auto refused = [&](const fs::path& p) {
        app::SaveFile s;
        error.clear();
        return !s.open(p, error) && error.find(p.filename().string()) != std::string::npos;
    };
    fs::create_directory(dir / "folder.sav");
    CHECK(refused(dir / "folder.sav"));
    CHECK(refused(dir / "missing" / "f.sav") && !fs::exists(dir / "missing"));
    if (geteuid() == 0) {
        std::printf("running as root: permission checks skipped\n");
    } else {
        put(dir / "g.sav", old_save);
        chmod((dir / "g.sav").c_str(), 0000);
        CHECK(refused(dir / "g.sav"));
        chmod((dir / "g.sav").c_str(), 0444);  // write-protected on purpose
        CHECK(refused(dir / "g.sav"));
        chmod((dir / "g.sav").c_str(), 0644);
        CHECK(get(dir / "g.sav") == old_save);

        fs::create_directory(dir / "ro");
        put(dir / "ro" / "h.sav", old_save);
        chmod((dir / "ro").c_str(), 0555);
        CHECK(refused(dir / "ro" / "h.sav") && refused(dir / "ro" / "new.sav"));
        chmod((dir / "ro").c_str(), 0000);
        CHECK(refused(dir / "ro" / "h.sav"));
        chmod((dir / "ro").c_str(), 0755);

        // The folder stops taking files while the game runs: the write fails and says so, the old save stays, and a
        // later one works again.
        app::SaveFile s;
        CHECK(s.open(dir / "ro" / "h.sav", error));
        chmod((dir / "ro").c_str(), 0555);
        error.clear();
        CHECK(!write(s, new_save, error) && error.find("h.sav") != std::string::npos);
        CHECK(get(dir / "ro" / "h.sav") == old_save);
        chmod((dir / "ro").c_str(), 0755);
        CHECK(write(s, new_save, error) && get(dir / "ro" / "h.sav") == new_save && files_in(dir / "ro") == 1);
    }

    fs::remove_all(dir);
    if (failures) return 1;
    std::printf("save ok\n");
    return 0;
}
