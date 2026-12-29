#include "survival_persistence/atomic_save.hpp"

#include <cstdio>
#include <fstream>
#include <limits>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <io.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

namespace survival_persistence {
namespace {
namespace fs = std::filesystem;
using namespace survival_core;

struct Writer {
#ifdef _WIN32
    HANDLE handle;
    explicit Writer(const fs::path& slot)
        : handle(CreateFileW((fs::path(slot) += ".lock").c_str(), GENERIC_WRITE | DELETE, 0,
                            nullptr, OPEN_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, nullptr)) {}
    explicit operator bool() const { return handle != INVALID_HANDLE_VALUE; }
    ~Writer() { if (*this) CloseHandle(handle); }
#else
    int fd;
    explicit Writer(const fs::path& slot)
        : fd(open(slot.has_parent_path() ? slot.parent_path().c_str() : ".", O_RDONLY | O_DIRECTORY)) {
        if (fd >= 0 && flock(fd, LOCK_EX | LOCK_NB)) {
            close(fd);
            fd = -1;
        }
    }
    explicit operator bool() const { return fd >= 0; }
    ~Writer() { if (*this) close(fd); }
#endif
    Writer(const Writer&) = delete;
    Writer& operator=(const Writer&) = delete;
};

Result read_slot(const fs::path& path, std::unique_ptr<Session>& session, std::string& bytes) {
    std::error_code ec;
    if (!fs::exists(path, ec)) return {ec ? ErrorCode::IoError : ErrorCode::NotFound};
    if (!fs::is_regular_file(path, ec)) return {ErrorCode::IoError};
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    const std::streamoff size = input.tellg();
    if (size < 0) return {ErrorCode::IoError};
    bytes.resize(static_cast<std::size_t>(size));
    if (!input.seekg(0).read(bytes.data(), size)) return {ErrorCode::IoError};
    return SessionSnapshot::load(bytes, session);
}

Result recover(const fs::path& slot, std::unique_ptr<Session>& session, std::string& bytes,
               bool& primary_valid) {
    auto result = read_slot(slot, session, bytes);
    primary_valid = bool(result);
    if (result.error != ErrorCode::InvalidSave && result.error != ErrorCode::NotFound) return result;
    auto backup = read_slot(fs::path(slot) += ".bak", session, bytes);
    return backup.error == ErrorCode::NotFound ? result : backup;
}

bool replace(const fs::path& target, std::string_view bytes) {
    auto tmp = target;
    tmp += ".tmp";
    std::error_code ec;
    if (fs::is_regular_file(tmp, ec)) fs::remove(tmp, ec); // Orphan after an interrupted save.
#ifdef _WIN32
    std::FILE* file = nullptr;
    if (_wfopen_s(&file, tmp.c_str(), L"wbx")) return false;
#else
    auto* file = std::fopen(tmp.c_str(), "wbx");
    if (!file) return false;
#endif
    bool ok = std::fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size() && !std::fflush(file);
#ifdef _WIN32
    ok = ok && !_commit(_fileno(file));
#else
    ok = ok && !fsync(fileno(file));
#endif
    if (std::fclose(file)) ok = false;
    if (ok) {
#ifdef _WIN32
        if (MoveFileExW(tmp.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            return true;
#else
        fs::rename(tmp, target, ec);
        if (!ec) return true;
#endif
    }
    fs::remove(tmp, ec);
    return false;
}
} // namespace

Result save(const fs::path& slot, Session& session) {
    if (!slot.has_filename()) return {ErrorCode::InvalidArgument};
    Writer lock(slot);
    if (!lock) return {ErrorCode::IoError};
    std::unique_ptr<Session> current;
    std::string previous;
    bool primary_valid;
    auto r = recover(slot, current, previous, primary_valid);
    if (!r && r.error != ErrorCode::NotFound) return r;
    if (session.generation != (current ? current->generation : 0) ||
        (current && session.inventory.revision() < current->inventory.revision()))
        return {ErrorCode::Conflict};
    if (session.generation == std::numeric_limits<std::uint64_t>::max()) return {ErrorCode::Exhausted};

    const auto bytes = SessionSnapshot::save(session, session.generation + 1);
    if (auto check = SessionSnapshot::load(bytes, current); !check) return check;
    // Keep the valid primary in place until both flushed replacements are ready.
    if (primary_valid && !replace(fs::path(slot) += ".bak", previous)) return {ErrorCode::IoError};
    if (!replace(slot, bytes)) return {ErrorCode::IoError};
    ++session.generation;
    return {};
}

Result load(const fs::path& slot, std::unique_ptr<Session>& destination) {
    std::string bytes;
    bool primary_valid;
    return recover(slot, destination, bytes, primary_valid);
}

} // namespace survival_persistence
