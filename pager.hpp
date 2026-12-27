#pragma once
#include "sql.hpp"
#include <bit>
#include <fcntl.h>
#include <filesystem>
#include <memory>
#include <sys/file.h>
#include <unistd.h>
constexpr size_t block = 4096;
using Bytes = string;
void append(Bytes &b, uint64_t x, int n = 4) {
  while (n--) {
    b += char(x & 255);
    x >>= 8;
  }
}
void field(Bytes &b, const string &s) {
  append(b, s.size(), 2);
  b += s;
}
struct Reader {
  const Bytes &b;
  size_t at = 0;
  uint64_t num(int n = 4) {
    check(at + n <= b.size(), "Truncated field");
    uint64_t x = 0;
    for (int i = 0; i < n; i++)
      x |= uint64_t((unsigned char)b[at++]) << (8 * i);
    return x;
  }
  Key key() { return bit_cast<Key>(num(8)); }
  string str() {
    auto n = num(2);
    check(at + n <= b.size(), "Truncated string");
    at += n;
    return b.substr(at - n, n);
  }
};
Id hash32(string_view s) {
  Id h = 2166136261u;
  for (unsigned char c : s)
    h = (h ^ c) * 16777619u;
  return h;
}
Bytes seal(Id id, Bytes b) {
  check(b.size() <= block - 8, "Page full");
  b.resize(block - 8);
  append(b, id);
  append(b, hash32(b));
  return b;
}
void verify(Id id, const Bytes &b) {
  Reader r{b, block - 8};
  check(b.size() == block && r.num() == id &&
            r.num() == hash32(string_view(b).substr(0, block - 4)),
        "Bad page checksum or address");
}
struct File {
  int fd;
  explicit File(string path)
      : fd(open(path.c_str(), O_CREAT | O_RDWR | O_NOFOLLOW, 0600)) {
    check(fd >= 0, "Open failed");
  }
  File(const File &) = delete;
  ~File() { close(fd); }
  size_t size() {
    auto n = lseek(fd, 0, SEEK_END);
    check(n >= 0, "Seek failed");
    return n;
  }
  Bytes read(size_t off, size_t n = block) {
    Bytes b(n, 0);
    check(pread(fd, b.data(), n, off) == ssize_t(n), "Short read");
    return b;
  }
  void write(size_t off, const Bytes &b) {
    check(pwrite(fd, b.data(), b.size(), off) == ssize_t(b.size()),
          "Write failed");
  }
  void sync() { check(!fsync(fd), "Sync failed"); }
};
struct Pager {
  using Pin = shared_ptr<const Bytes>;
  map<Id, Pin> cache, dirty;
  File file;
  Id total = 1;
  size_t pages = 0;
  explicit Pager(string path) : file(path), journal(path + ".wal") {
    check(!flock(file.fd, LOCK_EX | LOCK_NB), "Database busy");
    recover();
  }
  Pin pin(Id id) {
    check(id < total, "Invalid page reference");
    ++pages;
    if (dirty.contains(id))
      return dirty.at(id);
    if (cache.contains(id))
      return cache.at(id);
    if (cache.size() == 256) {
      auto it = find_if(cache.begin(), cache.end(),
                        [](auto &e) { return e.second.use_count() == 1; });
      check(it != cache.end(), "All frames pinned");
      cache.erase(it);
    }
    auto b = file.read(block * id);
    verify(id, b);
    return cache[id] = make_shared<Bytes>(move(b));
  }
  void stage(Id id, Bytes b) {
    check(b.size() <= block - 8, "Page full");
    dirty[id] = make_shared<Bytes>(move(b));
    check(dirty.size() <= 4096, "Transaction page limit");
  }
  string journal;
  static void boundary(const char *name) {
#ifdef CRASH_TEST
    const char *point = getenv("MINIDB_CRASH");
    if (point && string(point) == name)
      _exit(86);
#else
    (void)name;
#endif
  }
  void syncDir() {
    auto dir = filesystem::path(journal).parent_path();
    int fd = open(dir.empty() ? "." : dir.c_str(), O_DIRECTORY | O_RDONLY);
    check(fd >= 0, "Directory open failed");
    int result = fsync(fd);
    close(fd);
    check(!result, "Directory sync failed");
  }
  void recover() {
    if (!filesystem::exists(journal))
      return;
    File wal(journal);
    auto len = wal.size();
    check(len >= 12 && len <= 12 + 4096 * (block + 4), "Torn WAL");
    auto bytes = wal.read(0, len);
    Reader r{bytes};
    check(r.num() == 0x314c4157, "Bad WAL version");
    auto count = r.num();
    check(count && len == 12 + count * (block + 4), "Torn WAL length");
    map<Id, Bytes> images;
    while (count--) {
      Id id = r.num();
      auto b = bytes.substr(r.at, block);
      verify(id, b);
      check(images.emplace(id, move(b)).second, "Duplicate WAL page");
      r.at += block;
    }
    check(r.num() == hash32(string_view(bytes).substr(0, len - 4)),
          "Bad WAL checksum");
    for (auto &[id, b] : images) {
      file.write(block * id, b);
      cache.erase(id);
      boundary("first_write");
    }
    file.sync();
    boundary("data_synced");
    check(!unlink(journal.c_str()), "Checkpoint failed");
    syncDir();
    boundary("checkpoint");
  }
  void flush() {
    if (dirty.empty())
      return;
    Bytes log = "WAL1";
    append(log, dirty.size());
    for (auto &[id, b] : dirty) {
      append(log, id);
      log += seal(id, *b);
    }
    append(log, hash32(log));
    string temp = journal + ".tmp";
    File wal(temp);
    check(!ftruncate(wal.fd, 0), "WAL truncate failed");
    wal.write(0, log);
    wal.sync();
    boundary("prepared");
    check(!rename(temp.c_str(), journal.c_str()), "WAL publish failed");
    syncDir();
    boundary("committed");
    recover();
    dirty.clear();
  }
};
