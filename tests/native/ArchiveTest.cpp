#include <doctest/doctest.h>

#include "TestSupport.hpp"

#include "danmakufu/archive/ArchiveFile.hpp"
#include "danmakufu/archive/FileArchiver.hpp"

using namespace danmakufu;

namespace {
struct SourceFile {
  String path;
  Vec<byte> data;
  ArchiveFileEntry::CompressionType compression;
};

// Writes the files under `baseDir` and packs them into `archivePath`.
void packArchive(const path_t &baseDir, const path_t &archivePath, const Vec<SourceFile> &files) {
  FileArchiver archiver;
  for (const SourceFile &file : files) {
    writeFile(baseDir / file.path, file.data);
    auto entry = std::make_unique<ArchiveFileEntry>(file.path);
    entry->compressionType = file.compression;
    archiver.addEntry(MOVE(entry));
  }
  REQUIRE(archiver.createArchiveFile(baseDir, archivePath, {}, {}));
}

Vec<byte> entryBytes(ArchiveFile &archive, const String &path) {
  const auto entry = archive.entryByPath(path);
  REQUIRE(entry.has_value());
  const Box<MemoryStream> buffer = archive.entryBuffer(entry->get());
  REQUIRE(buffer != nullptr);
  const auto span = buffer->getBuffer();
  return {span.begin(), span.end()};
}

using enum ArchiveFileEntry::CompressionType;
} // namespace

TEST_CASE("archive: files survive a pack/open round trip") {
  const TempDir dir;
  const Vec<SourceFile> files{
    {"readme.txt", repetitiveBytes(5000), ZSTD},
    {"sub/dir/nested.bin", noiseBytes(1500), NONE},
    {"tiny.txt", repetitiveBytes(10), ZSTD}, // below the compression threshold, stored raw
    {"empty.dat", {}, NONE},
  };
  packArchive(dir / "src", dir / "test.dat", files);

  auto opened = ArchiveFile::open(dir / "test.dat");
  REQUIRE(opened.has_value());
  ArchiveFile &archive = *opened;

  CHECK(archive.fileList() == BTreeSet<String>{"readme.txt", "sub/dir/nested.bin", "tiny.txt", "empty.dat"});
  for (const SourceFile &file : files) {
    CAPTURE(file.path);
    CHECK(entryBytes(archive, file.path) == file.data);
  }
}

TEST_CASE("archive: compressible entries are stored smaller, small ones raw") {
  const TempDir dir;
  packArchive(
    dir / "src",
    dir / "test.dat",
    {{"big.txt", repetitiveBytes(20000), ZSTD}, {"tiny.txt", repetitiveBytes(10), ZSTD}}
  );

  auto opened = ArchiveFile::open(dir / "test.dat");
  REQUIRE(opened.has_value());

  const auto big = opened->entryByPath("big.txt");
  REQUIRE(big.has_value());
  CHECK(big->get().compressionType == ZSTD);
  CHECK(big->get().sizeFull == 20000);
  CHECK(big->get().sizeStored < 20000);

  const auto tiny = opened->entryByPath("tiny.txt");
  REQUIRE(tiny.has_value());
  CHECK(tiny->get().compressionType == NONE);
}

TEST_CASE("archive: an entry zstd cannot shrink still round-trips") {
  // Already-compressed assets (png, jpg, ogg) look like noise to zstd: the "compressed" form is
  // larger than the original, and the archiver has to fall back to storing the bytes raw.
  const TempDir dir;
  const Vec<byte> noise = noiseBytes(4096);
  packArchive(dir / "src", dir / "test.dat", {{"photo.jpg", noise, ZSTD}});

  auto opened = ArchiveFile::open(dir / "test.dat");
  REQUIRE(opened.has_value());
  CHECK(entryBytes(*opened, "photo.jpg") == noise);
}

TEST_CASE("archive: missing entries and files") {
  const TempDir dir;
  packArchive(dir / "src", dir / "test.dat", {{"a.txt", repetitiveBytes(300), ZSTD}});

  auto opened = ArchiveFile::open(dir / "test.dat");
  REQUIRE(opened.has_value());
  CHECK_FALSE(opened->entryByPath("nope.txt").has_value());

  CHECK_FALSE(ArchiveFile::open(dir / "does_not_exist.dat").has_value());
}

TEST_CASE("archive: a file that is not an archive is rejected") {
  const TempDir dir;
  writeFile(dir / "fake.dat", repetitiveBytes(4096));
  CHECK_FALSE(ArchiveFile::open(dir / "fake.dat").has_value());

  writeFile(dir / "empty.dat", {});
  CHECK_FALSE(ArchiveFile::open(dir / "empty.dat").has_value());
}

TEST_CASE("archive: a flipped ciphertext byte is detected, not decoded") {
  const TempDir dir;
  packArchive(dir / "src", dir / "test.dat", {{"a.bin", noiseBytes(2000), NONE}});

  Vec<byte> raw = readFile(dir / "test.dat");
  {
    // read the entry's offset while the archive is intact
    auto opened = ArchiveFile::open(dir / "test.dat");
    REQUIRE(opened.has_value());
    const auto entry = opened->entryByPath("a.bin");
    REQUIRE(entry.has_value());
    raw[static_cast<size_t>(entry->get().offsetPos) + 100] ^= byte{0x01};
  }
  writeFile(dir / "tampered.dat", raw);

  auto opened = ArchiveFile::open(dir / "tampered.dat");
  REQUIRE(opened.has_value()); // the entry table is untouched
  const auto entry = opened->entryByPath("a.bin");
  REQUIRE(entry.has_value());
  const Box<MemoryStream> buffer = opened->entryBuffer(entry->get());
  CHECK(buffer.get() == nullptr); // the AEAD tag no longer matches
}

TEST_CASE("archive: a truncated archive fails to open cleanly") {
  const TempDir dir;
  packArchive(dir / "src", dir / "test.dat", {{"a.txt", repetitiveBytes(3000), ZSTD}});

  Vec<byte> raw = readFile(dir / "test.dat");
  REQUIRE(raw.size() > 100);

  // The entry table sits at the end of the file, so losing the tail loses it.
  raw.resize(raw.size() - 20);
  writeFile(dir / "cut.dat", raw);
  CHECK_FALSE(ArchiveFile::open(dir / "cut.dat").has_value());

  // Losing most of the file, including part of the header.
  raw.resize(20);
  writeFile(dir / "stub.dat", raw);
  CHECK_FALSE(ArchiveFile::open(dir / "stub.dat").has_value());
}
