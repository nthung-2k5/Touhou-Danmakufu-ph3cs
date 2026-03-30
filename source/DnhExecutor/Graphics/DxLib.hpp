#pragma once

#include "../pch.h"

#include "../GcLib/directx/DxUtility.hpp"
#include "DxConstant.hpp"

#if defined(DNH_PROJ_EXECUTOR)
#include "HLSL.hpp"
#endif

#include "DirectGraphics.hpp"

#if defined(DNH_PROJ_EXECUTOR)
#include "DxCamera.hpp"
#include "SystemPanel.hpp"

#include "Shader.hpp"
#include "Texture.hpp"

#include "DxText.hpp"
#include "RenderObject.hpp"

// #include "ElfreinaMesh.hpp"
#include "MetasequoiaMesh.hpp"

#include "TransitionEffect.hpp"
// #include "DxWindow.hpp"
#include "DxObject.hpp"
#include "DxScript.hpp"
#include "ScriptManager.hpp"

#include "DirectSound.hpp"
#endif

#if defined(DNH_PROJ_EXECUTOR) || defined(DNH_PROJ_CONFIG)
#include "DirectInput.hpp"
#endif