#define MINIAUDIO_IMPLEMENTATION
#include "source/GcLib/pch.h"

#include "DirectSound.hpp"

using namespace gstd;
using namespace directx;

//*******************************************************************
// Custom file-reader decoder callbacks for miniaudio
//*******************************************************************
static ma_result _MaReaderRead(ma_decoder* pDecoder, void* pBufferOut, size_t bytesToRead, size_t* pBytesRead)
{
    auto* reader = (gstd::FileReader*)pDecoder->pUserData;
    *pBytesRead = reader->Read(pBufferOut, (DWORD)bytesToRead);
    return MA_SUCCESS;
}

static ma_result _MaReaderSeek(ma_decoder* pDecoder, ma_int64 byteOffset, ma_seek_origin origin)
{
    auto* reader = (gstd::FileReader*)pDecoder->pUserData;
    size_t newPos = 0;
    switch (origin)
    {
    case ma_seek_origin_start: newPos = (size_t)byteOffset;
        break;
    case ma_seek_origin_current: newPos = reader->GetFilePointer() + (size_t)byteOffset;
        break;
    case ma_seek_origin_end: newPos = reader->GetSize() + (size_t)byteOffset;
        break;
    }
    reader->Seek(newPos);
    return MA_SUCCESS;
}

//*******************************************************************
//DirectSoundManager
//*******************************************************************
DirectSoundManager* DirectSoundManager::thisBase_ = nullptr;

DirectSoundManager::DirectSoundManager()
{
    engineInitialized_ = false;

    CreateSoundDivision(SoundDivision::DIVISION_BGM);
    CreateSoundDivision(SoundDivision::DIVISION_SE);
    CreateSoundDivision(SoundDivision::DIVISION_VOICE);
}

DirectSoundManager::~DirectSoundManager()
{
    Logger::WriteTop("DirectSound: Finalizing.");

    if (threadManage_)
    {
        threadManage_->Stop();
        threadManage_->Join();
    }

    this->Clear();

    if (engineInitialized_)
    {
        ma_engine_uninit(&engine_);
        engineInitialized_ = false;
    }

    panelInfo_ = nullptr;
    thisBase_ = nullptr;
    Logger::WriteTop("DirectSound: Finalized.");
}

bool DirectSoundManager::Initialize(HWND hWnd)
{
    if (thisBase_) return false;

    Logger::WriteTop("DirectSound: Initializing.");

    ma_result result = ma_engine_init(NULL, &engine_);
    if (result != MA_SUCCESS)
    {
        std::wstring err = StringUtility::Format(L"DirectSound: ma_engine_init failure. [%d]", (int)result);
        Logger::WriteTop(err);
        throw wexception(err);
    }
    engineInitialized_ = true;

    // Initialize sound groups for each division
    for (auto& [index, div] : mapDivision_)
    {
        div->Initialize(&engine_);
    }

    // Sound manager thread manages fade, deletion, and the LogWindow Sound panel
    threadManage_.reset(new SoundManageThread(this));
    threadManage_->Start();

    Logger::WriteTop("DirectSound: Initialized.");

    thisBase_ = this;
    return true;
}

void DirectSoundManager::Clear()
{
    try
    {
        Lock lock(lock_);

        for (auto& player : listManagedPlayer_)
        {
            if (player == nullptr)
                continue;
            player->Stop();
        }

        mapSoundSource_.clear();
    }
    catch (...)
    {
    }
}

shared_ptr<SoundSourceData> DirectSoundManager::GetSoundSource(const std::wstring& path, bool bCreate)
{
    shared_ptr<SoundSourceData> res;
    try
    {
        Lock lock(lock_);

        res = _GetSoundSource(path);
        if (res == nullptr && bCreate)
        {
            res = _CreateSoundSource(path);
        }
    }
    catch (...)
    {
    }

    return res;
}

shared_ptr<SoundSourceData> DirectSoundManager::_GetSoundSource(const std::wstring& path)
{
    auto itr = mapSoundSource_.find(path);
    if (itr == mapSoundSource_.end()) return nullptr;
    return itr->second;
}

shared_ptr<SoundSourceData> DirectSoundManager::_CreateSoundSource(std::wstring path)
{
    FileManager* fileManager = FileManager::GetBase();

    shared_ptr<SoundSourceData> res;

    path = PathProperty::GetUnique(path);
    std::wstring pathReduce = PathProperty::ReduceModuleDirectory(path);
    try
    {
        shared_ptr<FileReader> reader = fileManager->GetFileReader(path);
        if (reader == nullptr || !reader->Open())
            throw gstd::wexception(ErrorUtility::GetFileNotFoundErrorMessage(path, true));

        size_t sizeFile = reader->GetSize();
        if (sizeFile <= 64)
            throw gstd::wexception(L"Audio file invalid.");

        byte header[16]{};
        reader->Read(header, sizeof(header));

        SoundFileFormat format = SoundFileFormat::Unknown;
        if (!memcmp(header, "RIFF", 4))
            format = SoundFileFormat::Wave;
        else if (!memcmp(header, "OggS", 4))
            format = SoundFileFormat::Ogg;
        else if (!memcmp(header, "fLaC", 4))
            format = SoundFileFormat::Flac;
        else if (!memcmp(header, "ID3", 3) || (header[0] == 0xFF && (header[1] & 0xE0) == 0xE0))
            format = SoundFileFormat::Mp3;

        if (format == SoundFileFormat::Unknown)
            throw gstd::wexception(L"Unsupported audio format.");

        res = std::make_shared<SoundSourceData>();
        res->path_ = path;
        res->pathHash_ = std::hash<std::wstring>{}(path);
        res->format_ = format;
        res->audioSizeTotal_ = sizeFile; // Will be updated to PCM bytes in CreatePlayer
        res->channels_ = 0;
        res->sampleRate_ = 0;

        {
            Lock lock(lock_);
            mapSoundSource_[path] = res;
        }

        std::wstring str = StringUtility::Format(L"DirectSound: Audio loaded [%s]", pathReduce.c_str());
        Logger::WriteTop(str);
    }
    catch (gstd::wexception& e)
    {
        res = nullptr;
        std::wstring str = StringUtility::Format(L"DirectSound: Audio load failed [%s]\r\n\t%s",
                                                 pathReduce.c_str(), e.what());
        Logger::WriteTop(str);
    }
    return res;
}

shared_ptr<SoundPlayer> DirectSoundManager::CreatePlayer(shared_ptr<SoundSourceData> source)
{
    if (source == nullptr) return nullptr;

    const std::wstring& path = source->path_;
    std::wstring pathReduce = PathProperty::ReduceModuleDirectory(path);

    shared_ptr<SoundPlayer> res;

    try
    {
        FileManager* fileManager = FileManager::GetBase();
        shared_ptr<FileReader> reader = fileManager->GetFileReader(path);
        if (reader == nullptr || !reader->Open())
            throw gstd::wexception(ErrorUtility::GetFileNotFoundErrorMessage(path, true));

        res = std::make_shared<SoundPlayer>();

        // Initialize decoder using our custom file-reader callbacks
        ma_decoder_config decoderConfig = ma_decoder_config_init_default();
        ma_result result = ma_decoder_init(_MaReaderRead, _MaReaderSeek, reader.get(), &decoderConfig, &res->decoder_);
        if (result != MA_SUCCESS)
            throw gstd::wexception(L"ma_decoder_init failure");

        res->nativeSampleRate_ = res->decoder_.outputSampleRate;

        // Update source metadata (populated on first player creation for this source)
        if (source->channels_ == 0)
        {
            source->channels_ = res->decoder_.outputChannels;
            source->sampleRate_ = res->decoder_.outputSampleRate;

            ma_uint64 totalFrames = 0;
            if (ma_decoder_get_length_in_pcm_frames(&res->decoder_, &totalFrames) == MA_SUCCESS && totalFrames > 0)
                source->audioSizeTotal_ = totalFrames * source->channels_ * sizeof(uint16_t);
        }

        // Use streaming for Ogg/FLAC/MP3 or large files; decode into memory for small WAV
        ma_uint32 flags = MA_SOUND_FLAG_NO_SPATIALIZATION;
        bool bStream = (source->format_ != SoundFileFormat::Wave) || (source->audioSizeTotal_ > 1024U * 1024U);
        flags |= bStream ? MA_SOUND_FLAG_STREAM : MA_SOUND_FLAG_DECODE;

        // Get the sound group from the default BGM division (will be overridden by SetSoundDivision)
        ma_sound_group* pGroup = nullptr;

        result = ma_sound_init_from_data_source(&engine_, &res->decoder_, flags, pGroup, &res->sound_);
        if (result != MA_SUCCESS)
        {
            ma_decoder_uninit(&res->decoder_);
            throw gstd::wexception(L"ma_sound_init_from_data_source failure");
        }

        res->soundInitialized_ = true;
        res->reader_ = reader;

        {
            Lock lock(lock_);

            res->manager_ = this;
            res->path_ = path;
            res->pathHash_ = std::hash<std::wstring>{}(path);
            res->soundSource_ = source;

            listManagedPlayer_.push_back(res);
        }
    }
    catch (gstd::wexception& e)
    {
        res = nullptr;
        std::wstring str = StringUtility::Format(L"DirectSound: Sound player create failed [%s]\r\n\t%s",
                                                 pathReduce.c_str(), e.what());
        Logger::WriteTop(str);
    }
    return res;
}

shared_ptr<SoundPlayer> DirectSoundManager::GetPlayer(const std::wstring& path)
{
    shared_ptr<SoundPlayer> res;
    {
        Lock lock(lock_);

        size_t hash = std::hash<std::wstring>{}(path);

        for (auto& player : listManagedPlayer_)
        {
            if (hash == player->GetPathHash())
            {
                res = player;
                break;
            }
        }
    }
    return res;
}

SoundDivision* DirectSoundManager::CreateSoundDivision(int index)
{
    auto itrDiv = mapDivision_.find(index);
    if (itrDiv != mapDivision_.end())
        return itrDiv->second.get();

    auto itr = mapDivision_.insert({index, make_unique<SoundDivision>()});
    return itr.first->second.get();
}

SoundDivision* DirectSoundManager::GetSoundDivision(int index)
{
    auto itrDiv = mapDivision_.find(index);
    if (itrDiv == mapDivision_.end())
        return nullptr;
    return itrDiv->second.get();
}

void DirectSoundManager::SetFadeDeleteAll()
{
    try
    {
        Lock lock(lock_);

        for (auto& player : listManagedPlayer_)
        {
            if (player == nullptr)
                continue;
            player->SetFadeDelete(SoundPlayer::FADE_DEFAULT);
        }
    }
    catch (...)
    {
    }
}

//DirectSoundManager::SoundManageThread
DirectSoundManager::SoundManageThread::SoundManageThread(DirectSoundManager* manager)
{
    _SetOuter(manager);
    timeCurrent_ = 0;
    timePrevious_ = 0;
}

void DirectSoundManager::SoundManageThread::_Run()
{
    DirectSoundManager* manager = _GetOuter();
    while (this->GetStatus() == RUN)
    {
        timeCurrent_ = SystemUtility::GetCpuTime2();

        {
            Lock lock(manager->GetLock());
            _Fade();
            _Arrange();
        }

        if (manager->panelInfo_ != nullptr && this->GetStatus() == RUN)
            manager->panelInfo_->Update(manager);

        timePrevious_ = timeCurrent_;
        ::Sleep(100);
    }
}

void DirectSoundManager::SoundManageThread::_Arrange()
{
    DirectSoundManager* manager = _GetOuter();

    {
        auto* listPlayer = &manager->listManagedPlayer_;
        for (auto itrPlayer = listPlayer->begin(); itrPlayer != listPlayer->end();)
        {
            SoundPlayer* player = itrPlayer->get();
            if (player == nullptr)
            {
                itrPlayer = listPlayer->erase(itrPlayer);
                continue;
            }

            bool bPlaying = player->IsPlaying();
            bool bDelete = player->bDelete_ || (player->bAutoDelete_ && !bPlaying);
            if (!bDelete && (itrPlayer->use_count() == 1))
            {
                bDelete = !bPlaying;
            }

            if (bDelete)
            {
                player->Stop();
                itrPlayer = listPlayer->erase(itrPlayer);
            }
            else ++itrPlayer;
        }
    }
    {
        auto* mapSource = &manager->mapSoundSource_;
        for (auto itrSource = mapSource->begin(); itrSource != mapSource->end();)
        {
            shared_ptr<SoundSourceData> source = itrSource->second;
            if (source == nullptr)
            {
                itrSource = mapSource->erase(itrSource);
                continue;
            }

            bool bDelete = source.use_count() == 2;

            if (bDelete)
            {
                Logger::WriteTop(StringUtility::Format(L"DirectSound: Released data [%s]",
                                                       PathProperty::ReduceModuleDirectory(source->path_).c_str()));
                itrSource = mapSource->erase(itrSource);
            }
            else ++itrSource;
        }
    }
}

void DirectSoundManager::SoundManageThread::_Fade()
{
    DirectSoundManager* manager = _GetOuter();
    uint64_t timeGap = timeCurrent_ - timePrevious_;

    auto* listPlayer = &manager->listManagedPlayer_;
    for (auto itrPlayer = listPlayer->begin(); itrPlayer != listPlayer->end(); ++itrPlayer)
    {
        SoundPlayer* player = itrPlayer->get();
        if (player == nullptr) continue;

        double rateFade = player->GetFadeVolumeRate();
        if (rateFade == 0) continue;

        double rateVolume = player->GetVolumeRate();
        rateFade *= timeGap / 1000.0;
        rateVolume += rateFade;
        player->SetVolumeRate(rateVolume);

        if (rateVolume <= 0 && player->bFadeDelete_)
        {
            player->Stop();
            player->Delete();
        }
    }
}


//*******************************************************************
//SoundInfoPanel
//*******************************************************************
SoundInfoPanel::SoundInfoPanel()
{
}

void SoundInfoPanel::Initialize(const std::string& name)
{
    ILoggerPanel::Initialize(name);
}

void SoundInfoPanel::Update(DirectSoundManager* manager)
{
    if (manager == nullptr)
    {
        listDisplay_.clear();
        return;
    }

    Lock lock(Logger::GetTop()->GetLock());

    auto& mapData = manager->mapSoundSource_;
    listDisplay_.resize(mapData.size());

    int iTex = 0;
    for (auto& [path, data] : mapData)
    {
        int countRef = data.use_count();

        std::wstring fileName = PathProperty::GetFileName(path);
        std::wstring pathReduce = PathProperty::ReduceModuleDirectory(path);

        SoundDisplay displayData = {
            (uintptr_t)data.get(),
            StringUtility::FromAddress((uintptr_t)data.get()),
            STR_MULTI(fileName),
            STR_MULTI(pathReduce),
            countRef,
            data->format_,
            data->audioSizeTotal_,
            data->channels_,
            data->sampleRate_,
        };

        listDisplay_[iTex++] = displayData;
    }

    if (SoundDisplay::imguiSortSpecs)
    {
        if (listDisplay_.size() > 1)
        {
            std::sort(listDisplay_.begin(), listDisplay_.end(), SoundDisplay::Compare);
        }
    }
}

static const char* SoundFormatToString(SoundFileFormat format)
{
    switch (format)
    {
    case SoundFileFormat::Wave: return "wave";
    case SoundFileFormat::Ogg: return "ogg";
    case SoundFileFormat::Mp3: return "mp3";
    case SoundFileFormat::Flac: return "flac";
    }
    return "unknown";
}

void SoundInfoPanel::ProcessGui()
{
    Logger* parent = Logger::GetTop();

    float ht = ImGui::GetContentRegionAvail().y - 16;

    if (ImGui::BeginChild("psound_child_table", ImVec2(0, ht), false, ImGuiWindowFlags_HorizontalScrollbar))
    {
        ImGuiTableFlags flags = ImGuiTableFlags_Reorderable | ImGuiTableFlags_Resizable
            | ImGuiTableFlags_ScrollX | ImGuiTableFlags_ScrollY | ImGuiTableFlags_NoHostExtendX
            | ImGuiTableFlags_RowBg
            | ImGuiTableFlags_Sortable;

        if (ImGui::BeginTable("psound_table", 6, flags))
        {
            ImGui::TableSetupScrollFreeze(0, 1);

            constexpr auto sortDef = ImGuiTableColumnFlags_DefaultSort,
                           sortNone = ImGuiTableColumnFlags_NoSort;
            constexpr auto colFlags = ImGuiTableColumnFlags_WidthStretch;
            ImGui::TableSetupColumn("Address", sortDef, 0, SoundDisplay::Address);
            ImGui::TableSetupColumn("Name", colFlags | sortDef, 120, SoundDisplay::Name);
            ImGui::TableSetupColumn("Path", colFlags | sortDef, 200, SoundDisplay::FullPath);
            ImGui::TableSetupColumn("Uses", sortDef, 0, SoundDisplay::Uses);
            ImGui::TableSetupColumn("Size", colFlags | sortDef, 80, SoundDisplay::Size);
            ImGui::TableSetupColumn("Format", sortDef, 0, SoundDisplay::Format);

            ImGui::TableHeadersRow();

            if (ImGuiTableSortSpecs* specs = ImGui::TableGetSortSpecs())
            {
                if (specs->SpecsDirty)
                {
                    SoundDisplay::imguiSortSpecs = specs;
                    if (listDisplay_.size() > 1)
                    {
                        std::sort(listDisplay_.begin(), listDisplay_.end(), SoundDisplay::Compare);
                    }
                    specs->SpecsDirty = false;
                }
            }

            {
                ImGui::PushFont(parent->GetFont("Arial15"));

#define _SETCOL(_i, _s) ImGui::TableSetColumnIndex(_i); ImGui::Text((_s).c_str());

                ImGuiListClipper clipper;
                clipper.Begin(listDisplay_.size());
                while (clipper.Step())
                {
                    for (size_t i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i)
                    {
                        const SoundDisplay& item = listDisplay_[i];

                        ImGui::TableNextRow();

                        _SETCOL(0, item.strAddress);

                        _SETCOL(1, item.fileName);
                        if (ImGui::IsItemHovered())
                            ImGui::SetTooltip(item.fileName.c_str());

                        _SETCOL(2, item.fullPath);
                        if (ImGui::IsItemHovered())
                            ImGui::SetTooltip(item.fullPath.c_str());

                        _SETCOL(3, std::to_string(item.countRef));

                        _SETCOL(4, STR_FMT("%u KB", item.audioSize / 1024U));
                        if (ImGui::IsItemHovered())
                            ImGui::SetTooltip(std::to_string(item.audioSize).c_str());

                        ImGui::TableSetColumnIndex(5);
                        ImGui::Text(SoundFormatToString(item.format));
                        if (ImGui::IsItemHovered())
                        {
                            ImGui::BeginTooltipEx(ImGuiTooltipFlags_OverridePrevious, ImGuiWindowFlags_None);
                            if (item.channels > 0 && item.sampleRate > 0)
                                ImGui::Text("%u Hz, %u ch", item.sampleRate, item.channels);
                            else
                                ImGui::Text("(metadata pending)");
                            ImGui::EndTooltip();
                        }
                    }
                }

                ImGui::PopFont();

#undef _SETCOL
            }

            ImGui::EndTable();
        }
    }
    ImGui::EndChild();
}

const ImGuiTableSortSpecs* SoundInfoPanel::SoundDisplay::imguiSortSpecs = nullptr;

bool SoundInfoPanel::SoundDisplay::Compare(const SoundDisplay& a, const SoundDisplay& b)
{
    for (int i = 0; i < imguiSortSpecs->SpecsCount; ++i)
    {
        const ImGuiTableColumnSortSpecs* spec = &imguiSortSpecs->Specs[i];

        int rcmp = 0;

#define CASE_SORT(_id, _l, _r) \
case _id: { \
if (_l != _r) rcmp = (_l < _r) ? 1 : -1; \
break; \
}

        switch ((Column)spec->ColumnUserID)
        {
        CASE_SORT(Column::Address, a.address, b.address);
        case Column::Name:
            rcmp = a.fileName.compare(b.fileName);
            break;
        case Column::FullPath:
            rcmp = a.fullPath.compare(b.fullPath);
            break;
        CASE_SORT(Column::Uses, a.countRef, b.countRef);
        CASE_SORT(Column::Format, (int)a.format, (int)b.format);
        CASE_SORT(Column::Size, a.audioSize, b.audioSize);
        }

#undef CASE_SORT

        if (rcmp != 0)
        {
            return spec->SortDirection == ImGuiSortDirection_Ascending
                       ? rcmp < 0
                       : rcmp > 0;
        }
    }

    return a.address < b.address;
}

//*******************************************************************
//SoundDivision
//*******************************************************************
SoundDivision::SoundDivision()
{
    rateVolume_ = 100;
    groupInitialized_ = false;
}

SoundDivision::~SoundDivision()
{
    if (groupInitialized_)
        ma_sound_group_uninit(&group_);
}

bool SoundDivision::Initialize(ma_engine* engine)
{
    if (ma_sound_group_init(engine, 0, NULL, &group_) != MA_SUCCESS)
        return false;
    groupInitialized_ = true;
    // Apply current volume
    ma_sound_group_set_volume(&group_, (float)(rateVolume_ / 100.0));
    return true;
}

void SoundDivision::SetVolumeRate(double rate)
{
    rateVolume_ = rate;
    if (groupInitialized_)
        ma_sound_group_set_volume(&group_, (float)(rate / 100.0));
}

//*******************************************************************
//SoundSourceData
//*******************************************************************
SoundSourceData::SoundSourceData()
{
    path_ = L"";
    pathHash_ = 0;
    Release();
}

void SoundSourceData::Release()
{
    format_ = SoundFileFormat::Unknown;
    audioSizeTotal_ = 0;
    channels_ = 0;
    sampleRate_ = 0;
}

//*******************************************************************
//SoundPlayer
//*******************************************************************
SoundPlayer::SoundPlayer()
{
    soundInitialized_ = false;
    nativeSampleRate_ = 0;

    path_ = L"";
    pathHash_ = 0;

    playStyle_.bLoop_ = false;
    playStyle_.timeLoopStart_ = 0;
    playStyle_.timeLoopEnd_ = 0;
    playStyle_.timeStart_ = -1;
    playStyle_.bResume_ = false;

    bDelete_ = false;
    bFadeDelete_ = false;
    bAutoDelete_ = false;
    rateVolume_ = 100.0;
    rateVolumeFadePerSec_ = 0;

    bPause_ = false;

    division_ = nullptr;
    manager_ = nullptr;
}

SoundPlayer::~SoundPlayer()
{
    if (soundInitialized_)
    {
        ma_sound_uninit(&sound_);
        ma_decoder_uninit(&decoder_);
        soundInitialized_ = false;
    }
}

void SoundPlayer::SetSoundDivision(SoundDivision* div)
{
    division_ = div;
    _ApplyVolume();
}

void SoundPlayer::SetSoundDivision(int index)
{
    Lock lock(lock_);
    DirectSoundManager* manager = DirectSoundManager::GetBase();
    SoundDivision* div = manager->GetSoundDivision(index);
    if (div) SetSoundDivision(div);
}

bool SoundPlayer::Play()
{
    if (!soundInitialized_) return false;
    {
        Lock lock(lock_);

        if (bFadeDelete_)
            SetVolumeRate(100);
        bFadeDelete_ = false;
        SetFade(0);

        if (!playStyle_.bResume_)
            ma_sound_seek_to_pcm_frame(&sound_, (ma_uint64)(std::max(0.0, playStyle_.timeStart_) * nativeSampleRate_));

        ma_sound_set_looping(&sound_, playStyle_.bLoop_ ? MA_TRUE : MA_FALSE);
        if (playStyle_.bLoop_)
        {
            ma_uint64 loopStart = (ma_uint64)(playStyle_.timeLoopStart_ * nativeSampleRate_);
            ma_uint64 loopEnd = (playStyle_.timeLoopEnd_ > 0)
                                    ? (ma_uint64)(playStyle_.timeLoopEnd_ * nativeSampleRate_)
                                    : 0;
            ma_data_source_set_loop_point_in_pcm_frames(ma_sound_get_data_source(&sound_), loopStart, loopEnd);
        }

        ma_sound_start(&sound_);
        bPause_ = false;
    }
    return true;
}

bool SoundPlayer::Stop()
{
    if (!soundInitialized_) return false;
    {
        Lock lock(lock_);
        ma_sound_stop(&sound_);
        ma_sound_seek_to_pcm_frame(&sound_, 0);
        bPause_ = false;
    }
    return true;
}

bool SoundPlayer::IsPlaying()
{
    return soundInitialized_ && ma_sound_is_playing(&sound_);
}

bool SoundPlayer::Seek(double time)
{
    if (!soundInitialized_) return false;
    ma_sound_seek_to_pcm_frame(&sound_, (ma_uint64)(time * nativeSampleRate_));
    return true;
}

bool SoundPlayer::Seek(DWORD sample)
{
    if (!soundInitialized_) return false;
    ma_sound_seek_to_pcm_frame(&sound_, (ma_uint64)sample);
    return true;
}

double SoundPlayer::GetVolumeRate()
{
    return rateVolume_;
}

bool SoundPlayer::SetVolumeRate(double rateVolume)
{
    {
        Lock lock(lock_);
        rateVolume_ = std::clamp(rateVolume, 0.0, 100.0);
        _ApplyVolume();
    }
    return true;
}

void SoundPlayer::_ApplyVolume()
{
    if (!soundInitialized_) return;
    float divVol = division_ ? (float)(division_->GetVolumeRate() / 100.0) : 1.0f;
    ma_sound_set_volume(&sound_, (float)(rateVolume_ / 100.0) * divVol);
}

bool SoundPlayer::SetPanRate(double ratePan)
{
    {
        Lock lock(lock_);
        if (soundInitialized_)
        {
            ratePan = std::clamp(ratePan, -100.0, 100.0);
            ma_sound_set_pan(&sound_, (float)(ratePan / 100.0));
        }
    }
    return true;
}

double SoundPlayer::GetFadeVolumeRate()
{
    double res = 0;
    {
        Lock lock(lock_);
        res = rateVolumeFadePerSec_;
    }
    return res;
}

void SoundPlayer::SetFade(double rateVolumeFadePerSec)
{
    {
        Lock lock(lock_);
        rateVolumeFadePerSec_ = rateVolumeFadePerSec;
    }
}

void SoundPlayer::SetFadeDelete(double rateVolumeFadePerSec)
{
    {
        Lock lock(lock_);
        bFadeDelete_ = true;
        SetFade(rateVolumeFadePerSec);
    }
}

DWORD SoundPlayer::GetCurrentPosition()
{
    if (!soundInitialized_) return 0;
    ma_uint64 cursor = 0;
    ma_sound_get_cursor_in_pcm_frames(&sound_, &cursor);
    return (DWORD)cursor;
}

void SoundPlayer::SetFrequency(DWORD freq)
{
    if (!soundInitialized_ || nativeSampleRate_ == 0) return;
    ma_sound_set_pitch(&sound_, (float)freq / (float)nativeSampleRate_);
}

bool SoundPlayer::GetSamplesFFT(DWORD durationMs, size_t resolution, bool bAutoLog, std::vector<double>& res)
{
    res.resize(resolution, 0);
    return false; // Not supported without direct buffer access
}

std::string SoundPlayer::_ToUtf8(const std::wstring& ws)
{
    if (ws.empty()) return {};
    int sz = WideCharToMultiByte(CP_UTF8, 0, ws.data(), (int)ws.size(), nullptr, 0, nullptr, nullptr);
    std::string out(sz, '\0');
    WideCharToMultiByte(CP_UTF8, 0, ws.data(), (int)ws.size(), out.data(), sz, nullptr, nullptr);
    return out;
}
