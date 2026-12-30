#include "danmakufu/audio/Audio.hpp"

#include "danmakufu/core/Sync.hpp"
#include "danmakufu/core/Time.hpp"

#include "danmakufu/AssetRegistry.hpp"
#include "danmakufu/graphics/Graphics.hpp"
#include "danmakufu/core/Path.hpp"

#include "danmakufu/core/Exception.hpp"
#include "danmakufu/core/Log.hpp"
#include "danmakufu/Engine.hpp"

using namespace danmakufu;

static std::atomic<bool> gMixerAlive{false};

bool danmakufu::audioMixerAlive() { return gMixerAlive.load(std::memory_order::acquire); }

//*******************************************************************
// AudioManager
//*******************************************************************
static constexpr Array<const char *, AUDIO_DIVISION_COUNT> DIVISION_TAGS{"dnh.bgm", "dnh.se", "dnh.voice"};

AudioManager::AudioManager(tf::Executor &executor) : AssetManager{"Audio", executor} {
  DNH_LOG_DEBUG("AudioManager: Initializing");

  if (!MIX_Init()) {
    throw Exception(std::format("AudioManager: MIX_Init failure. [{}]", SDL_GetError()));
  }

  // The default playback device with SDL_mixer's preferred format. Without a device the game keeps
  // running silently (players can't be created) instead of refusing to start.
  mMixer = MIX_CreateMixerDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
  if (mMixer) {
    gMixerAlive.store(true, std::memory_order::release);
  } else {
    DNH_LOG_ERROR("AudioManager: Failed to open the playback device, audio is disabled. [{}]", SDL_GetError());
  }

  DNH_LOG_DEBUG("AudioManager: Initialized");
  for (int i = 0, n = MIX_GetNumAudioDecoders(); i < n; ++i) {
    DNH_LOG_DEBUG("AudioManager: decoder [{}]", MIX_GetAudioDecoder(i));
  }

  mInfoPanel = std::make_shared<AssetInfoPanel<AudioSource>>("Sound", *this, infoColumns());
}

AudioManager::~AudioManager() {
  DNH_LOG_DEBUG("AudioManager: Finalizing");

  waitForWorkers(); // a load still running uses the mixer

  {
    Lock lock(mMutex);
    mOwned.clear();
    mPlayers.clear();
  }

  // Destroys every remaining track, then (MIX_Quit) every MIX_Audio: flip the flag first so the
  // AudioPlayer / AudioSource destructors that run later don't free them a second time.
  gMixerAlive.store(false, std::memory_order::release);
  if (mMixer) MIX_DestroyMixer(mMixer);
  MIX_Quit();

  DNH_LOG_DEBUG("AudioManager: Finalized");
}

AudioManager &AudioManager::instance() { return engine().graphics().assets().audio(); }

Rc<AudioSource> AudioManager::create(const String &path) {
  return getOrCreateFromFile<AudioSource::Loader>(path, mMixer);
}

Rc<AudioSource> AudioManager::createAsync(const String &path) {
  return getOrCreateFromFileAsync<AudioSource::Loader>(path, mMixer);
}

const char *AudioManager::divisionTag(const AudioDivision division) {
  return DIVISION_TAGS[std::clamp(static_cast<int>(division), 0, AUDIO_DIVISION_COUNT - 1)];
}

float AudioManager::divisionVolume(const AudioDivision division) const {
  return mDivisionVolume[std::clamp(static_cast<int>(division), 0, AUDIO_DIVISION_COUNT - 1)];
}

void AudioManager::divisionVolume(const AudioDivision division, const float volume) {
  const int index = std::clamp(static_cast<int>(division), 0, AUDIO_DIVISION_COUNT - 1);
  mDivisionVolume[index] = std::clamp(volume, 0.f, 1.f);

  if (mMixer) MIX_SetTagGain(mMixer, DIVISION_TAGS[index], mDivisionVolume[index]);
}

Rc<AudioPlayer> AudioManager::createPlayer(const Rc<AudioSource> &source, const AudioDivision division) {
  if (!mMixer || !source) return nullptr;

  auto player = std::make_shared<AudioPlayer>(*this, source);
  if (!player->isValid()) return nullptr;

  player->division(division);

  Lock lock(mMutex);
  mPlayers.emplace_back(player);
  return player;
}

Rc<AudioPlayer> AudioManager::playOneShot(
  const Rc<AudioSource> &source, const AudioDivision division, const bool loop, const float loopStart,
  const float loopEnd
) {
  Rc<AudioPlayer> player = createPlayer(source, division);
  if (!player) return nullptr;

  player->autoDelete(true);
  if (loop) {
    player->loop(true);
    player->loopTime(loopStart, loopEnd);
  }
  player->play();

  Lock lock(mMutex);
  mOwned.push_back(player);
  return player;
}

void AudioManager::stopAll(const int fadeMs) {
  Vec<Rc<AudioPlayer>> players;
  {
    Lock lock(mMutex);
    for (const auto &weak : mPlayers) {
      if (Rc<AudioPlayer> player = weak.lock()) players.push_back(MOVE(player));
    }
  }

  for (const auto &player : players) player->stop(fadeMs);
}

void AudioManager::stopPath(const String &path, const int fadeMs) {
  const Option<String> key = Path::sanitize(path);
  if (!key) return;

  Vec<Rc<AudioPlayer>> players;
  {
    Lock lock(mMutex);
    for (const auto &weak : mPlayers) {
      if (Rc<AudioPlayer> player = weak.lock(); player && player->source()->name() == *key) {
        players.push_back(MOVE(player));
      }
    }
  }

  for (const auto &player : players) player->stop(fadeMs);
}

void AudioManager::update() {
  AssetManager::update();

  const auto now = stdch::steady_clock::now();
  const float dt = std::chrono::duration<float>(now - mLastUpdate).count();
  mLastUpdate = now;

  Lock lock(mMutex);

  std::erase_if(mPlayers, [dt](const Weak<AudioPlayer> &weak) {
    const Rc<AudioPlayer> player = weak.lock();
    if (!player) return true;

    player->stepFade(dt);
    return false;
  });

  // Fire-and-forget players go away once they have been started and have run dry.
  std::erase_if(mOwned, [](const Rc<AudioPlayer> &player) {
    return player->mAutoDelete && player->mWasPlaying && !player->isPlaying() && !player->isPaused();
  });
}

//*******************************************************************
// AudioManager info panel columns
//*******************************************************************
static constexpr const char *audioFormatToString(const AudioFileFormat format) {
  switch (format) {
  case AudioFileFormat::Wave:
    return "wave";
  case AudioFileFormat::Ogg:
    return "ogg";
  case AudioFileFormat::MP3:
    return "mp3";
  case AudioFileFormat::Flac:
    return "flac";
  case AudioFileFormat::Opus:
    return "opus";
  default:
    return "unknown";
  }
}

static u64 audioSizeBytes(const Rc<AudioSource> &a) { return a->lengthSamples() * a->channels() * a->bytesPerSample(); }

Vec<AssetColumn<AudioSource>> AudioManager::infoColumns() {
  Vec<AssetColumn<AudioSource>> columns;
  columns.reserve(6);

  // NOTE: every field is spelled out explicitly below, even defaults - see the identical
  // comment in graphics/Texture.cpp::infoColumns() for why.
  columns.push_back(
    {
      .header = "Address",
      .width = 0.f,
      .stretch = true,
      .defaultSort = true,
      .tooltip = false,
      .text = [](const Rc<AudioSource> &a) { return std::format("{}", static_cast<void *>(a.get())); },
      .order = [](const Rc<AudioSource> &a, const Rc<AudioSource> &b) { return a.get() <=> b.get(); },
    }
  );
  columns.push_back(
    {
      .header = "Name",
      .width = 120.f,
      .stretch = true,
      .defaultSort = false,
      .tooltip = true,
      .text = [](const Rc<AudioSource> &a) { return String{Path::fileName(a->name())}; },
      .order = [](
                 const Rc<AudioSource> &a, const Rc<AudioSource> &b
               ) { return Path::fileName(a->name()) <=> Path::fileName(b->name()); },
    }
  );
  columns.push_back(
    {
      .header = "Path",
      .width = 200.f,
      .stretch = true,
      .defaultSort = false,
      .tooltip = true,
      .text = [](const Rc<AudioSource> &a) { return a->name(); },
      .order = [](const Rc<AudioSource> &a, const Rc<AudioSource> &b) { return a->name() <=> b->name(); },
    }
  );
  columns.push_back(
    {
      .header = "Uses",
      .width = 0.f,
      .stretch = false,
      .defaultSort = false,
      .tooltip = false,
      .text = [](const Rc<AudioSource> &a) { return std::to_string(a.use_count() - 1); },
      .order = [](const Rc<AudioSource> &a, const Rc<AudioSource> &b) { return a.use_count() <=> b.use_count(); },
    }
  );
  columns.push_back(
    {
      .header = "Size",
      .width = 80.f,
      .stretch = true,
      .defaultSort = false,
      .tooltip = false,
      .text = [](const Rc<AudioSource> &a) { return std::format("{} KB", audioSizeBytes(a) / 1024U); },
      .order =
        [](const Rc<AudioSource> &a, const Rc<AudioSource> &b) { return audioSizeBytes(a) <=> audioSizeBytes(b); },
    }
  );
  columns.push_back(
    {
      .header = "Format",
      .width = 0.f,
      .stretch = false,
      .defaultSort = false,
      .tooltip = false,
      .text = [](const Rc<AudioSource> &a) { return String{audioFormatToString(a->format())}; },
      .order = [](const Rc<AudioSource> &a, const Rc<AudioSource> &b) { return +a->format() <=> +b->format(); },
    }
  );

  return columns;
}
