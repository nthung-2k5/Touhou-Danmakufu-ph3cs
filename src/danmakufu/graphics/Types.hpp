#pragma once

#include "danmakufu/core/Math.hpp"

namespace danmakufu {
//*******************************************************************
// Shader
//*******************************************************************
// Placeholder for an ObjShader_Set*/Get* parameter binding for the managed scripts. Not consumed
// by the renderer itself - see
// Graphics/shaders/sprite2d.glsl's fixed binding contract for how the renderer talks to shaders.
enum class ShaderParameterType : uint8_t {
  Unknown,
  Int,
  IntArray,
  Float,
  FloatArray,
  Vector,
  Matrix,
  MatrixArray,
  Texture,
};

//*******************************************************************
// DxObject
//*******************************************************************
enum class TypeObject : uint8_t {
  Base,

  Primitive2D,
  Sprite2D,
  SpriteList2D,
  Primitive3D,
  Sprite3D,
  Trajectory3D,

  ParticleList2D,
  ParticleList3D,

  Shader,

  Mesh,
  Text,
  Sound,

  FileText,
  FileBinary,

  //------------------------------

  Player = 128,

  SpellManage,
  Spell,

  Enemy,
  EnemyBoss,
  EnemyBossScene,

  Shot,
  LooseLaser,
  StraightLaser,
  CurveLaser,
  ShotPattern,

  Item,

  Invalid = 0xff,
};
} // namespace danmakufu
