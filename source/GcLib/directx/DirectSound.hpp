#pragma once

#include "../pch.h"
#include "DxConstant.hpp"

#if defined(DNH_PROJ_EXECUTOR)
#include <miniaudio.h>
#endif

namespace directx
{
    class DirectSoundManager;
    class SoundDivision;
    class SoundInfoPanel;
    class SoundSourceData;
    class SoundPlayer;

    //*******************************************************************
    //DirectSoundManager
    //*******************************************************************
    class DirectSoundManager
    {
    public:
        class SoundManageThread;
        friend SoundManageThread;
        friend SoundInfoPanel;

    private:
        static DirectSoundManager* thisBase_;

    protected:
        ma_engine engine_;
        bool engineInitialized_;

        gstd::CriticalSection lock_;
        unique_ptr<SoundManageThread> threadManage_;

        std::list<shared_ptr<SoundPlayer>> listManagedPlayer_;
        std::map<std::wstring, shared_ptr<SoundSourceData>> mapSoundSource_;
        std::map<int, unique_ptr<SoundDivision>> mapDivision_;

        shared_ptr<SoundInfoPanel> panelInfo_;

        shared_ptr<SoundSourceData> _GetSoundSource(const std::wstring& path);
        shared_ptr<SoundSourceData> _CreateSoundSource(std::wstring path);

    public:
        DirectSoundManager();
        virtual ~DirectSoundManager();

        static DirectSoundManager* GetBase() { return thisBase_; }

        virtual bool Initialize(HWND hWnd);
        void Clear();

        ma_engine* GetEngine() { return &engine_; }
        gstd::CriticalSection& GetLock() { return lock_; }

        shared_ptr<SoundSourceData> GetSoundSource(const std::wstring& path, bool bCreate = false);
        shared_ptr<SoundPlayer> CreatePlayer(shared_ptr<SoundSourceData> source);
        shared_ptr<SoundPlayer> GetPlayer(const std::wstring& path);

        SoundDivision* CreateSoundDivision(int index);
        SoundDivision* GetSoundDivision(int index);

        void SetInfoPanel(shared_ptr<SoundInfoPanel> panel)
        {
            gstd::Lock lock(lock_);
            panelInfo_ = panel;
        }

        void SetFadeDeleteAll();
    };

    class DirectSoundManager::SoundManageThread : public gstd::Thread, public gstd::InnerClass<DirectSoundManager>
    {
        friend DirectSoundManager;

    protected:
        uint64_t timeCurrent_;
        uint64_t timePrevious_;

    protected:
        SoundManageThread(DirectSoundManager* manager);

        void _Run();
        void _Arrange();
        void _Fade();
    };

    //*******************************************************************
    //SoundInfoPanel
    //*******************************************************************
    class SoundInfoPanel : public gstd::ILoggerPanel
    {
        struct SoundDisplay
        {
            enum Column
            {
                Address,
                Name, FullPath,
                Uses, Format, Size,
                _NoSort,
            };

            uintptr_t address;
            std::string strAddress;
            std::string fileName;
            std::string fullPath;
            int countRef;
            SoundFileFormat format;
            uint64_t audioSize;
            uint32_t channels;
            uint32_t sampleRate;

            static const ImGuiTableSortSpecs* imguiSortSpecs;
            static bool IMGUI_CDECL Compare(const SoundDisplay& a, const SoundDisplay& b);
        };

    protected:
        std::vector<SoundDisplay> listDisplay_;

    public:
        SoundInfoPanel();

        virtual void Initialize(const std::string& name);

        virtual void Update()
        {
        };
        void Update(DirectSoundManager* manager);
        virtual void ProcessGui();
    };

    //*******************************************************************
    //SoundDivision
    //*******************************************************************
    class SoundDivision
    {
    public:
        enum
        {
            DIVISION_BGM = 0,
            DIVISION_SE,
            DIVISION_VOICE,
        };

    protected:
        double rateVolume_; // 0~100
        ma_sound_group group_;
        bool groupInitialized_;

    public:
        SoundDivision();
        virtual ~SoundDivision();

        bool Initialize(ma_engine* engine);

        void SetVolumeRate(double rate);
        double GetVolumeRate() { return rateVolume_; }

        ma_sound_group* GetGroup() { return groupInitialized_ ? &group_ : nullptr; }
    };

    //*******************************************************************
    //SoundSourceData
    //*******************************************************************
    class SoundSourceData
    {
    public:
        std::wstring path_;
        size_t pathHash_;

        SoundFileFormat format_;
        uint64_t audioSizeTotal_; // In bytes
        uint32_t channels_;
        uint32_t sampleRate_;

    public:
        SoundSourceData();

        ~SoundSourceData()
        {
        }

        void Release();
    };

    //*******************************************************************
    //SoundPlayer
    //*******************************************************************
    class SoundPlayer
    {
        friend DirectSoundManager;
        friend DirectSoundManager::SoundManageThread;

    public:
        struct PlayStyle
        {
            bool bLoop_; //Loop enable
            double timeLoopStart_; //Loop start (in seconds)
            double timeLoopEnd_; //Loop end (in seconds)
            double timeStart_; //Starting time (in seconds)
            bool bResume_; //Resume playing after Stop and Play?
        };

    public:
        enum
        {
            FADE_DEFAULT = 20,

            INFO_FORMAT = 0,
            INFO_CHANNEL,
            INFO_SAMPLE_RATE,
            INFO_AVG_BYTE_PER_SEC,
            INFO_BLOCK_ALIGN,
            INFO_BIT_PER_SAMPLE,

            INFO_POSITION,
            INFO_POSITION_SAMPLE,
            INFO_LENGTH,
            INFO_LENGTH_SAMPLE,
        };

    protected:
        DirectSoundManager* manager_;
        gstd::CriticalSection lock_;

        SoundDivision* division_;

        std::wstring path_;
        size_t pathHash_;

        shared_ptr<SoundSourceData> soundSource_;
        shared_ptr<gstd::FileReader> reader_;

        ma_sound sound_;
        ma_decoder decoder_;
        bool soundInitialized_;

        ma_uint32 nativeSampleRate_;

        PlayStyle playStyle_;

        bool bPause_;

        bool bDelete_;
        bool bFadeDelete_;
        bool bAutoDelete_; //Allows deletion when the sound ends
        double rateVolume_; //0~100
        double rateVolumeFadePerSec_;

        void _ApplyVolume();
        static std::string _ToUtf8(const std::wstring& ws);

    public:
        SoundPlayer();
        virtual ~SoundPlayer();

        gstd::CriticalSection& GetLock() { return lock_; }

        void SetSoundDivision(SoundDivision* div);
        void SetSoundDivision(int index);

        std::wstring& GetPath() { return path_; }
        size_t GetPathHash() const { return pathHash_; }

        shared_ptr<SoundSourceData> GetSoundSource() { return soundSource_; }

        bool Play();
        bool Stop();
        bool IsPlaying();
        void Delete() { bDelete_ = true; }

        bool Seek(double time);
        bool Seek(DWORD sample);

        void ResetStreamForSeek()
        {
        }

        bool SetVolumeRate(double rateVolume);
        double GetVolumeRate();

        bool SetPanRate(double ratePan);

        void SetFade(double rateVolumeFadePerSec);
        void SetFadeDelete(double rateVolumeFadePerSec);
        double GetFadeVolumeRate();

        void SetAutoDelete(bool bAuto = true) { bAutoDelete_ = bAuto; }

        PlayStyle* GetPlayStyle() { return &playStyle_; }

        DWORD GetCurrentPosition();

        void SetFrequency(DWORD freq);

        bool GetSamplesFFT(DWORD durationMs, size_t resolution, bool bAutoLog, std::vector<double>& res);
    };
}
