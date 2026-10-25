
#include "ScriptClient.hpp"

#include "../../File/FileManager.hpp"
#include "Core/Exception.hpp"
#include "Core/Log.hpp"
#include "Core/Unicode.hpp"

using namespace gstd;

//****************************************************************************
// ScriptEngineData
//****************************************************************************
ScriptEngineData::ScriptEngineData() { encoding_ = Encoding::Type::UNKNOWN; }
ScriptEngineData::~ScriptEngineData() {}
void ScriptEngineData::SetSource(Vec<char> &source) {
  encoding_ = Encoding::Detect(source.data(), source.size());
  // if (encoding_ == Encoding::Type::UTF8BOM) encoding_ = Encoding::Type::UTF8;
  source_ = source;
}

//****************************************************************************
// ScriptEngineCache
//****************************************************************************
ScriptEngineCache::ScriptEngineCache() {}
void ScriptEngineCache::Clear() { cache_.clear(); }
ScriptEngineData *ScriptEngineCache::AddCache(const String &name, Box<ScriptEngineData> &&data) {
  auto &res = (cache_[name] = MOVE(data));
  return res.get();
}
void ScriptEngineCache::RemoveCache(const String &name) {
  auto itrFind = cache_.find(name);
  if (cache_.find(name) != cache_.end()) cache_.erase(itrFind);
}
ScriptEngineData *ScriptEngineCache::GetCache(const String &name) {
  auto itrFind = cache_.find(name);
  if (cache_.find(name) == cache_.end()) return nullptr;
  return itrFind->second.get();
}
bool ScriptEngineCache::IsExists(const String &name) { return cache_.find(name) != cache_.end(); }

//****************************************************************************
// ScriptClientBase
//****************************************************************************
static const Vec<function> commonFunction = {
    // Script functions
    {"GetScriptArgument", ScriptClientBase::Func_GetScriptArgument, 1},
    {"GetScriptArgumentCount", ScriptClientBase::Func_GetScriptArgumentCount, 0},
    {"SetScriptResult", ScriptClientBase::Func_SetScriptResult, 1},

    // Floating point functions
    {"Float_Classify", ScriptClientBase::Float_Classify, 1},
    {"Float_IsNan", ScriptClientBase::Float_IsNan, 1},
    {"Float_IsInf", ScriptClientBase::Float_IsInf, 1},
    {"Float_GetSign", ScriptClientBase::Float_GetSign, 1},
    {"Float_CopySign", ScriptClientBase::Float_CopySign, 2},

    // Math functions
    {"min", ScriptClientBase::Func_Min, 2},
    {"max", ScriptClientBase::Func_Max, 2},
    {"clamp", ScriptClientBase::Func_Clamp, 3},

    {"log", ScriptClientBase::Func_Log, 1},
    {"log2", ScriptClientBase::Func_Log2, 1},
    {"log10", ScriptClientBase::Func_Log10, 1},
    {"logn", ScriptClientBase::Func_LogN, 2},
    {"erf", ScriptClientBase::Func_ErF, 1},
    {"gamma", ScriptClientBase::Func_Gamma, 1},

    // Math functions: Trigonometry
    {"cos", ScriptClientBase::Func_Cos, 1},
    {"sin", ScriptClientBase::Func_Sin, 1},
    {"tan", ScriptClientBase::Func_Tan, 1},
    {"sincos", ScriptClientBase::Func_SinCos, 1},
    {"rcos", ScriptClientBase::Func_RCos, 1},
    {"rsin", ScriptClientBase::Func_RSin, 1},
    {"rtan", ScriptClientBase::Func_RTan, 1},
    {"rsincos", ScriptClientBase::Func_RSinCos, 1},

    {"acos", ScriptClientBase::Func_Acos, 1},
    {"asin", ScriptClientBase::Func_Asin, 1},
    {"atan", ScriptClientBase::Func_Atan, 1},
    {"atan2", ScriptClientBase::Func_Atan2, 2},
    {"racos", ScriptClientBase::Func_RAcos, 1},
    {"rasin", ScriptClientBase::Func_RAsin, 1},
    {"ratan", ScriptClientBase::Func_RAtan, 1},
    {"ratan2", ScriptClientBase::Func_RAtan2, 2},

    // Math functions: Angles
    {"ToDegrees", ScriptClientBase::Func_ToDegrees, 1},
    {"ToRadians", ScriptClientBase::Func_ToRadians, 1},
    {"NormalizeAngle", ScriptClientBase::Func_NormalizeAngle<false>, 1},
    {"NormalizeAngleR", ScriptClientBase::Func_NormalizeAngle<true>, 1},
    {"AngularDistance", ScriptClientBase::Func_AngularDistance<false>, 2},
    {"AngularDistanceR", ScriptClientBase::Func_AngularDistance<true>, 2},
    {"ReflectAngle", ScriptClientBase::Func_ReflectAngle<false>, 2},
    {"ReflectAngleR", ScriptClientBase::Func_ReflectAngle<true>, 2},

    // Math functions: Extra
    {"exp", ScriptClientBase::Func_Exp, 1},
    {"sqrt", ScriptClientBase::Func_Sqrt, 1},
    {"cbrt", ScriptClientBase::Func_Cbrt, 1},
    {"nroot", ScriptClientBase::Func_NRoot, 2},
    {"hypot", ScriptClientBase::Func_Hypot, 2},
    {"distance", ScriptClientBase::Func_Distance, 4},
    {"distancesq", ScriptClientBase::Func_DistanceSq, 4},
    {"dottheta", ScriptClientBase::Func_GapAngle<false>, 4},
    {"rdottheta", ScriptClientBase::Func_GapAngle<true>, 4},

    // Random
    {"rand", ScriptClientBase::Func_Rand, 2},
    {"rand_int", ScriptClientBase::Func_RandI, 2},
    {"prand", ScriptClientBase::Func_RandEff, 2},
    {"prand_int", ScriptClientBase::Func_RandEffI, 2},
    {"psrand", ScriptClientBase::Func_RandEffSet, 1},
    {"count_rand", ScriptClientBase::Func_GetRandCount, 0},
    {"count_prand", ScriptClientBase::Func_GetRandEffCount, 0},
    {"reset_count_rand", ScriptClientBase::Func_ResetRandCount, 0},
    {"reset_count_prand", ScriptClientBase::Func_ResetRandEffCount, 0},

    // Interpolation
    {"Interpolate_Linear", ScriptClientBase::Func_Interpolate<Math::Lerp::Linear<double, double>>, 3},
    {"Interpolate_Smooth", ScriptClientBase::Func_Interpolate<Math::Lerp::Smooth<double, double>>, 3},
    {"Interpolate_Smoother", ScriptClientBase::Func_Interpolate<Math::Lerp::Smoother<double, double>>, 3},
    {"Interpolate_Accelerate", ScriptClientBase::Func_Interpolate<Math::Lerp::Accelerate<double, double>>, 3},
    {"Interpolate_Decelerate", ScriptClientBase::Func_Interpolate<Math::Lerp::Decelerate<double, double>>, 3},
    {"Interpolate_Modulate", ScriptClientBase::Func_Interpolate_Modulate, 4},
    {"Interpolate_Overshoot", ScriptClientBase::Func_Interpolate_Overshoot, 4},
    {"Interpolate_QuadraticBezier", ScriptClientBase::Func_Interpolate_QuadraticBezier, 4},
    {"Interpolate_CubicBezier", ScriptClientBase::Func_Interpolate_CubicBezier, 5},
    {"Interpolate_Hermite", ScriptClientBase::Func_Interpolate_Hermite, 9},
    {"Interpolate_X", ScriptClientBase::Func_Interpolate_X, 4},
    {"Interpolate_X_PackedInt", ScriptClientBase::Func_Interpolate_X_Packed, 4},
    {"Interpolate_X_Angle", ScriptClientBase::Func_Interpolate_X_Angle<false>, 4},
    {"Interpolate_X_AngleR", ScriptClientBase::Func_Interpolate_X_Angle<true>, 4},
    {"Interpolate_X_Array", ScriptClientBase::Func_Interpolate_X_Array, 3},

    // Rotation
    {"Rotate2D", ScriptClientBase::Func_Rotate2D, 3},
    {"Rotate2D", ScriptClientBase::Func_Rotate2D, 5},
    {"Rotate3D", ScriptClientBase::Func_Rotate3D, 6},
    {"Rotate3D", ScriptClientBase::Func_Rotate3D, 9},

    // String functions
    {"ToString", ScriptClientBase::Func_ToString, 1},
    {"IntToString", ScriptClientBase::Func_ItoA, 1},
    {"itoa", ScriptClientBase::Func_ItoA, 1},
    {"rtoa", ScriptClientBase::Func_RtoA, 1},
    {"rtos", ScriptClientBase::Func_RtoS, 2},
    {"vtos", ScriptClientBase::Func_VtoS, 2},
    {"StringFormat", ScriptClientBase::Func_StringFormat, -4}, // 2 fixed + ... -> 3 minimum
    {"atoi", ScriptClientBase::Func_AtoI, 1},
    {"atoi", ScriptClientBase::Func_AtoI, 2}, // Overloaded
    {"ator", ScriptClientBase::Func_AtoR, 1},
    {"TrimString", ScriptClientBase::Func_TrimString, 1},
    {"SplitString", ScriptClientBase::Func_SplitString, 2},
    {"SplitString2", ScriptClientBase::Func_SplitString2, 2},

    {"RegexMatch", ScriptClientBase::Func_RegexMatch, 2},
    {"RegexMatchRepeated", ScriptClientBase::Func_RegexMatchRepeated, 2},
    {"RegexReplace", ScriptClientBase::Func_RegexReplace, 3},

    // Path utilities
    {"GetParentScriptDirectory", ScriptClientBase::Func_GetParentScriptDirectory, 0},
    {"GetCurrentScriptDirectory", ScriptClientBase::Func_GetCurrentScriptDirectory, 0},
    {"GetFilePathList", ScriptClientBase::Func_GetFilePathList, 1},
    {"GetDirectoryList", ScriptClientBase::Func_GetDirectoryList, 1},

    {"GetWorkingDirectory", ScriptClientBase::Func_GetWorkingDirectory, 0},
    {"GetModuleName", ScriptClientBase::Func_GetModuleName, 0},
    {"GetModuleDirectory", ScriptClientBase::Func_GetModuleDirectory, 0},
    {"GetFileDirectory", ScriptClientBase::Func_GetFileDirectory, 1},
    {"GetFileDirectoryFromModule", ScriptClientBase::Func_GetFileDirectoryFromModule, 1},
    {"GetFileTopDirectory", ScriptClientBase::Func_GetFileTopDirectory, 1},
    {"GetFileName", ScriptClientBase::Func_GetFileName, 1},
    {"GetFileNameWithoutExtension", ScriptClientBase::Func_GetFileNameWithoutExtension, 1},
    {"GetFileExtension", ScriptClientBase::Func_GetFileExtension, 1},
    {"IsFileExists", ScriptClientBase::Func_IsFileExists, 1},
    {"IsDirectoryExists", ScriptClientBase::Func_IsDirectoryExists, 1},

    // System time
    {"GetSystemTimeMilliS", ScriptClientBase::Func_GetSystemTimeMilliS, 0},
    {"GetSystemTimeNanoS", ScriptClientBase::Func_GetSystemTimeNanoS, 0},
    {"GetCurrentDateTimeS", ScriptClientBase::Func_GetCurrentDateTimeS, 0},

    // Debug stuff
    {"WriteLog", ScriptClientBase::Func_WriteLog, -2}, // 0 fixed + ... -> 1 minimum
    {"RaiseError", ScriptClientBase::Func_RaiseError, 1},
    {"RaiseMessageWindow", ScriptClientBase::Func_RaiseMessageWindow, 2},
    {"RaiseMessageWindow", ScriptClientBase::Func_RaiseMessageWindow, 3}, // Overloaded
};
static const Vec<constant> commonConstant = {
    constant("NUL", INT64_C(0)),

    constant("INF", INFINITY),
    constant("NAN", NAN),

    // Types for Float_Classify
    constant("FLOAT_TYPE_SUBNORMA", FP_SUBNORMAL),
    constant("FLOAT_TYPE_NORMA", FP_NORMAL),
    constant("FLOAT_TYPE_ZERO", FP_ZERO),
    constant("FLOAT_TYPE_INFINITY", FP_INFINITE),
    constant("FLOAT_TYPE_NAN", FP_NAN),

    // Types for typeof and ftypeof
    constant("VAR_INT", type_data::tk_int),
    constant("VAR_FLOAT", type_data::tk_float),
    constant("VAR_CHAR", type_data::tk_char),
    constant("VAR_BOO", type_data::tk_boolean),
    constant("VAR_ARRAY", type_data::tk_array),
    constant("VAR_STRING", type_data::tk_string),

    // Interpolation modes
    constant("LERP_LINEAR", (int64_t)Math::Lerp::Type::Linear),
    constant("LERP_SMOOTH", (int64_t)Math::Lerp::Type::Smooth),
    constant("LERP_SMOOTHER", (int64_t)Math::Lerp::Type::Smoother),
    constant("LERP_ACCELERATE", (int64_t)Math::Lerp::Type::Accelerate),
    constant("LERP_DECELERATE", (int64_t)Math::Lerp::Type::Decelerate),

    // Math constants
    constant("M_PI", GM_PI),
    constant("M_PI_2", GM_PI_2),
    constant("M_PI_4", GM_PI_4),
    constant("M_PI_X2", GM_PI_X2),
    constant("M_PI_X4", GM_PI_X4),
    constant("M_1_PI", GM_1_PI),
    constant("M_2_PI", GM_2_PI),
    constant("M_SQRTPI", GM_SQRTP),
    constant("M_1_SQRTPI", GM_1_SQRTP),
    constant("M_2_SQRTPI", GM_2_SQRTP),
    constant("M_SQRT2", GM_SQRT2),
    constant("M_SQRT2_2", GM_SQRT2_2),
    constant("M_SQRT2_X2", GM_SQRT2_X2),
    constant("M_E", GM_E),
    constant("M_LOG2E", GM_LOG2E),
    constant("M_LOG10E", GM_LOG10E),
    constant("M_LN2", GM_LN2),
    constant("M_LN10", GM_LN10),
    constant("M_PHI", GM_PHI),
    constant("M_1_PHI", GM_1_PHI),
};

Box<script_type_manager> ScriptClientBase::pTypeManager_ =
    Box<script_type_manager>(new script_type_manager());
uint64_t ScriptClientBase::randCalls_ = 0;
uint64_t ScriptClientBase::prandCalls_ = 0;
ScriptClientBase::ScriptClientBase() {
  bError_ = false;

  engineData_ = nullptr;
  machine_ = nullptr;

  mainThreadID_ = -1;
  idScript_ = ID_SCRIPT_FREE;

  // commonDataManager_.reset(new ScriptCommonDataManager());

  {
    uint32_t seed = monotonicNanoseconds();

    mt_ = std::make_shared<RandProvider>();
    mt_->initialize(seed ^ 0xc3c3c3c3);

    mtEffect_ = std::make_shared<RandProvider>();
    mtEffect_->initialize(((seed ^ 0xf27ea021) << 11) ^ ((seed ^ 0x8b56c1b5) >> 11));
  }

  _AddFunction(&commonFunction);
  _AddConstant(&commonConstant);
  {
    definedMacro_["_DNH_PH3SX_"] = "";
  }

  Reset();
}
ScriptClientBase::~ScriptClientBase() {}

void ScriptClientBase::_AddFunction(const char *name, dnh_func_callback_t f, size_t arguments) {
  function tFunc(name, f, arguments);
  func_.push_back(tFunc);
}
void ScriptClientBase::_AddFunction(const Vec<gstd::function> *f) {
  func_.insert(func_.end(), f->cbegin(), f->cend());
}
void ScriptClientBase::_AddConstant(const Vec<gstd::constant> *c) {
  const_.insert(const_.end(), c->cbegin(), c->cend());
}

void ScriptClientBase::_RaiseError(int line, const String &message) {
  bError_ = true;
  String errorPos = _GetErrorLineSource(line);

  ScriptFileLineMap *mapLine = engineData_->GetScriptFileLineMap();
  ScriptFileLineMap::Entry *entry = mapLine->GetEntry(line);

  int lineOriginal = -1;
  String entryPath = engineData_->GetPath();
  if (entry) {
    lineOriginal = entry->lineEndOriginal_ - (entry->lineEnd_ - line);
    entryPath = entry->path_;
  }

  String fileName = PathProperty::GetFileName(entryPath);
  String str =
      std::format("{}\r\n{}"
                  "\r\n[{} (main={})] "
                  "line-> {}\r\n\r\n↓\r\n{}\r\n～～～",
                  message, entryPath, fileName,
                  PathProperty::GetFileName(engineData_->GetPath()), lineOriginal, errorPos);
  throw Exception(str);
}
void ScriptClientBase::_RaiseErrorFromEngine() {
  int line = engineData_->GetEngine()->get_error_line();
  _RaiseError(line, engineData_->GetEngine()->get_error_message());
}
void ScriptClientBase::_RaiseErrorFromMachine() {
  int line = machine_->get_error_line();
  _RaiseError(line, machine_->get_error_message());
}
String ScriptClientBase::_GetErrorLineSource(int line) {
  if (line == 0) return "";

  Encoding::Type encoding = engineData_->GetEncoding();
  Vec<char> &source = engineData_->GetSource();

  int tLine = 1;

  char *pStr = source.data();
  char *pEnd = pStr + source.size();
  while (pStr < pEnd) {
    if (tLine == line) break;

    if (Encoding::BytesToWChar(pStr, encoding) == L'\n') ++tLine;
    pStr += Encoding::GetCharSize(encoding);
  }

  constexpr size_t DISP_MAX = 256;
  size_t size = std::min(DISP_MAX, (size_t)(pEnd - pStr));
  return Encoding::BytesToWString(pStr, size, encoding);
}
Vec<char> ScriptClientBase::_ParseScriptSource(Vec<char> &source) {
  ScriptFileLineMap *lineMap = engineData_->GetScriptFileLineMap();

  lineMap->Clear();
  ScriptLoader scriptLoader(this, engineData_->GetPath(), source, lineMap);

  scriptLoader.Parse();

  return scriptLoader.GetResult();
}
bool ScriptClientBase::_CreateEngine() {
  Box<script_engine> engine(new script_engine(engineData_->GetSource(), &func_, &const_));
  engineData_->SetEngine(std::move(engine));
  return !engineData_->GetEngine()->get_error();
}
bool ScriptClientBase::SetSourceFromFile(String path) {
  path = PathProperty::GetUnique(path);

  if (auto pFindCache = cache_->GetCache(path)) {
    engineData_ = pFindCache;
    return true;
  }

  // Script not found in cache, create a new entry

  engineData_ = cache_->AddCache(path, std::make_unique<ScriptEngineData>());
  engineData_->SetPath(path);

  Rc<Stream> stream = danmakufu::FileManager::instance().getFileStream(path);
  if (!stream) throw Exception("SetScriptFileSource: " + ErrorUtility::GetFileNotFoundErrorMessage(path, true));

  Vec<char> source(stream->length());
  stream->read(reinterpret_cast<byte *>(source.data()), source.size());
  SetSource(source);

  return true;
}
void ScriptClientBase::SetSource(const String &source) {
  Vec<char> vect;
  vect.resize(source.size());
  memcpy(&vect[0], &source[0], source.size());
  this->SetSource(vect);
}
void ScriptClientBase::SetSource(Vec<char> &source) {
  engineData_->SetSource(source);
  ScriptFileLineMap *mapLine = engineData_->GetScriptFileLineMap();
  mapLine->AddEntry(engineData_->GetPath(), 1, ranges::count(source, '\n') + 1);
}
void ScriptClientBase::Compile() {
  if (engineData_->GetEngine() == nullptr) {
    Vec<char> source = _ParseScriptSource(engineData_->GetSource());
    engineData_->SetSource(source);

    bool bCreateSuccess = _CreateEngine();
    if (!bCreateSuccess) {
      bError_ = true;
      _RaiseErrorFromEngine();
    }
  }

  machine_.reset(new script_machine(engineData_->GetEngine().get()));
  if (machine_->get_error()) {
    bError_ = true;
    _RaiseErrorFromMachine();
  }
  machine_->data = this;
}

void ScriptClientBase::Reset() {
  if (machine_) machine_->reset();
  valueRes_ = value();
}
bool ScriptClientBase::Run() {
  if (bError_) return false;
  machine_->run();
  if (machine_->get_error()) {
    bError_ = true;
    _RaiseErrorFromMachine();
  }
  return true;
}
bool ScriptClientBase::Run(const String &target) {
  if (bError_) return false;

  BTreeMap<String, script_block *>::iterator itrEvent;
  if (!machine_->has_event(target, itrEvent)) {
    _RaiseError(0, std::format("Event doesn't exist. [{}]", target));
  }

  return Run(itrEvent);
}
bool ScriptClientBase::Run(BTreeMap<String, script_block *>::iterator target) {
  if (bError_) return false;

  // Run();
  machine_->call(target);

  if (machine_->get_error()) {
    bError_ = true;
    _RaiseErrorFromMachine();
  }
  return true;
}
bool ScriptClientBase::IsEventExists(const String &name, BTreeMap<String, script_block *>::iterator &res) {
  if (bError_) {
    if (machine_ && machine_->get_error())
      _RaiseErrorFromMachine();
    else if (engineData_->GetEngine()->get_error())
      _RaiseErrorFromEngine();
    return false;
  }
  return machine_->has_event(name, res);
}
size_t ScriptClientBase::GetThreadCount() {
  if (machine_ == nullptr) return 0;
  return machine_->get_thread_count();
}
void ScriptClientBase::SetArgumentValue(value v, int index) {
  if (listValueArg_.size() <= index) {
    listValueArg_.resize(index + 1);
  }
  listValueArg_[index] = v;
}

value ScriptClientBase::CreateStringArrayValue(const Vec<String> &list) {
  script_type_manager *typeManager = script_type_manager::get_instance();
  type_data *type_arr = typeManager->get_array_type(typeManager->get_string_type());

  if (list.size() > 0) {
    Vec<value> res_arr;
    res_arr.resize(list.size());
    for (size_t iVal = 0U; iVal < list.size(); ++iVal) {
      value data = CreateStringValue(list[iVal]);
      res_arr[iVal] = data;
    }

    value res;
    res.reset(type_arr, res_arr);
    return res;
  }

  return value(type_arr, String());
}
value ScriptClientBase::CreateValueArrayValue(const Vec<value> &list) {
  script_type_manager *typeManager = script_type_manager::get_instance();

  if (list.size() > 0) {
    type_data *type_array = typeManager->get_array_type(list[0].get_type());

    Vec<value> res_arr;
    res_arr.resize(list.size());
    for (size_t iVal = 0U; iVal < list.size(); ++iVal) {
      BaseFunction::_append_check_no_convert(machine_.get(), type_array, list[iVal].get_type());
      res_arr[iVal] = list[iVal];
    }

    value res;
    res.reset(type_array, res_arr);
    return res;
  }

  return value(typeManager->get_null_array_type(), String());
}
bool ScriptClientBase::IsFloatValue(value &v) {
  if (!v.has_data()) return false;
  return v.get_type() == script_type_manager::get_float_type();
}
bool ScriptClientBase::IsIntValue(value &v) {
  if (!v.has_data()) return false;
  return v.get_type() == script_type_manager::get_int_type();
}
bool ScriptClientBase::IsBooleanValue(value &v) {
  if (!v.has_data()) return false;
  return v.get_type() == script_type_manager::get_boolean_type();
}
bool ScriptClientBase::IsStringValue(value &v) {
  if (!v.has_data()) return false;
  return v.get_type() == script_type_manager::get_string_type();
}
bool ScriptClientBase::IsArrayValue(value &v) {
  if (!v.has_data()) return false;
  return v.get_type()->get_kind() == type_data::tk_array;
}
bool ScriptClientBase::IsArrayValue(value &v, type_data *element) {
  if (!v.has_data()) return false;
  return v.get_type() == script_type_manager::get_instance()->get_array_type(element);
}
bool ScriptClientBase::IsFloatArrayValue(value &v) {
  if (!v.has_data()) return false;
  return v.get_type() == script_type_manager::get_float_array_type();
}
bool ScriptClientBase::IsIntArrayValue(value &v) {
  if (!v.has_data()) return false;
  return v.get_type() == script_type_manager::get_int_array_type();
}

void ScriptClientBase::CheckRunInMainThread() {
  if (mainThreadID_ < 0) return;
  if (mainThreadID_ != static_cast<int>(SDL_GetCurrentThreadID())) {
    String error = "This function can only be called in the main thread.\r\n";
    machine_->raise_error(error);
  }
}
String ScriptClientBase::_ExtendPath(String path) {
  int line = machine_->get_current_line();
  const String &pathScript = GetEngineData()->GetScriptFileLineMap()->GetPath(line);

  path = StringUtils::replace(path, '\\', '/');
  path = StringUtils::replace(path, "./", pathScript);

  return path;
}

// 共通関数：スクリプト引数結果
value ScriptClientBase::Func_GetScriptArgument(script_machine *machine, int argc, const value *argv) {
  ScriptClientBase *script = (ScriptClientBase *)machine->data;
  int index = argv->as_int();
  if (index < 0 || index >= script->listValueArg_.size()) {
    String error = "Invalid script argument index.\r\n";
    throw Exception(error);
  }
  return script->listValueArg_[index];
}
value ScriptClientBase::Func_GetScriptArgumentCount(script_machine *machine, int argc, const value *argv) {
  ScriptClientBase *script = (ScriptClientBase *)machine->data;
  size_t res = script->listValueArg_.size();
  return script->CreateIntValue(res);
}
value ScriptClientBase::Func_SetScriptResult(script_machine *machine, int argc, const value *argv) {
  ScriptClientBase *script = (ScriptClientBase *)machine->data;
  script->valueRes_ = argv[0];
  return value();
}

// Floating point functions
value ScriptClientBase::Float_Classify(script_machine *machine, int argc, const value *argv) {
  double f = argv[0].as_float();
  return CreateIntValue(std::fpclassify(f));
}
value ScriptClientBase::Float_IsNan(script_machine *machine, int argc, const value *argv) {
  double f = argv[0].as_float();
  return CreateBooleanValue(std::isnan(f));
}
value ScriptClientBase::Float_IsInf(script_machine *machine, int argc, const value *argv) {
  double f = argv[0].as_float();
  return CreateBooleanValue(std::isinf(f));
}
value ScriptClientBase::Float_GetSign(script_machine *machine, int argc, const value *argv) {
  double f = argv[0].as_float();
  return CreateFloatValue(std::signbit(f) ? -1.0 : 1.0);
}
value ScriptClientBase::Float_CopySign(script_machine *machine, int argc, const value *argv) {
  double src = argv[0].as_float();
  double dst = argv[1].as_float();
  return CreateFloatValue(std::copysign(src, dst));
}

// Maths functions
value ScriptClientBase::Func_Min(script_machine *machine, int argc, const value *argv) {
  double v1 = argv[0].as_float();
  double v2 = argv[1].as_float();
  return CreateFloatValue(std::min(v1, v2));
}
value ScriptClientBase::Func_Max(script_machine *machine, int argc, const value *argv) {
  double v1 = argv[0].as_float();
  double v2 = argv[1].as_float();
  return CreateFloatValue(std::max(v1, v2));
}
value ScriptClientBase::Func_Clamp(script_machine *machine, int argc, const value *argv) {
  double v = argv[0].as_float();
  double bound_lower = argv[1].as_float();
  double bound_upper = argv[2].as_float();
  // if (bound_lower > bound_upper) std::swap(bound_lower, bound_upper);
  double res = std::clamp(v, bound_lower, bound_upper);
  return CreateFloatValue(res);
}
value ScriptClientBase::Func_Log(script_machine *machine, int argc, const value *argv) {
  return CreateFloatValue(log(argv->as_float()));
}
value ScriptClientBase::Func_Log2(script_machine *machine, int argc, const value *argv) {
  return CreateFloatValue(log2(argv->as_float()));
}
value ScriptClientBase::Func_Log10(script_machine *machine, int argc, const value *argv) {
  return CreateFloatValue(log10(argv->as_float()));
}
value ScriptClientBase::Func_LogN(script_machine *machine, int argc, const value *argv) {
  double x = argv[0].as_float();
  double base = argv[1].as_float();
  return CreateFloatValue(log(x) / log(base));
}
value ScriptClientBase::Func_ErF(script_machine *machine, int argc, const value *argv) {
  return CreateFloatValue(erf(argv->as_float()));
}
value ScriptClientBase::Func_Gamma(script_machine *machine, int argc, const value *argv) {
  return CreateFloatValue(tgamma(argv->as_float()));
}

value ScriptClientBase::Func_Cos(script_machine *machine, int argc, const value *argv) {
  return CreateFloatValue(cos(Math::DegreeToRadian(argv->as_float())));
}
value ScriptClientBase::Func_Sin(script_machine *machine, int argc, const value *argv) {
  return CreateFloatValue(sin(Math::DegreeToRadian(argv->as_float())));
}
value ScriptClientBase::Func_Tan(script_machine *machine, int argc, const value *argv) {
  return CreateFloatValue(tan(Math::DegreeToRadian(argv->as_float())));
}
value ScriptClientBase::Func_SinCos(script_machine *machine, int argc, const value *argv) {
  ScriptClientBase *script = reinterpret_cast<ScriptClientBase *>(machine->data);

  double scArray[2];
  Math::DoSinCos(Math::DegreeToRadian(argv->as_float()), scArray);

  return script->CreateFloatArrayValue(scArray, 2U);
}

value ScriptClientBase::Func_RCos(script_machine *machine, int argc, const value *argv) {
  return CreateFloatValue(cos(argv->as_float()));
}
value ScriptClientBase::Func_RSin(script_machine *machine, int argc, const value *argv) {
  return CreateFloatValue(sin(argv->as_float()));
}
value ScriptClientBase::Func_RTan(script_machine *machine, int argc, const value *argv) {
  return CreateFloatValue(tan(argv->as_float()));
}
value ScriptClientBase::Func_RSinCos(script_machine *machine, int argc, const value *argv) {
  ScriptClientBase *script = reinterpret_cast<ScriptClientBase *>(machine->data);

  double scArray[2];
  Math::DoSinCos(argv->as_float(), scArray);

  return script->CreateFloatArrayValue(scArray, 2U);
}

value ScriptClientBase::Func_Acos(script_machine *machine, int argc, const value *argv) {
  return CreateFloatValue(Math::RadianToDegree(acos(argv->as_float())));
}
value ScriptClientBase::Func_Asin(script_machine *machine, int argc, const value *argv) {
  return CreateFloatValue(Math::RadianToDegree(asin(argv->as_float())));
}
value ScriptClientBase::Func_Atan(script_machine *machine, int argc, const value *argv) {
  return CreateFloatValue(Math::RadianToDegree(atan(argv->as_float())));
}
value ScriptClientBase::Func_Atan2(script_machine *machine, int argc, const value *argv) {
  return CreateFloatValue(Math::RadianToDegree(atan2(argv[0].as_float(), argv[1].as_float())));
}
value ScriptClientBase::Func_RAcos(script_machine *machine, int argc, const value *argv) {
  return CreateFloatValue(acos(argv->as_float()));
}
value ScriptClientBase::Func_RAsin(script_machine *machine, int argc, const value *argv) {
  return CreateFloatValue(asin(argv->as_float()));
}
value ScriptClientBase::Func_RAtan(script_machine *machine, int argc, const value *argv) {
  return CreateFloatValue(atan(argv->as_float()));
}
value ScriptClientBase::Func_RAtan2(script_machine *machine, int argc, const value *argv) {
  return CreateFloatValue(atan2(argv[0].as_float(), argv[1].as_float()));
}

value ScriptClientBase::Func_Exp(script_machine *machine, int argc, const value *argv) {
  return CreateFloatValue(exp(argv->as_float()));
}
value ScriptClientBase::Func_Sqrt(script_machine *machine, int argc, const value *argv) {
  return CreateFloatValue(sqrt(argv->as_float()));
}
value ScriptClientBase::Func_Cbrt(script_machine *machine, int argc, const value *argv) {
  return CreateFloatValue(cbrt(argv->as_float()));
}
value ScriptClientBase::Func_NRoot(script_machine *machine, int argc, const value *argv) {
  double val = 1.0;
  double _p = argv[1].as_float();
  if (_p != 0.0) val = pow(argv[0].as_float(), 1.0 / _p);
  return CreateFloatValue(val);
}
value ScriptClientBase::Func_Hypot(script_machine *machine, int argc, const value *argv) {
  return CreateFloatValue(hypot(argv[0].as_float(), argv[1].as_float()));
}
value ScriptClientBase::Func_Distance(script_machine *machine, int argc, const value *argv) {
  double dx = argv[2].as_float() - argv[0].as_float();
  double dy = argv[3].as_float() - argv[1].as_float();
  return CreateFloatValue(hypot(dx, dy));
}
value ScriptClientBase::Func_DistanceSq(script_machine *machine, int argc, const value *argv) {
  double dx = argv[2].as_float() - argv[0].as_float();
  double dy = argv[3].as_float() - argv[1].as_float();
  return CreateFloatValue(Math::HypotSq<double>(dx, dy));
}
template <bool USE_RAD> value ScriptClientBase::Func_GapAngle(script_machine *machine, int argc, const value *argv) {
  double dx = argv[2].as_float() - argv[0].as_float();
  double dy = argv[3].as_float() - argv[1].as_float();
  double res = atan2(dy, dx);
  return CreateFloatValue(USE_RAD ? res : Math::RadianToDegree(res));
}

value ScriptClientBase::Func_Rand(script_machine *machine, int argc, const value *argv) {
  ScriptClientBase *script = reinterpret_cast<ScriptClientBase *>(machine->data);
  script->CheckRunInMainThread();
  ++randCalls_;
  double min = argv[0].as_float();
  double max = argv[1].as_float();
  return script->CreateFloatValue(script->mt_->getReal(min, max));
}
value ScriptClientBase::Func_RandI(script_machine *machine, int argc, const value *argv) {
  ScriptClientBase *script = reinterpret_cast<ScriptClientBase *>(machine->data);
  script->CheckRunInMainThread();
  ++randCalls_;
  double min = argv[0].as_int();
  double max = argv[1].as_int() + 0.9999999;
  return script->CreateIntValue(script->mt_->getReal(min, max));
}
value ScriptClientBase::Func_RandEff(script_machine *machine, int argc, const value *argv) {
  ScriptClientBase *script = reinterpret_cast<ScriptClientBase *>(machine->data);
  ++prandCalls_;
  double min = argv[0].as_float();
  double max = argv[1].as_float();
  double res = script->mtEffect_->getReal(min, max);
  return script->CreateFloatValue(res);
}
value ScriptClientBase::Func_RandEffI(script_machine *machine, int argc, const value *argv) {
  ScriptClientBase *script = reinterpret_cast<ScriptClientBase *>(machine->data);
  ++prandCalls_;
  double min = argv[0].as_int();
  double max = argv[1].as_int() + 0.9999999;
  return script->CreateIntValue(script->mtEffect_->getReal(min, max));
}
value ScriptClientBase::Func_RandEffSet(script_machine *machine, int argc, const value *argv) {
  ScriptClientBase *script = reinterpret_cast<ScriptClientBase *>(machine->data);
  int64_t seed = argv[0].as_int();
  uint32_t prseed = (uint32_t)(seed >> 32) ^ (uint32_t)(seed & 0xffffffff);
  script->mtEffect_->initialize(prseed);
  return value();
}
value ScriptClientBase::Func_GetRandCount(script_machine *machine, int argc, const value *argv) {
  return CreateIntValue(randCalls_);
}
value ScriptClientBase::Func_GetRandEffCount(script_machine *machine, int argc, const value *argv) {
  return CreateIntValue(prandCalls_);
}
value ScriptClientBase::Func_ResetRandCount(script_machine *machine, int argc, const value *argv) {
  randCalls_ = 0;
  return value();
}
value ScriptClientBase::Func_ResetRandEffCount(script_machine *machine, int argc, const value *argv) {
  prandCalls_ = 0;
  return value();
}

static value _ScriptValueLerp(script_machine *machine, const value *v1, const value *v2, double vx,
                              double (*lerpFunc)(const double &, const double &, double)) {
  if (v1->get_type()->get_kind() == type_data::type_kind::tk_array &&
      v2->get_type()->get_kind() == type_data::type_kind::tk_array) {
    value res;

    if (v1->length_as_array() != v2->length_as_array()) {
      String err = std::format("Sizes must be the same when interpolating arrays. ({} and {})",
                                v1->length_as_array(), v2->length_as_array());
      machine->raise_error(err);
    } else {
      Vec<value> resArr;
      resArr.resize(v1->length_as_array());
      for (size_t i = 0; i < v1->length_as_array(); ++i) {
        const value *a1 = &(*v1)[i];
        const value *a2 = &(*v2)[i];
        resArr[i] = _ScriptValueLerp(machine, a1, a2, vx, lerpFunc);
      }

      res.reset(v1->get_type(), resArr);
    }

    return res;
  } else {
    return ScriptClientBase::CreateFloatValue(lerpFunc(v1->as_float(), v2->as_float(), vx));
  }
}
template <double (*func)(const double &, const double &, double)>
value ScriptClientBase::Func_Interpolate(script_machine *machine, int argc, const value *argv) {
  double x = argv[2].as_float();
  return _ScriptValueLerp(machine, &argv[0], &argv[1], x, func);
}
value ScriptClientBase::Func_Interpolate_Modulate(script_machine *machine, int argc, const value *argv) {
  double a = argv[0].as_float();
  double b = argv[1].as_float();
  double c = argv[2].as_float();
  double x = argv[3].as_float();

  double y = sin(GM_PI_X2 * x) * GM_1_PI * 0.5;
  double res = a + (x + y * c) * (b - a);

  return CreateFloatValue(res);
}
value ScriptClientBase::Func_Interpolate_Overshoot(script_machine *machine, int argc, const value *argv) {
  double a = argv[0].as_float();
  double b = argv[1].as_float();
  double c = argv[2].as_float();
  double x = argv[3].as_float();

  double y = sin(GM_PI * x) * GM_1_PI;
  double res = a + (x + y * c) * (b - a);

  return CreateFloatValue(res);
}
value ScriptClientBase::Func_Interpolate_QuadraticBezier(script_machine *machine, int argc, const value *argv) {
  double a = argv[0].as_float();
  double b = argv[1].as_float();
  double c = argv[2].as_float();
  double x = argv[3].as_float();

  double y = 1.0 - x;
  double res = (a * y * y) + x * (b * x + c * 2 * y);

  return CreateFloatValue(res);
}
value ScriptClientBase::Func_Interpolate_CubicBezier(script_machine *machine, int argc, const value *argv) {
  double a = argv[0].as_float();
  double b = argv[1].as_float();
  double c1 = argv[2].as_float();
  double c2 = argv[3].as_float();
  double x = argv[4].as_float();

  double y = 1.0 - x;
  double z = y * y;
  double res = (a * y * z) + x * ((b * x * x) + (c1 * c1 * c2 * 3 * z));

  return CreateFloatValue(res);
}
value ScriptClientBase::Func_Interpolate_Hermite(script_machine *machine, int argc, const value *argv) {
  // Start and end points
  double sx = argv[0].as_float();
  double sy = argv[1].as_float();
  double ex = argv[2].as_float();
  double ey = argv[3].as_float();

  // Tangent vectors
  double vsm = argv[4].as_float();                       // start magnitude
  double vsa = Math::DegreeToRadian(argv[5].as_float()); // start angle
  double vem = argv[6].as_float();                       // end magnitude
  double vea = Math::DegreeToRadian(argv[7].as_float()); // end angle

  double x = argv[8].as_float();

  double vec_s[2]; //[sin, cos]
  double vec_e[2]; //[sin, cos]
  vec_s[0] = std::sin(vsa); vec_s[1] = std::cos(vsa);
  vec_e[0] = std::sin(vea); vec_e[1] = std::cos(vea);
  vec_s[0] *= vsm;
  vec_s[1] *= vsm;
  vec_e[0] *= vem;
  vec_e[1] *= vem;

  double x_2 = 2 * x;
  double x2 = x * x;
  double x_s1 = x - 1;
  double x_s1_2 = x_s1 * x_s1;

  double rps = (1 + x_2) * x_s1_2; //(1 + 2t) * (1 - t)^2
  double rpe = x2 * (3 - x_2);     // t^2 * (3 - 2t)
  double rvs = x * x_s1_2;         // t * (1 - t)^2
  double rve = x2 * x_s1;          // t^2 * (t - 1)
  double res_pos[2] = {sx * rps + ex * rpe + vec_s[1] * rvs + vec_e[1] * rve,
                       sy * rps + ey * rpe + vec_s[0] * rvs + vec_e[0] * rve};

  return CreateFloatArrayValue(res_pos, 2U);
}

value ScriptClientBase::Func_Interpolate_X(script_machine *machine, int argc, const value *argv) {
  double x = argv[2].as_float();

  Math::Lerp::Type type = (Math::Lerp::Type)argv[3].as_int();
  auto func = Math::Lerp::GetFunc<double, double>(type);

  return _ScriptValueLerp(machine, &argv[0], &argv[1], x, func);
}
value ScriptClientBase::Func_Interpolate_X_Packed(script_machine *machine, int argc, const value *argv) {
  int64_t a = argv[0].as_int();
  int64_t b = argv[1].as_int();
  double x = argv[2].as_float();

  Math::Lerp::Type type = (Math::Lerp::Type)argv[3].as_int();
  auto lerpFunc = Math::Lerp::GetFunc<int64_t, double>(type);

  /*
  size_t packetSize = argv[4].as_int();
  if (packetSize >= sizeof(int64_t))
          return CreateIntValue(lerpFunc(a, b, x));
  packetSize *= 8U;
  */
  const size_t packetSize = 8U;
  const uint64_t mask = (UINT64_C(1) << packetSize) - 1;

  int64_t res = 0;
  for (size_t i = 0; i < sizeof(int64_t) * 8; i += packetSize) {
    int64_t _a = (a >> i) & mask;
    int64_t _b = (b >> i) & mask;
    if (_a == 0 && _b == 0) continue;
    int64_t tmp = lerpFunc(_a, _b, x) & mask;
    res |= tmp << i;
  }
  return CreateIntValue(res);
}
template <bool USE_RAD>
value ScriptClientBase::Func_Interpolate_X_Angle(script_machine *machine, int argc, const value *argv) {
  double a = argv[0].as_float();
  double b = argv[1].as_float();
  double x = argv[2].as_float();

  Math::Lerp::Type type = (Math::Lerp::Type)argv[3].as_int();
  auto funcLerp = Math::Lerp::GetFunc<double, double>(type);
  auto funcDiff = USE_RAD ? Math::AngleDifferenceRad : Math::AngleDifferenceDeg;
  auto funcNorm = USE_RAD ? Math::NormalizeAngleRad : Math::NormalizeAngleDeg;

  b = a + funcDiff(a, b);

  return CreateFloatValue(funcNorm(funcLerp(a, b, x)));
}
// :souperdying:
value ScriptClientBase::Func_Interpolate_X_Array(script_machine *machine, int argc, const value *argv) {
  BaseFunction::_null_check(machine, argv, argc);

  const value *val = &argv[0];
  type_data *valType = val->get_type();

  if (valType->get_kind() != type_data::tk_array || val->length_as_array() == 0) {
    BaseFunction::_raise_error_unsupported(machine, argv->get_type(), "Interpolate_X_Array");
    return value();
  }

  Vec<value> arr = *(val->as_array_ptr());
  double x = argv[1].as_float();

  size_t len = arr.size();

  x = fmod(fmod(x, len) + len, len);
  int from = floor(x);
  int to = (from + 1) % len;
  x -= from;

  Math::Lerp::Type type = (Math::Lerp::Type)argv[2].as_int();
  auto lerpFunc = Math::Lerp::GetFunc<double, double>(type);

  return _ScriptValueLerp(machine, &arr[from], &arr[to], x, lerpFunc);
}

value ScriptClientBase::Func_Rotate2D(script_machine *machine, int argc, const value *argv) {
  double pos[2] = {argv[0].as_float(), argv[1].as_float()};
  double ang = argv[2].as_float();

  double ox = 0, oy = 0;
  if (argc > 3) {
    ox = argv[3].as_float();
    oy = argv[4].as_float();
  }

  Math::Rotate2D(pos, Math::DegreeToRadian(ang), ox, oy);

  return CreateFloatArrayValue(pos, 2U);
}
value ScriptClientBase::Func_Rotate3D(script_machine *machine, int argc, const value *argv) {
  double x = argv[0].as_float();
  double y = argv[1].as_float();
  double z = argv[2].as_float();

  double sc_x[2];
  double sc_y[2];
  double sc_z[2];
  Math::DoSinCos(-Math::DegreeToRadian(argv[3].as_float()), sc_x);
  Math::DoSinCos(-Math::DegreeToRadian(argv[4].as_float()), sc_y);
  Math::DoSinCos(-Math::DegreeToRadian(argv[5].as_float()), sc_z);

  double ox = 0, oy = 0, oz = 0;
  if (argc > 6) {
    ox = argv[6].as_float();
    oy = argv[7].as_float();
    oz = argv[8].as_float();
  }

  double cx = sc_x[1];
  double sx = sc_x[0];
  double cy = sc_y[1];
  double sy = sc_y[0];
  double cz = sc_z[1];
  double sz = sc_z[0];
  double sx_sy = sx * sy;
  double sx_cy = sx * cy;

  double m11 = cy * cz - sx_sy * sz;
  double m12 = -cx * sz;
  double m13 = sy * cz + sx_cy * sz;
  double m21 = cy * sz + sx_sy * cz;
  double m22 = cx * cz;
  double m23 = sy * sz - sx_cy * cz;
  double m31 = -cx * sy;
  double m32 = sx;
  double m33 = cx * cy;

  x -= ox;
  y -= oy;
  z -= oz;
  double res[3] = {ox + (x * m11 + y * m21 + z * m31), oy + (x * m12 + y * m22 + z * m32),
                   oz + (x * m13 + y * m23 + z * m33)};
  return CreateFloatArrayValue(res, 3U);
}

namespace {
// StringUtility::Format(const char*, ...) doesn't exist anymore (removed in the StringUtility ->
// StringUtils reorganization, see Common/DnhScript.cpp's discovery this session) - unlike the
// std::format sites fixed elsewhere, the format strings below are built at runtime from parsed
// pattern characters (script-authored %-style patterns), not compile-time literals, so
// std::format's compile-time-checked format string can't be used here. This mirrors the old
// function's own vsnprintf-based behavior.
String FormatRuntime(const char *fmt, ...) {
  va_list args;
  va_start(args, fmt);
  va_list argsCopy;
  va_copy(argsCopy, args);
  int size = vsnprintf(nullptr, 0, fmt, argsCopy);
  va_end(argsCopy);
  String result(size > 0 ? static_cast<size_t>(size) : 0, '\0');
  if (size > 0) vsnprintf(result.data(), static_cast<size_t>(size) + 1, fmt, args);
  va_end(args);
  return result;
}

// Same as FormatRuntime, but forwarding an already-built va_list (Func_StringFormat builds one by
// hand from script value args) rather than starting a new variadic call.
String FormatRuntimeV(const char *fmt, va_list args) {
  va_list argsCopy;
  va_copy(argsCopy, args);
  int size = vsnprintf(nullptr, 0, fmt, argsCopy);
  va_end(argsCopy);
  String result(size > 0 ? static_cast<size_t>(size) : 0, '\0');
  if (size > 0) vsnprintf(result.data(), static_cast<size_t>(size) + 1, fmt, args);
  return result;
}

// StringUtility::ConvertWideToMulti/ConvertMultiToWide(ptr, count, Vec<char>&out, codepage) - the
// raw-buffer overloads used by ScriptLoader's #include-file encoding splicing - don't exist
// anymore either. Implemented with Core/Unicode.hpp.
size_t ConvertWideBufferToUtf8(const wchar_t *wstr, size_t wcharCount, Vec<char> &out) {
  const String utf8 = Unicode::toUtf8(std::wstring_view(wstr, wcharCount));
  out.assign(utf8.begin(), utf8.end());
  return out.size();
}

size_t ConvertUtf8BufferToWide(const char *str, size_t byteCount, Vec<char> &out) {
  const std::wstring wide = Unicode::toWide(Str(str, byteCount));
  out.resize(wide.size() * sizeof(wchar_t));
  std::memcpy(out.data(), wide.data(), out.size());
  return wide.size();
}
} // namespace

// 組み込み関数：文字列操作
value ScriptClientBase::Func_ToString(script_machine *machine, int argc, const value *argv) {
  return CreateStringValue(argv->as_string());
}
value ScriptClientBase::Func_ItoA(script_machine *machine, int argc, const value *argv) {
  String res = std::to_string(argv->as_int());
  return CreateStringValue(res);
}
value ScriptClientBase::Func_RtoA(script_machine *machine, int argc, const value *argv) {
  String res = std::to_string(argv->as_float());
  return CreateStringValue(res);
}
value ScriptClientBase::Func_RtoS(script_machine *machine, int argc, const value *argv) {
  String res = "";
  String fmtV = argv[0].as_string();
  double num = argv[1].as_float();

  try {
    bool bF = false;
    int countIS = 0;
    int countI0 = 0;
    int countF = 0;

    for (char ch : fmtV) {
      if (ch == '#')
        countIS++;
      else if (ch == '.' && bF)
        throw false;
      else if (ch == '.')
        bF = true;
      else if (ch == '0') {
        if (bF)
          countF++;
        else
          countI0++;
      }
    }

    String fmt = "";
    if (countI0 > 0 && countF >= 0) {
      fmt += "%0";
      fmt += std::to_string(countI0);
      fmt += ".";
      fmt += std::to_string(countF);
      fmt += "f";
    } else if (countIS > 0 && countF >= 0) {
      fmt += "%";
      fmt += std::to_string(countIS);
      fmt += ".";
      fmt += std::to_string(countF);
      fmt += "f";
    }

    if (fmt.size() > 0) {
      res = FormatRuntime(fmt.c_str(), num);
    }
  } catch (...) {
    res = "[invalid format]";
  }

  return CreateStringValue(res);
}
value ScriptClientBase::Func_VtoS(script_machine *machine, int argc, const value *argv) {
  String res = "";
  String fmtV = argv[0].as_string();

  try {
    int countIS = 0;
    int countI0 = 0;
    int countF = 0;

    auto _IsPattern = [](char ch) -> bool { return ch == 'd' || ch == 's' || ch == 'f'; };

    int advance = 0; // 0:-, 1:0, 2:num, 3:[d,s,f], 4:., 5:num
    for (char ch : fmtV) {
      if (advance == 0 && ch == '-')
        advance = 1;
      else if ((advance == 0 || advance == 1 || advance == 2) && std::isdigit(ch))
        advance = 2;
      else if (advance == 2 && _IsPattern(ch))
        advance = 4;
      else if (advance == 2 && (ch == '.'))
        advance = 5;
      else if (advance == 4 && (ch == '.'))
        advance = 5;
      else if (advance == 5 && std::isdigit(ch))
        advance = 5;
      else if (advance == 5 && _IsPattern(ch))
        advance = 6;
      else
        throw false;
    }

    fmtV = String("%") + fmtV;
    char *fmt = (char *)fmtV.c_str();
    if (strstr(fmt, "d")) {
      fmtV = StringUtils::replace(fmtV, "d", "lld");
      res = FormatRuntime(fmtV.c_str(), argv[1].as_int());
    } else if (strstr(fmt, "f"))
      res = FormatRuntime(fmt, argv[1].as_float());
    else if (strstr(fmt, "s"))
      res = FormatRuntime(fmt, argv[1].as_string().c_str());
  } catch (...) {
    res = "[invalid format]";
  }

  return CreateStringValue(res);
}
value ScriptClientBase::Func_StringFormat(script_machine *machine, int argc, const value *argv) {
  String res = "";

  String srcStr = argv[0].as_string();
  String fmtTypes = argv[1].as_string();

  try {
    if (fmtTypes.size() != argc - 2) throw "[invalid argc]";

    std::list<String> stringCache;
    Vec<byte> fakeVaList;
    char tmp[8]{};

    const value *pValue = &argv[2];
    size_t iMem = 0;
    for (char ch : fmtTypes) {
      size_t cpySize = 0;

      switch (ch) {
      case 'd': // int type
        cpySize = sizeof(int);
        *reinterpret_cast<int *>(tmp) = (int)(pValue->as_int());
        break;
      case 'l': // long int type
        cpySize = sizeof(int64_t);
        *reinterpret_cast<int64_t *>(tmp) = (int64_t)(pValue->as_int());
        break;
      case 'f': // float type - !! VA_LIST PROMOTES FLOATS TO DOUBLES !!
        cpySize = sizeof(double);
        *reinterpret_cast<double *>(tmp) = (double)(pValue->as_float());
        break;
      case 's': // string type
      {
        stringCache.push_back(pValue->as_string());
        cpySize = sizeof(char *);
        *reinterpret_cast<char **>(tmp) = const_cast<char *>(stringCache.back().c_str());
        break;
      }
      default:
        throw "[invalid format]";
      }

      fakeVaList.resize(fakeVaList.size() + cpySize);
      memcpy(fakeVaList.data() + iMem, tmp, cpySize);
      iMem += cpySize;

      ++pValue;
    }

    res = FormatRuntimeV(srcStr.c_str(), reinterpret_cast<va_list>(fakeVaList.data()));
  } catch (const char *err) {
    res = err;
  }

  return CreateStringValue(res);
}
value ScriptClientBase::Func_AtoI(script_machine *machine, int argc, const value *argv) {
  String str = argv[0].as_string();
  int radix = argc > 1 ? argv[1].as_int() : 10;
  int64_t num = strtoll(str.c_str(), nullptr, radix);
  return CreateIntValue(num);
}
value ScriptClientBase::Func_AtoR(script_machine *machine, int argc, const value *argv) {
  String str = argv->as_string();
  double num = atof(str.c_str());
  return CreateFloatValue(num);
}
value ScriptClientBase::Func_TrimString(script_machine *machine, int argc, const value *argv) {
  String res = StringUtils::trim(argv->as_string());
  return CreateStringValue(res);
}
value ScriptClientBase::Func_SplitString(script_machine *machine, int argc, const value *argv) {
  ScriptClientBase *script = reinterpret_cast<ScriptClientBase *>(machine->data);
  Vec<String> list = StringUtils::split(argv[0].as_string(), argv[1].as_string());
  return script->CreateStringArrayValue(list);
}
value ScriptClientBase::Func_SplitString2(script_machine *machine, int argc, const value *argv) {
  // StringUtils has no regex-pattern split (StringUtility::SplitPattern doesn't exist anymore) -
  // implemented directly with std::regex, matching this file's own Func_RegexMatch usage below.
  ScriptClientBase *script = reinterpret_cast<ScriptClientBase *>(machine->data);
  String str = argv[0].as_string();
  String pattern = argv[1].as_string();

  Vec<String> list;
  std::regex re(pattern);
  std::sregex_token_iterator itr(str.begin(), str.end(), re, -1), end;
  for (; itr != end; ++itr) list.push_back(*itr);

  return script->CreateStringArrayValue(list);
}

value ScriptClientBase::Func_RegexMatch(script_machine *machine, int argc, const value *argv) {
  ScriptClientBase *script = reinterpret_cast<ScriptClientBase *>(machine->data);
  String str = argv[0].as_string();
  String pattern = argv[1].as_string();

  Vec<String> res;

  std::smatch base_match;
  if (std::regex_search(str, base_match, std::regex(pattern))) {
    for (const std::ssub_match &itr : base_match) {
      res.push_back(itr.str());
    }
  }

  return script->CreateStringArrayValue(res);
}
value ScriptClientBase::Func_RegexMatchRepeated(script_machine *machine, int argc, const value *argv) {
  ScriptClientBase *script = reinterpret_cast<ScriptClientBase *>(machine->data);
  String str = argv[0].as_string();
  String pattern = argv[1].as_string();

  Vec<gstd::value> valueArrayRes;
  Vec<String> singleArray;

  std::regex reg(pattern);

  auto itrBegin = std::sregex_iterator(str.begin(), str.end(), reg);
  auto itrEnd = std::sregex_iterator();

  for (size_t i = 0; itrBegin != itrEnd; ++itrBegin, ++i) {
    const std::smatch &match = *itrBegin;

    singleArray.clear();
    for (const std::ssub_match &itrMatch : match) {
      singleArray.push_back(itrMatch.str());
    }

    valueArrayRes.push_back(script->CreateStringArrayValue(singleArray));
  }

  return script->CreateValueArrayValue(valueArrayRes);
}
value ScriptClientBase::Func_RegexReplace(script_machine *machine, int argc, const value *argv) {
  ScriptClientBase *script = reinterpret_cast<ScriptClientBase *>(machine->data);
  String str = argv[0].as_string();
  String pattern = argv[1].as_string();
  String replacing = argv[2].as_string();
  return script->CreateStringValue(std::regex_replace(str, std::regex(pattern), replacing));
}

value ScriptClientBase::Func_ToDegrees(script_machine *machine, int argc, const value *argv) {
  return CreateFloatValue(Math::RadianToDegree(argv->as_float()));
}
value ScriptClientBase::Func_ToRadians(script_machine *machine, int argc, const value *argv) {
  return CreateFloatValue(Math::DegreeToRadian(argv->as_float()));
}
template <bool USE_RAD>
value ScriptClientBase::Func_NormalizeAngle(script_machine *machine, int argc, const value *argv) {
  double ang = argv->as_float();
  auto func = USE_RAD ? Math::NormalizeAngleRad : Math::NormalizeAngleDeg;
  return CreateFloatValue(func(ang));
}
template <bool USE_RAD>
value ScriptClientBase::Func_AngularDistance(script_machine *machine, int argc, const value *argv) {
  double angFrom = argv[0].as_float();
  double angTo = argv[1].as_float();
  auto func = USE_RAD ? Math::AngleDifferenceRad : Math::AngleDifferenceDeg;
  return CreateFloatValue(func(angFrom, angTo));
}
template <bool USE_RAD>
value ScriptClientBase::Func_ReflectAngle(script_machine *machine, int argc, const value *argv) {
  double angRay = argv[0].as_float();
  double angSurf = argv[1].as_float();
  auto func = USE_RAD ? Math::NormalizeAngleRad : Math::NormalizeAngleDeg;
  return CreateFloatValue(func(2 * angSurf - angRay));
}

// 共通関数：パス関連
value ScriptClientBase::Func_GetParentScriptDirectory(script_machine *machine, int argc, const value *argv) {
  ScriptClientBase *script = reinterpret_cast<ScriptClientBase *>(machine->data);
  const String &path = script->GetEngineData()->GetPath();
  String res = PathProperty::GetFileDirectory(path);
  return script->CreateStringValue(res);
}
value ScriptClientBase::Func_GetCurrentScriptDirectory(script_machine *machine, int argc, const value *argv) {
  ScriptClientBase *script = reinterpret_cast<ScriptClientBase *>(machine->data);
  int line = machine->get_current_line();
  const String &path = script->GetEngineData()->GetScriptFileLineMap()->GetPath(line);
  String res = PathProperty::GetFileDirectory(path);
  return script->CreateStringValue(res);
}
value ScriptClientBase::Func_GetFilePathList(script_machine *machine, int argc, const value *argv) {
  ScriptClientBase *script = reinterpret_cast<ScriptClientBase *>(machine->data);
  String dir = PathProperty::GetFileDirectory(argv->as_string());
  Vec<String> listDir = File::GetFilePathList(dir);
  return script->CreateStringArrayValue(listDir);
}
value ScriptClientBase::Func_GetDirectoryList(script_machine *machine, int argc, const value *argv) {
  ScriptClientBase *script = reinterpret_cast<ScriptClientBase *>(machine->data);
  String dir = PathProperty::GetFileDirectory(argv->as_string());
  Vec<String> listDir = File::GetDirectoryPathList(dir);
  return script->CreateStringArrayValue(listDir);
}

// Path utility
value ScriptClientBase::Func_GetWorkingDirectory(script_machine *machine, int argc, const value *argv) {
  return ScriptClientBase::CreateStringValue(std::filesystem::current_path().generic_string());
}
value ScriptClientBase::Func_GetModuleName(script_machine *machine, int argc, const value *argv) {
  const String &res = PathProperty::GetModuleName();
  return ScriptClientBase::CreateStringValue(res);
}
value ScriptClientBase::Func_GetModuleDirectory(script_machine *machine, int argc, const value *argv) {
  const String &res = PathProperty::GetModuleDirectory();
  return ScriptClientBase::CreateStringValue(res);
}
value ScriptClientBase::Func_GetFileDirectory(script_machine *machine, int argc, const value *argv) {
  String res = PathProperty::GetFileDirectory(argv->as_string());
  return ScriptClientBase::CreateStringValue(res);
}
value ScriptClientBase::Func_GetFileDirectoryFromModule(script_machine *machine, int argc, const value *argv) {
  String res = PathProperty::GetDirectoryWithoutModuleDirectory(argv->as_string());
  return ScriptClientBase::CreateStringValue(res);
}
value ScriptClientBase::Func_GetFileTopDirectory(script_machine *machine, int argc, const value *argv) {
  String res = PathProperty::GetDirectoryName(argv->as_string());
  return ScriptClientBase::CreateStringValue(res);
}
value ScriptClientBase::Func_GetFileName(script_machine *machine, int argc, const value *argv) {
  String res = PathProperty::GetFileName(argv->as_string());
  return ScriptClientBase::CreateStringValue(res);
}
value ScriptClientBase::Func_GetFileNameWithoutExtension(script_machine *machine, int argc, const value *argv) {
  String res = PathProperty::GetFileNameWithoutExtension(argv->as_string());
  return ScriptClientBase::CreateStringValue(res);
}
value ScriptClientBase::Func_GetFileExtension(script_machine *machine, int argc, const value *argv) {
  String res = PathProperty::GetFileExtension(argv->as_string());
  return ScriptClientBase::CreateStringValue(res);
}
value ScriptClientBase::Func_IsFileExists(script_machine *machine, int argc, const value *argv) {
  // gstd::FileManager::IsArchiveFileExists doesn't exist anymore - the new danmakufu::FileManager
  // already checks both real files and archive-contained ones in one fileExists() call.
  String path = argv->as_string();
  bool res = File::IsExists(path) || danmakufu::FileManager::instance().fileExists(PathProperty::GetUnique(path));
  return ScriptClientBase::CreateBooleanValue(res);
}
value ScriptClientBase::Func_IsDirectoryExists(script_machine *machine, int argc, const value *argv) {
  String dir = argv->as_string();
  bool res = File::IsDirectory(dir) || danmakufu::FileManager::instance().directoryExists(PathProperty::GetUnique(dir));
  return ScriptClientBase::CreateBooleanValue(res);
}

// 共通関数：時刻関連
value ScriptClientBase::Func_GetSystemTimeMilliS(script_machine *machine, int argc, const value *argv) {
  auto duration = std::chrono::system_clock::now().time_since_epoch();
  int64_t time = std::chrono::duration_cast<std::chrono::milliseconds>(duration).count();
  return ScriptClientBase::CreateIntValue(time);
}
value ScriptClientBase::Func_GetSystemTimeNanoS(script_machine *machine, int argc, const value *argv) {
  auto duration = std::chrono::system_clock::now().time_since_epoch();
  int64_t time = std::chrono::duration_cast<std::chrono::nanoseconds>(duration).count();
  return ScriptClientBase::CreateIntValue(time);
}
value ScriptClientBase::Func_GetCurrentDateTimeS(script_machine *machine, int argc, const value *argv) {
  const auto date = LocalDateTime::now();

  String strDateTime = std::format("{:04}{:02}{:02}{:02}{:02}{:02}", date.wYear, date.wMonth, date.wDay,
                                    date.wHour, date.wMinute, date.wSecond);

  return ScriptClientBase::CreateStringValue(strDateTime);
}

// 共通関数：デバッグ関連
value ScriptClientBase::Func_WriteLog(script_machine *machine, int argc, const value *argv) {
  String msg = "";
  for (int i = 0; i < argc;) {
    msg += argv[i].as_string();
    if ((++i) >= argc) break;
    msg += ",";
  }
  DNH_LOG_INFO("{}", msg);
  return value();
}
value ScriptClientBase::Func_RaiseError(script_machine *machine, int argc, const value *argv) {
  ScriptClientBase *script = reinterpret_cast<ScriptClientBase *>(machine->data);
  String msg = argv->as_string();
  script->RaiseError(msg);

  return value();
}
namespace {
// RaiseMessageWindow's `flags` argument and result keep the Win32 MessageBox numbering that scripts
// already use (MB_* in, ID* out); only the window itself is SDL's.
enum MessageBoxResult : int {
  ID_OK = 1,
  ID_CANCEL = 2,
  ID_ABORT = 3,
  ID_RETRY = 4,
  ID_IGNORE = 5,
  ID_YES = 6,
  ID_NO = 7,
  ID_TRYAGAIN = 10,
  ID_CONTINUE = 11,
};

struct MessageBoxButton {
  int id;
  const char *text;
};

// The buttons of each MB_* button type (the low nibble of the flags), in Win32's order.
Vec<MessageBoxButton> messageBoxButtons(const int type) {
  switch (type) {
  case 1: // MB_OKCANCEL
    return {{ID_OK, "OK"}, {ID_CANCEL, "Cancel"}};
  case 2: // MB_ABORTRETRYIGNORE
    return {{ID_ABORT, "Abort"}, {ID_RETRY, "Retry"}, {ID_IGNORE, "Ignore"}};
  case 3: // MB_YESNOCANCEL
    return {{ID_YES, "Yes"}, {ID_NO, "No"}, {ID_CANCEL, "Cancel"}};
  case 4: // MB_YESNO
    return {{ID_YES, "Yes"}, {ID_NO, "No"}};
  case 5: // MB_RETRYCANCEL
    return {{ID_RETRY, "Retry"}, {ID_CANCEL, "Cancel"}};
  case 6: // MB_CANCELTRYCONTINUE
    return {{ID_CANCEL, "Cancel"}, {ID_TRYAGAIN, "Try Again"}, {ID_CONTINUE, "Continue"}};
  default: // MB_OK
    return {{ID_OK, "OK"}};
  }
}

// Shows a blocking message box and returns the ID* of the pressed button (0 if it could not be shown).
int showMessageBox(const String &title, const String &message, const int64_t flags) {
  const Vec<MessageBoxButton> buttons = messageBoxButtons(static_cast<int>(flags & 0xF));

  // MB_DEFBUTTON1..4 (0x000, 0x100, 0x200, 0x300)
  const auto defaultIndex = std::min(static_cast<size_t>((flags >> 8) & 0x3), buttons.size() - 1);

  // Closing the window counts as the "cancel" answer: Cancel, else No, else the only button.
  int escapeId = buttons.front().id;
  for (const auto &button : buttons) {
    if (button.id == ID_CANCEL) {
      escapeId = ID_CANCEL;
      break;
    }
    if (button.id == ID_NO) escapeId = ID_NO;
  }

  Vec<SDL_MessageBoxButtonData> sdlButtons;
  for (size_t i = 0; i < buttons.size(); ++i) {
    SDL_MessageBoxButtonData data{};
    if (i == defaultIndex) data.flags |= SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT;
    if (buttons[i].id == escapeId) data.flags |= SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT;
    data.buttonID = buttons[i].id;
    data.text = buttons[i].text;
    sdlButtons.push_back(data);
  }

  SDL_MessageBoxFlags icon = SDL_MESSAGEBOX_INFORMATION; // MB_ICONINFORMATION (0x40), or no icon
  switch (flags & 0xF0) {
  case 0x10: // MB_ICONERROR
    icon = SDL_MESSAGEBOX_ERROR;
    break;
  case 0x30: // MB_ICONWARNING
    icon = SDL_MESSAGEBOX_WARNING;
    break;
  default: // MB_ICONQUESTION (0x20) has no SDL counterpart
    break;
  }

  SDL_MessageBoxData box{};
  box.flags = icon;
  box.title = title.c_str();
  box.message = message.c_str();
  box.numbuttons = static_cast<int>(sdlButtons.size());
  box.buttons = sdlButtons.data();

  int pressed = -1;
  if (!SDL_ShowMessageBox(&box, &pressed)) return 0;
  return pressed < 0 ? escapeId : pressed;
}
} // namespace

value ScriptClientBase::Func_RaiseMessageWindow(script_machine *machine, int argc, const value *argv) {
  String title = argv[0].as_string();
  String message = argv[1].as_string();

  // Only the button type, icon and default button are honored; the Win32-only modality and
  // desktop flags that scripts could never use anyway are ignored.
  const int64_t flags = argc == 3 ? argv[2].as_int() : 0;

  return ScriptClientBase::CreateIntValue(showMessageBox(title, message, flags));
}

//****************************************************************************
// ScriptLoader
//****************************************************************************
ScriptLoader::ScriptLoader(ScriptClientBase *script, const String &path, Vec<char> &source,
                           ScriptFileLineMap *mapLine) {
  script_ = script;

  pathSource_ = path;

  src_ = source;
  scanner_.reset(new Scanner(src_));
  encoding_ = scanner_->GetEncoding();
  charSize_ = Encoding::GetCharSize(encoding_);

  mapLine_ = mapLine;
}

void ScriptLoader::_RaiseError(int line, const String &err) {
  script_->engineData_->SetSource(src_);
  script_->_RaiseError(line, err);
}
// The debug dump of the preprocessed script (temp/script_*.dnh) was already disabled by an early
// return and depended on the removed File class - removed.
void ScriptLoader::_DumpRes() {}

void ScriptLoader::_ResetScanner(size_t iniReadPos) {
  scanner_.reset(new Scanner(src_));
  scanner_->SetCurrentPointer(iniReadPos);
}
void ScriptLoader::_AssertNewline() {
  if (scanner_->HasNext() && scanner_->Next().type() != Token::Type::TK_NEWLINE) {
    int line = scanner_->GetCurrentLine();
    _RaiseError(line, "A newline is required.\r\n");
  }
}
bool ScriptLoader::_SkipToNextValidLine() {
  Token *tok = &scanner_->GetToken();
  while (true) {
    if (tok->type() == Token::Type::TK_EOF || !scanner_->HasNext()) return false;

    if (tok->type() == Token::Type::TK_NEWLINE) {
      tok = &scanner_->Next();
      break;
    }
    tok = &scanner_->Next();
  }
  return tok->type() != Token::Type::TK_EOF;
}

void ScriptLoader::Parse() {
  try {
    scanner_->Next();
    _ParseIfElse();
    mapLine_->AddEntry(pathSource_, 1, ranges::count(src_, '\n') + 1);

    _ResetScanner(0);
    scanner_->Next();
    _ParseInclude();

    _ConvertToEncoding(Encoding::Type::UTF16LE);

  } catch (const Exception &e) {
    int line = scanner_->GetCurrentLine();
    _RaiseError(line, e.what());
  }

  for (size_t i = 0; i < charSize_; ++i)
    src_.push_back(0);
}

static inline void _CheckEnd(const Box<Scanner> &scanner) {
  if (!scanner->HasNext()) throw Exception("Unexpected EOF while parsing script.");
}
void ScriptLoader::_ParseInclude() {
  while (true) {
    bool bReread = false;
    Token *tok = &scanner_->GetToken();
    if (tok->type() == Token::Type::TK_SHARP) {
      size_t posBeforeDirective = scanner_->GetCurrentPointer() - charSize_;

      _CheckEnd(scanner_);
      tok = &scanner_->Next();
      if (tok->type() == Token::Type::TK_ID) {
        int directiveLine = scanner_->GetCurrentLine();
        String directiveType = tok->element();

        if (directiveType == "include") {
          _CheckEnd(scanner_);
          tok = &scanner_->Next();
          String wPath = tok->asString();

          size_t posAfterInclude = scanner_->GetCurrentPointer();
          if (scanner_->HasNext()) {
            _AssertNewline();

            _CheckEnd(scanner_);
            scanner_->Next();
          }

          // Transform a "../" or a "..\" at the start into a "./"
          if (wPath.starts_with("../") || wPath.starts_with("..\\")) wPath = "./" + wPath;

          // Expand the relative "./" into the full path
          if (wPath.find(".\\") != String::npos || wPath.find("./") != String::npos) {
            const String &linePath = mapLine_->GetPath(directiveLine);
            String tDir = PathProperty::GetFileDirectory(linePath);
            // String tDir = PathProperty::GetFileDirectory(pathSource);
            wPath = tDir.substr(PathProperty::GetModuleDirectory().size()) + wPath.substr(2);
          }
          wPath = PathProperty::GetModuleDirectory() + wPath;
          wPath = PathProperty::GetUnique(wPath);

          if (setIncludedPath_.find(wPath) != setIncludedPath_.end()) {
            // Logger::WriteTop(StringUtility::Format(
            //	"Scanner: File already included, skipping. (%s)", wPath.c_str()));
            src_.erase(src_.begin() + posBeforeDirective, src_.begin() + posAfterInclude);
            _ResetScanner(posBeforeDirective);
          } else {
            setIncludedPath_.insert(wPath);

            Vec<char> bufIncluding;
            {
              Rc<Stream> stream = danmakufu::FileManager::instance().getFileStream(wPath);
              if (!stream) {
                String error = std::format("Include file is not found. [{}]\r\n", wPath);
                _RaiseError(directiveLine, error);
              }

              size_t fileSize = stream->length();

              // Detect target encoding
              size_t targetBomSize = 0;
              Encoding::Type includeEncoding = Encoding::Type::UTF8;
              if (fileSize >= 2) {
                byte data[3]{};
                stream->read(data, 3);

                includeEncoding = Encoding::Detect((char *)data, fileSize);
                targetBomSize = Encoding::GetBomSize(includeEncoding);

                stream->position(0);
              }

              if (fileSize >= targetBomSize) {
                stream->position(targetBomSize);
                bufIncluding.resize(fileSize - targetBomSize); //- BOM size
                stream->read(reinterpret_cast<byte *>(bufIncluding.data()), bufIncluding.size());
              }

              if (bufIncluding.size() > 0U) {
                if (includeEncoding == Encoding::Type::UTF16LE || includeEncoding == Encoding::Type::UTF16BE) {
                  // Including UTF-16

                  // Convert the including file to UTF-8
                  if (encoding_ == Encoding::Type::UTF8 || encoding_ == Encoding::Type::UTF8BOM) {
                    if (includeEncoding == Encoding::Type::UTF16BE) {
                      for (auto wItr = bufIncluding.begin(); wItr != bufIncluding.end(); wItr += 2) {
                        std::swap(*wItr, *(wItr + 1));
                      }
                    }

                    Vec<char> mbres;
                    size_t countMbRes = ConvertWideBufferToUtf8((wchar_t *)bufIncluding.data(),
                                                                 bufIncluding.size() / 2U, mbres);
                    if (countMbRes == 0) {
                      String error =
                          std::format("Error reading include file. "
                                      "({} -> UTF-8) [{}]\r\n",
                                      Encoding::WStringRepresentation(includeEncoding), wPath);
                      _RaiseError(scanner_->GetCurrentLine(), error);
                    }

                    includeEncoding = encoding_;
                    bufIncluding = mbres;
                  }
                } else {
                  // Including UTF-8

                  // Convert the include file to UTF-16 if it's in UTF-8
                  if (encoding_ == Encoding::Type::UTF16LE || encoding_ == Encoding::Type::UTF16BE) {
                    size_t includeSize = bufIncluding.size();

                    Vec<char> wplacement;
                    size_t countWRes = ConvertUtf8BufferToWide(bufIncluding.data(), includeSize, wplacement);
                    if (countWRes == 0) {
                      String error =
                          std::format("Error reading include file. "
                                      "(UTF-8 -> {}) [{}]\r\n",
                                      Encoding::WStringRepresentation(encoding_), wPath);
                      _RaiseError(scanner_->GetCurrentLine(), error);
                    }

                    bufIncluding = wplacement;

                    // Swap bytes for UTF-16 BE
                    if (encoding_ == Encoding::Type::UTF16BE) {
                      for (auto wItr = bufIncluding.begin(); wItr != bufIncluding.end(); wItr += 2) {
                        std::swap(*wItr, *(wItr + 1));
                      }
                    }
                  }
                }
              }
            }

            {
              ScriptLoader includeLoader(script_, pathSource_, bufIncluding, mapLine_);
              includeLoader._ParseIfElse();

              Vec<char> &bufIncludingNew = includeLoader.GetResult();

              mapLine_->AddEntry(wPath, directiveLine, ranges::count(bufIncludingNew, '\n') + 1);
              {
                src_.erase(src_.begin() + posBeforeDirective, src_.begin() + posAfterInclude);
                src_.insert(src_.begin() + posBeforeDirective, bufIncludingNew.begin(), bufIncludingNew.end());

                _ResetScanner(posBeforeDirective);
              }
            }
          }

          _DumpRes();
          bReread = true;
        }
      }
    }
    if (bReread) {
      if (!scanner_->HasNext()) break;
      tok = &scanner_->Next();
      if (tok->type() == Token::Type::TK_EOF) break;
      continue;
    }
    if (!_SkipToNextValidLine()) break;
  }
}
void ScriptLoader::_ParseIfElse() {
  struct _DirectivePos {
    size_t posBefore;
    size_t posAfter;
  };

  while (true) {
    bool bReread = false;
    Token *tok = &scanner_->GetToken();
    if (tok->type() == Token::Type::TK_SHARP) {
      size_t posBeforeDirective = scanner_->GetCurrentPointer() - charSize_;

      _CheckEnd(scanner_);
      tok = &scanner_->Next();
      if (tok->type() == Token::Type::TK_ID) {
        int directiveLine = scanner_->GetCurrentLine();
        String directiveType = tok->element();

        if (directiveType == "ifdef" || directiveType == "ifndef") {
          // TODO: Unspaghettify this code

          bool bIfdef = directiveType.size() == 5;

          _CheckEnd(scanner_);
          String macroName = scanner_->Next().element();

          if (scanner_->HasNext()) {
            _AssertNewline();
            // scanner.Next();
          }

          _DirectivePos posMain = {posBeforeDirective, (size_t)scanner_->GetCurrentPointer()};
          // scanner_->SetCurrentPointer(posCurrent);

          bool bValidSkipFirst = false;
          {
            auto pMacroMap = &(script_->definedMacro_);

            auto itrFind = pMacroMap->find(macroName);
            bool bMacroDefined = pMacroMap->find(macroName) != pMacroMap->end();
            bValidSkipFirst = bMacroDefined ^ bIfdef;

            // true + true	-> false
            // true + false	-> true
            // false + true	-> true
            // false + false	-> false
          }

          bool bHasElse = false;
          _DirectivePos posElse;
          _DirectivePos posEndif;

          auto _ThrowErrorNoEndif = [&]() {
            String error = "The #endif for this directive is missing.";
            _RaiseError(scanner_->GetCurrentLine(), error);
          };

          if (!scanner_->HasNext()) _ThrowErrorNoEndif();
          _CheckEnd(scanner_);
          scanner_->Next();
          while (true) {
            size_t _posBefore = scanner_->GetCurrentPointer() - charSize_;
            Token &ntok = scanner_->GetToken();
            if (ntok.type() == Token::Type::TK_SHARP) {
              _CheckEnd(scanner_);

              size_t posCurrent = scanner_->GetCurrentPointer();
              String strNext = scanner_->Next().element();

              _AssertNewline();

              if (strNext == "else") {
                if (bHasElse) {
                  String error = "Duplicate #else directive.";
                  _RaiseError(scanner_->GetCurrentLine(), error);
                }
                bHasElse = true;
                posElse = {_posBefore, (size_t)scanner_->GetCurrentPointer()};
              } else if (strNext == "endif") {
                posEndif = {_posBefore, (size_t)scanner_->GetCurrentPointer()};
                break;
              }
            }
            if (!_SkipToNextValidLine()) _ThrowErrorNoEndif();
          }

          {
            Vec<char> survivedCode;
            if (!bValidSkipFirst) {
              size_t posEnd = bHasElse ? posElse.posBefore : posEndif.posBefore;
              survivedCode.insert(survivedCode.end(), src_.begin() + posMain.posAfter, src_.begin() + posEnd);
            } else if (bHasElse) {
              survivedCode.insert(survivedCode.end(), src_.begin() + posElse.posAfter,
                                  src_.begin() + posEndif.posBefore);
            }
            src_.erase(src_.begin() + posBeforeDirective, src_.begin() + posEndif.posAfter);
            src_.insert(src_.begin() + posBeforeDirective, survivedCode.begin(), survivedCode.end());

            _ResetScanner(posBeforeDirective);
          }

          _DumpRes();
          bReread = true;
        }
      }
    }
    if (bReread) {
      if (!scanner_->HasNext()) break;
      tok = &scanner_->Next();
      if (tok->type() == Token::Type::TK_EOF) break;
      continue;
    }
    if (!_SkipToNextValidLine()) break;
  }
}

void ScriptLoader::_ConvertToEncoding(Encoding::Type targetEncoding) {
  if (encoding_ == targetEncoding) return;

  size_t orgCharSize = Encoding::GetCharSize(encoding_);
  size_t newCharSize = Encoding::GetCharSize(targetEncoding);
  size_t orgBomSize = Encoding::GetBomSize(encoding_);
  size_t newBomSize = Encoding::GetBomSize(targetEncoding);

  Vec<char> newSource;
  if (newBomSize > 0) {
    newSource.resize(newBomSize);
    memcpy(newSource.data(), Encoding::GetBom(targetEncoding), newBomSize);
  }

  if (orgCharSize == 2 && newCharSize == 1) {
    // From UTF16(LE/BE) to UTF8(BOM)

    // Skip src BOM
    Vec<char> tmpWch(src_.begin() + orgBomSize, src_.end());
    if (encoding_ == Encoding::Type::UTF16BE) {
      // Src is UTF16BE, swap bytes
      for (auto wItr = tmpWch.begin(); wItr != tmpWch.end(); wItr += 2) {
        std::swap(*wItr, *(wItr + 1));
      }
    }

    Vec<char> placement;
    size_t countRes = ConvertWideBufferToUtf8((wchar_t *)tmpWch.data(), tmpWch.size() / sizeof(wchar_t), placement);
    if (countRes == 0) {
      String error = std::format("Error converting script encoding. "
                                  "({} -> {}) [{}]\r\n",
                                  Encoding::WStringRepresentation(encoding_),
                                  Encoding::WStringRepresentation(targetEncoding), pathSource_);
      _RaiseError(0, error);
    }

    newSource.insert(newSource.end(), placement.begin(), placement.end());
  } else if (orgCharSize == 1 && newCharSize == 2) {
    // From UTF8(BOM) to UTF16(LE/BE)

    // Skip src BOM
    Vec<char> tmpCh(src_.begin() + orgBomSize, src_.end());

    Vec<char> placement;
    size_t countRes = ConvertUtf8BufferToWide(tmpCh.data(), tmpCh.size(), placement);
    if (countRes == 0) {
      String error = std::format("Error converting script encoding. "
                                  "({} -> {}) [{}]\r\n",
                                  Encoding::WStringRepresentation(encoding_),
                                  Encoding::WStringRepresentation(targetEncoding), pathSource_);
      _RaiseError(0, error);
    }

    if (targetEncoding == Encoding::Type::UTF16BE) {
      // Dest is UTF16BE, swap bytes
      for (auto wItr = placement.begin(); wItr != placement.end(); wItr += 2) {
        std::swap(*wItr, *(wItr + 1));
      }
    }
    newSource.insert(newSource.end(), placement.begin(), placement.end());
  } else {
    // From UTF8(BOM) to UTF8(BOM) or UTF16(LE/BE) to UTF16(LE/BE)

    Vec<char> placement(src_.begin() + orgBomSize, src_.end());
    if ((encoding_ == Encoding::Type::UTF16LE && targetEncoding == Encoding::Type::UTF16BE) ||
        (encoding_ == Encoding::Type::UTF16BE && targetEncoding == Encoding::Type::UTF16LE)) {
      // Swap byte order
      for (auto wItr = placement.begin(); wItr != placement.end(); wItr += 2) {
        std::swap(*wItr, *(wItr + 1));
      }
    }

    newSource.insert(newSource.end(), placement.begin(), placement.end());
  }

  src_ = newSource;
  encoding_ = targetEncoding;
  charSize_ = newCharSize;
}

//****************************************************************************
// ScriptFileLineMap
//****************************************************************************
ScriptFileLineMap::ScriptFileLineMap() {}
ScriptFileLineMap::~ScriptFileLineMap() {}
void ScriptFileLineMap::AddEntry(const String &path, int lineAdd, int lineCount) {
  Entry entryNew;
  entryNew.path_ = path;
  entryNew.lineStartOriginal_ = 1;
  entryNew.lineEndOriginal_ = lineCount;
  entryNew.lineStart_ = lineAdd;
  entryNew.lineEnd_ = entryNew.lineStart_ + lineCount - 1;
  if (listEntry_.size() == 0) {
    listEntry_.push_back(entryNew);
    return;
  }

  Entry *pEntryDivide = nullptr;
  std::list<Entry>::iterator itrInsert;
  for (itrInsert = listEntry_.begin(); itrInsert != listEntry_.end(); itrInsert++) {
    pEntryDivide = (Entry *)&*itrInsert;
    if (lineAdd >= pEntryDivide->lineStart_ && lineAdd <= pEntryDivide->lineEnd_) break;
  }

  Entry &entryDivide = *pEntryDivide;
  if (entryDivide.lineStart_ == lineAdd) {
    entryDivide.lineStartOriginal_++;
    listEntry_.insert(itrInsert, entryNew);
  } else if (entryDivide.lineEnd_ == lineAdd) {
    entryDivide.lineEnd_--;
    entryDivide.lineEndOriginal_--;

    listEntry_.insert(itrInsert, entryNew);
    itrInsert++;
  } else {
    Entry entryNew2 = entryDivide;
    entryDivide.lineEnd_ = lineAdd - 1;
    entryDivide.lineEndOriginal_ = lineAdd - entryDivide.lineStart_;

    entryNew2.lineStartOriginal_ = entryDivide.lineEndOriginal_ + 2;
    entryNew2.lineStart_ = entryNew.lineEnd_ + 1;
    entryNew2.lineEnd_ += lineCount - 1;

    if (itrInsert != listEntry_.end()) itrInsert++;
    listEntry_.insert(itrInsert, entryNew);
    listEntry_.insert(itrInsert, entryNew2);
  }

  for (; itrInsert != listEntry_.end(); itrInsert++) {
    Entry &entry = *itrInsert;
    entry.lineStart_ += lineCount - 1;
    entry.lineEnd_ += lineCount - 1;
  }
}
ScriptFileLineMap::Entry *ScriptFileLineMap::GetEntry(int line) {
  Entry *res = nullptr;
  for (auto &entry : listEntry_) {
    res = &entry;
    if (line >= res->lineStart_ && line <= res->lineEnd_) break;
  }
  return res;
}
String &ScriptFileLineMap::GetPath(int line) {
  Entry *entry = GetEntry(line);
  return entry->path_;
}
