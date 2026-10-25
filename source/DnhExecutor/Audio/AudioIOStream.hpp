#pragma once

#include <SDL3/SDL_iostream.h>

namespace danmakufu {
// Wraps an engine Stream (loose file, archive entry, memory) in an SDL_IOStream so SDL_mixer's decoders
// can read through FileManager. The IOStream owns a reference to the Stream and drops it on close, so
// the audio data outlives whoever opened the file. Read-only; the returned stream is seekable.
//
// Not thread-safe by itself: SDL_mixer reads a given IOStream from one thread at a time (the loader
// thread while decoding, later the mixing thread for streamed sources).
inline SDL_IOStream *openAudioIOStream(Rc<Stream> stream) {
  if (!stream) return nullptr;

  SDL_IOStreamInterface iface;
  SDL_INIT_INTERFACE(&iface);

  iface.size = [](void *userdata) -> Sint64 {
    return static_cast<Sint64>((*static_cast<Rc<Stream> *>(userdata))->length());
  };

  iface.seek = [](void *userdata, const Sint64 offset, const SDL_IOWhence whence) -> Sint64 {
    SeekOrigin origin = SeekOrigin::Begin;
    switch (whence) {
    case SDL_IO_SEEK_SET:
      origin = SeekOrigin::Begin;
      break;
    case SDL_IO_SEEK_CUR:
      origin = SeekOrigin::Current;
      break;
    case SDL_IO_SEEK_END:
      origin = SeekOrigin::End;
      break;
    }

    try {
      return static_cast<Sint64>((*static_cast<Rc<Stream> *>(userdata))->seek(static_cast<isize>(offset), origin));
    } catch (...) {
      return -1;
    }
  };

  iface.read = [](void *userdata, void *ptr, const size_t size, SDL_IOStatus *status) -> size_t {
    try {
      const usize count = (*static_cast<Rc<Stream> *>(userdata))->read(Span<byte>{static_cast<byte *>(ptr), size});
      if (count == 0 && size != 0) *status = SDL_IO_STATUS_EOF;
      return count;
    } catch (...) {
      *status = SDL_IO_STATUS_ERROR;
      return 0;
    }
  };

  iface.close = [](void *userdata) -> bool {
    delete static_cast<Rc<Stream> *>(userdata);
    return true;
  };

  auto *holder = new Rc<Stream>(MOVE(stream));
  SDL_IOStream *io = SDL_OpenIO(&iface, holder);
  if (!io) delete holder;
  return io;
}
} // namespace danmakufu
