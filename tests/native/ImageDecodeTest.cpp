// decodeImage (graphics/ImageDecode.cpp) from several threads at once: background loads must not hold up a picture the game needs now.
#include <doctest/doctest.h>

#include "danmakufu/graphics/ImageDecode.hpp"

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>

#include <future>
#include <latch>
#include <thread>

using namespace danmakufu;

namespace {
// An image file of width x height pixels of one colour
Vec<byte> imageFile(const bool jpg, const int width, const int height, const u8 red) {
  prepareImageLibrary();
  SDL_Surface *surface = SDL_CreateSurface(width, height, SDL_PIXELFORMAT_RGB24);
  SDL_FillSurfaceRect(surface, nullptr, SDL_MapSurfaceRGB(surface, red, 40, 40));
  SDL_IOStream *io = SDL_IOFromDynamicMem();
  REQUIRE((jpg ? IMG_SaveJPG_IO(surface, io, false, 95) : IMG_SavePNG_IO(surface, io, false)));
  const auto *data = static_cast<const byte *>(
    SDL_GetPointerProperty(SDL_GetIOProperties(io), SDL_PROP_IOSTREAM_DYNAMIC_MEMORY_POINTER, nullptr)
  );
  Vec<byte> bytes(data, data + SDL_TellIO(io));
  SDL_CloseIO(io);
  SDL_DestroySurface(surface);
  return bytes;
}

// A file that is slow to read: reading it says so in `started`, then waits for `release`
class SlowStream final : public MemoryStream {
  std::latch &mStarted;
  std::latch &mRelease;
  bool mWaited = false;

public:
  SlowStream(Vec<byte> file, std::latch &started, std::latch &release)
      : MemoryStream{MOVE(file)}, mStarted{started}, mRelease{release} {}

  SDL::IOStreamRef baseStream() override {
    SDL_IOStreamInterface io;
    SDL_INIT_INTERFACE(&io);
    io.size = [](void *self) { return static_cast<Sint64>(static_cast<SlowStream *>(self)->length()); };
    io.seek = [](void *self, const Sint64 offset, const SDL_IOWhence whence) {
      const SeekOrigin origin = whence == SDL_IO_SEEK_SET   ? SeekOrigin::Begin
                                : whence == SDL_IO_SEEK_CUR ? SeekOrigin::Current
                                                            : SeekOrigin::End;
      return static_cast<Sint64>(static_cast<SlowStream *>(self)->seek(static_cast<isize>(offset), origin));
    };
    io.read = [](void *self, void *buffer, const size_t size, SDL_IOStatus *status) -> size_t {
      auto &stream = *static_cast<SlowStream *>(self);
      if (!stream.mWaited) {
        stream.mWaited = true;
        stream.mStarted.count_down();
        stream.mRelease.wait();
      }
      const size_t got = stream.read(Span<byte>(static_cast<byte *>(buffer), size));
      if (got < size) *status = SDL_IO_STATUS_EOF;
      return got;
    };
    return SDL_OpenIO(&io, this);
  }
};
} // namespace

TEST_CASE("image decode: a picture is decoded while another one still is") {
  std::latch started{1}, release{1};
  SlowStream slowFile{imageFile(false, 8, 8, 200), started, release};
  std::future<Option<DecodedImage>> slow = std::async(std::launch::async, [&] { return decodeImage(slowFile, "slow"); });
  started.wait();

  MemoryStream quickFile{imageFile(false, 4, 2, 100)};
  std::future<Option<DecodedImage>> quick = std::async(std::launch::async, [&] { return decodeImage(quickFile, "quick"); });
  const bool inTime = quick.wait_for(std::chrono::seconds(10)) == std::future_status::ready;
  CHECK(slow.wait_for(std::chrono::seconds(0)) == std::future_status::timeout);
  release.count_down();

  CHECK(inTime);
  const Option<DecodedImage> image = quick.get();
  REQUIRE(image.has_value());
  CHECK(image->width == 4);
  CHECK(image->height == 2);
  CHECK(slow.get().has_value());
}

TEST_CASE("image decode: many threads at once each get their own picture") {
  constexpr int THREADS = 8, ROUNDS = 40;
  std::atomic<int> right{0};
  std::latch go{THREADS};
  Vec<std::thread> threads;
  for (int t = 0; t < THREADS; ++t) {
    const int width = 40 + t;
    const u8 red = static_cast<u8>(20 + t * 30);
    Vec<byte> file = imageFile(t % 2 == 1, width, 30, red);
    threads.emplace_back([&, width, red, file = MOVE(file)] {
      go.arrive_and_wait();
      for (int i = 0; i < ROUNDS; ++i) {
        MemoryStream stream{file};
        const Option<DecodedImage> image = decodeImage(stream, "one of many");
        if (!image || image->width != static_cast<u32>(width) || image->pixels.size() != static_cast<usize>(width) * 30 * 4) continue;
        // (a JPG is only about the colour it was made from)
        const bool sameColour = std::abs(static_cast<int>(image->pixels[0]) - red) <= 3 &&
                                std::abs(static_cast<int>(image->pixels[image->pixels.size() - 4]) - red) <= 3;
        if (sameColour) ++right;
      }
    });
  }
  for (std::thread &thread : threads) thread.join();
  CHECK(right == THREADS * ROUNDS);
}

TEST_CASE("image decode: a file that is no picture gives none") {
  MemoryStream stream{Vec<byte>(64, byte{7})};
  CHECK_FALSE(decodeImage(stream, "no picture").has_value());
}
