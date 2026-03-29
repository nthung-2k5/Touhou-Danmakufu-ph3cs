#pragma once

#include "Archive/ArchiveFile.hpp"
#include "Configuration/RecordBuffer.hpp"

#include "Core/Exception.hpp"
#include "Core/Thread.hpp"

namespace danmakufu {
//*******************************************************************
// FileManager
//*******************************************************************
class ManagedFileInputStream;

class FileManager final : public Singleton<FileManager> {
  friend class Singleton;

public:
  class LoadObject;
  class LoadThread;
  class LoadThreadListener;
  class LoadThreadEvent;
  friend ManagedFileInputStream;

private:
  FileManager();
  ~FileManager() override;

  Mutex mMutex;
  Rc<LoadThread> mLoadThread;

  String mBaseDirectory;

  struct ArchiveEntryStore {
    const ArchiveFile *archive;
    const ArchiveFileEntry *entry;
    const Box<MemoryStream> dataStream;
  };

  HashMap<path_t, Box<ArchiveFile>> mArchives;
  BTreeMap<String, ArchiveEntryStore> mArchiveEntries;

public:
  Mutex &getLock() { return mMutex; }

  void setBaseDirectory(const path_t &path);

  void addLoadThreadEvent(const Rc<LoadThreadEvent> &event);
  void addLoadThreadListener(LoadThreadListener *listener);
  void removeLoadThreadListener(LoadThreadListener *listener);
  void waitForLoadThreadComplete();

  bool addArchiveFile(path_t archivePath);
  bool removeArchiveFile(const path_t& archivePath);

  Option<ConstRef<Box<ArchiveFile>>> getArchiveFile(const path_t &archivePath) const;
  Option<ConstRef<ArchiveEntryStore>> getArchiveFileEntry(const path_t &path) const;

  Vec<String> getArchiveFilesInDirectory(const String &directory, bool searchRecursive) const;
  BTreeSet<String> getArchiveSubDirectoriesInDirectory(const String &dir) const;

  bool isArchiveFileExists(const path_t &path) const;
  bool isArchiveDirectoryExists(const path_t &dir) const;

  bool clearArchiveFileCache();

  // Note: the path MUST be in absolute relative form (like a/b/c.txt, no ./, no ../, and especially no drive name or /)
  Rc<Stream> getFileStream(const path_t &path) const;
};

class FileManager::LoadObject {
public:
  virtual ~LoadObject() = default;
};

class FileManager::LoadThread : public WorkerThread {
  Mutex mEventMutex;
  Mutex mListenerMutex;
  ThreadSignal mSignal;

protected:
  void run(std::stop_token token) override;
  // BTreeSet<String> listPath_;
  LinkedList<Rc<LoadThreadEvent>> mEvents;
  LinkedList<LoadThreadListener *> mListeners;

public:
  LoadThread();
  ~LoadThread() override;

  void stop() override;

  bool isLoadThreadComplete();
  bool isLoadThreadExists(const String& path);

  void addEvent(const Rc<LoadThreadEvent> &event);
  void addListener(LoadThreadListener *listener);
  void removeListener(LoadThreadListener *listener);
};

class FileManager::LoadThreadListener {
public:
  virtual ~LoadThreadListener() = default;

  virtual void CallFromLoadThread(Rc<LoadThreadEvent> event) = 0;

  virtual void CancelLoad() {}

  virtual bool CancelLoadComplete() { return true; }

  void WaitForCancel() {
    this->CancelLoad();
    while (!this->CancelLoadComplete())
      ::Sleep(1);
  }
};

class FileManager::LoadThreadEvent {
  LoadThreadListener *mListener;
  String mPath;
  Rc<LoadObject> mSource;

public:
  LoadThreadEvent(LoadThreadListener *listener, const String &path, const Rc<LoadObject> &source) {
    mListener = listener;
    mPath = path;
    mSource = source;
  };

  virtual ~LoadThreadEvent() = default;

  LoadThreadListener *listener() const { return mListener; }

  const String &path() const { return mPath; }

  Rc<LoadObject> source() { return mSource; }
};

//*******************************************************************
// ManagedFileInputStream
//*******************************************************************
// class ManagedFileInputStream : public Stream {
//   enum class Type {
//     NORMAL,
//     ARCHIVED,
//     ARCHIVED_COMPRESSED,
//   };
//
//   Type mType;
//   Rc<Stream> mStream;
//   ArchiveFileEntry *mEntry;
//
//   size_t mOffset{0};
//
// public:
//   ManagedFileInputStream(const Rc<Stream> &stream, ArchiveFileEntry *entry);
//   ~ManagedFileInputStream() override;
//
//   virtual bool Open();
//   virtual void close();
//
//   usize getPosition() override { return mStream->getPosition(); }
//
//   void setPosition(const usize position) override { mStream->setPosition(position); }
//
//   void setLength(usize length) override { throw Exception("Cannot set length on a read-only stream"); }
//
//   usize seek(const usize offset, const SeekOrigin origin) override { return mStream->seek(offset, origin); }
//
//   void flush() override { throw Exception("Cannot flush on a read-only stream"); }
//
//   size_t read(const Span<byte> buffer) override { return mStream->read(buffer); }
//
//   size_t write(const ReadOnlySpan<byte> buffer) override { return mStream->write(buffer); }
//
//   size_t getLength() const override;
//
//   virtual bool isArchived();
//   virtual bool isCompressed();
// };

//*******************************************************************
// SystemValueManager
//*******************************************************************
class SystemValueManager final : Singleton<SystemValueManager> {
  friend class Singleton;

public:
  const static String RECORD_SYSTEM;
  const static String RECORD_SYSTEM_GLOBAL;

private:
  SystemValueManager();
  ~SystemValueManager() override;

  BTreeMap<String, Box<RecordBuffer>> mRecordMap;

public:
  void clearRecordBuffer(const String &key);

  bool exists(const String &key) const;
  bool exists(const String &keyRecord, const String &keyValue) const;

  const RecordBuffer *getRecordBuffer(const String &key) const;
};
} // namespace danmakufu