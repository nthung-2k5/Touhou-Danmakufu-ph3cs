
#include "StgCommonData.hpp"
#include "StgSystem.hpp"

#include "Core/Log.hpp"

//****************************************************************************
// ScriptCommonDataManager
//****************************************************************************
ScriptCommonDataManager::ScriptCommonDataManager() : defaultArea_(CreateArea(DEFAULT_AREA_NAME)) {}

ScriptCommonDataManager::~ScriptCommonDataManager() { mapData_.clear(); }

void ScriptCommonDataManager::Clear() { mapData_.clear(); }

void ScriptCommonDataManager::Erase(const String &name) {
  auto itr = mapData_.find(name);
  if (itr != mapData_.end()) {
    itr->second->Clear();
    mapData_.erase(itr);
  }
}

ScriptCommonDataManager::DataArea *ScriptCommonDataManager::CreateArea(const String &name) {
  return CreateArea(name, std::make_unique<ScriptCommonDataArea>());
}

ScriptCommonDataManager::DataArea *ScriptCommonDataManager::CreateArea(const String &name, const DataArea &source) {
  return CreateArea(name, std::make_unique<ScriptCommonDataArea>(source));
}

ScriptCommonDataManager::DataArea *ScriptCommonDataManager::CreateArea(const String &name, DataArea_UPtr &&area) {
  auto itr = mapData_.find(name);
  if (itr != mapData_.end()) {
    DNH_LOG_WARNING("ScriptCommonDataManager: Area \"{}\" already exists.", name);
    return itr->second.get();
  }

  auto &inserted = (mapData_[name] = MOVE(area));
  return inserted.get();
}

void ScriptCommonDataManager::CopyArea(const String &nameDest, const String &nameSrc) {
  auto &dataSrc = mapData_[nameSrc];
  auto dataDest = std::make_unique<ScriptCommonDataArea>();

  dataDest->Copy(dataSrc.get());

  CreateArea(nameDest, MOVE(dataDest));
}

ScriptCommonDataManager::DataArea *ScriptCommonDataManager::GetArea(const String &name) {
  auto itr = mapData_.find(name);
  if (itr != mapData_.end()) {
    return itr->second.get();
  }
  return nullptr;
}

void ScriptCommonDataManager::SetArea(const String &name, DataArea_UPtr &&source) { mapData_[name] = MOVE(source); }

void ScriptCommonDataManager::SetArea(const String &name, const DataArea &source) {
  if (auto area = GetArea(name)) {
    *area = source;
  } else {
    CreateArea(name, source);
  }
}

//****************************************************************************
// ScriptCommonDataArea
//****************************************************************************
ScriptCommonDataArea::ScriptCommonDataArea() : verifHash_(DATA_HASH) {}

ScriptCommonDataArea::~ScriptCommonDataArea() {}

void ScriptCommonDataArea::Clear() { mapValue_.clear(); }

Option<ScriptCommonDataArea::MapIter> ScriptCommonDataArea::GetValue(const String &name) {
  auto itr = mapValue_.find(name);
  if (itr != mapValue_.end()) return itr;
  return {};
}

value *ScriptCommonDataArea::GetValueRef(const String &name) {
  auto itr = mapValue_.find(name);
  return GetValueRef(itr);
}

value *ScriptCommonDataArea::GetValueRef(MapIter where) {
  if (where == mapValue_.end()) return nullptr;
  return &where->second;
}

void ScriptCommonDataArea::SetValue(const String &name, value v) { mapValue_[name] = v; }

void ScriptCommonDataArea::SetValue(MapIter where, value v) {
  if (where == mapValue_.end()) return;
  where->second = v;
}

void ScriptCommonDataArea::DeleteValue(const String &name) { mapValue_.erase(name); }

void ScriptCommonDataArea::Copy(ScriptCommonDataArea *source) {
  // Copy assign
  mapValue_ = source->mapValue_;
}

void ScriptCommonDataArea::ReadRecord(RecordBuffer &record) {
  mapValue_.clear();

  for (const String &key : record.getKeyList()) {
    value stored;

    if (auto entry = record.getEntry(key)) {
      MemoryStream &stream = entry->get().getStreamRef();
      if (stream.length() > 0) {
        stream.position(0);
        BinaryReader reader(stream);
        stored = _ReadRecord(reader);
      }
    }

    mapValue_[key] = stored;
  }
}

value ScriptCommonDataArea::_ReadRecord(BinaryReader &reader) {
  script_type_manager *scriptTypeManager = script_type_manager::get_instance();

  const auto kind = reader.read<uint8_t>();

  switch ((type_data::type_kind)kind) {
  case type_data::type_kind::tk_int: {
    return value(scriptTypeManager->get_int_type(), reader.read<int64_t>());
  }
  case type_data::type_kind::tk_float: {
    return value(scriptTypeManager->get_float_type(), reader.read<double>());
  }
  case type_data::type_kind::tk_char: {
    return value(scriptTypeManager->get_char_type(), static_cast<wchar_t>(reader.read<char>()));
  }
  case type_data::type_kind::tk_boolean: {
    return value(scriptTypeManager->get_boolean_type(), reader.read<bool>());
  }
  case type_data::type_kind::tk_array: {
    const auto arrayLength = reader.read<uint32_t>();
    if (arrayLength > 0U) {
      Vec<value> v;
      v.resize(arrayLength);
      for (uint32_t iArray = 0; iArray < arrayLength; iArray++) {
        v[iArray] = _ReadRecord(reader);
      }
      value res;
      res.reset(scriptTypeManager->get_array_type(v[0].get_type()), v);
      return res;
    }
    return value(scriptTypeManager->get_null_array_type(), String());
  }
  default:
    break;
  }

  return value();
}

void ScriptCommonDataArea::WriteRecord(RecordBuffer &record) {
  for (auto &[key, value] : mapValue_) {
    MemoryStream buffer;
    if (value.has_data()) {
      BinaryWriter writer(buffer);
      _WriteRecord(writer, value);
    }

    record.setRecordAsByteBuffer(key, MOVE(buffer));
  }
}

void ScriptCommonDataArea::_WriteRecord(BinaryWriter &writer, const gstd::value &comValue) {
  type_data::type_kind kind = comValue.get_type()->get_kind();

  writer << static_cast<uint8_t>(kind);
  switch (kind) {
  case type_data::type_kind::tk_int:
    writer << static_cast<int64_t>(comValue.as_int());
    break;
  case type_data::type_kind::tk_float:
    writer << static_cast<double>(comValue.as_float());
    break;
  case type_data::type_kind::tk_char:
    writer << static_cast<char>(comValue.as_char());
    break;
  case type_data::type_kind::tk_boolean:
    writer << comValue.as_boolean();
    break;
  case type_data::type_kind::tk_array: {
    const uint32_t arrayLength = comValue.length_as_array();
    writer << arrayLength;
    for (size_t iArray = 0; iArray < arrayLength; iArray++) {
      const value &arrayValue = comValue[iArray];
      _WriteRecord(writer, arrayValue);
    }
    break;
  }
  default:
    break;
  }
}

//****************************************************************************
// ScriptCommonData_Pointer
//****************************************************************************
Option<ScriptCommonData_Pointer> ScriptCommonData_Pointer::From(uint64_t ptr) {
  // TODO: Make this bitness-invariant

  // Pointer format:
  //	63    32				31     0
  //	xxxxxxxx				xxxxxxxx
  //	(ScriptCommonDataArea*) (value*)

  ScriptCommonDataArea *area = (ScriptCommonDataArea *)(ptr >> 32);
  value *data = (value *)(ptr & 0xffffffff);

  ScriptCommonData_Pointer res(area, data);

  if (res.IsValid()) return res;
  return {};
}

ScriptCommonData_Pointer::operator uint64_t() const {
  // TODO: Make this bitness-invariant

  if (IsValid()) return ((uint64_t)area << 32) | (uint64_t)data;
  return 0;
}

bool ScriptCommonData_Pointer::IsValid() const { return area != nullptr && data != nullptr && area->HashValid(); }

// ScriptCommonDataInfoPanel (a debug ImGui panel listing common-data areas/values) is gone - same
// failure shape as StgControlScript.cpp's ScriptInfoPanel: its base class gstd::ILoggerPanel is
// declared nowhere in the repo, and it also called the missing Logger::GetTop()->GetLock() (see
// Common/DnhGcLibImpl.hpp's ELogger-deletion comment for why). Zero external references anywhere
// in the repo (nothing constructed or registered it as a panel), so it was deleted outright - the
// class declaration in StgCommonData.hpp was removed alongside this implementation.
