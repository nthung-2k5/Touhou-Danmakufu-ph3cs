#pragma once

#include "danmakufu/graphics/Mesh.hpp"
#include "danmakufu/graphics/RenderObject.hpp"
#include "danmakufu/graphics/Shader.hpp"
#include "danmakufu/graphics/Texture.hpp"
#include "danmakufu/script/ScriptObject.hpp"

namespace danmakufu::script {
//****************************************************************************
// MeshObject
//	Owns one MeshPrimitive3D per material bucket of its assigned Mesh asset (graphics/Mesh.hpp,
//	Assimp-based). Each instance gets its own private copies of the bucket
//	geometry (SetMesh() copies vertex/index data out of the shared, cached Mesh asset) -
//	RenderObject instances carry per-instance transform/material state that would corrupt across
//	instances if the same buckets were enqueued by two different script objects sharing one
//	Mesh (the bug stage::ItemManager's SpriteList2D once had). No per-object
//	mRenderObject (stays null, like TextObject) - Render() enqueues every owned instance
//	directly instead of going through the generic single-object base-class path.
//
//	No skeletal/bone animation - anime_/time_/bCoordinate2D_ are kept as inert state purely so
//	the SetAnimation/SetCoordinate2D script functions keep compiling (see Mesh.hpp for why this
//	isn't a new regression). SetX/Y/Z/AngleX/Y/Z/ScaleX/Y/Z are all inherited unchanged from
//	DrawableObject - unlike the old D3D9 code, there's no cos/sin angle cache to maintain.
//****************************************************************************
class MeshObject : public DrawableObject {

  struct MeshInstance {
    Box<MeshPrimitive3D> renderMesh;
    Rc<Texture> texture;
  };

protected:
  Rc<Mesh> mesh_;
  Vec<MeshInstance> instances_;
  Rc<Program> shader_;

  int time_;
  String anime_;
  bool bCoordinate2D_;

public:
  MeshObject();

  virtual void Clone(ObjectBase *src);

  virtual void Render();
  virtual void SetRenderState();

  virtual void SetColor(int r, int g, int b);
  virtual void SetAlpha(int alpha);

  void SetMesh(Rc<Mesh> mesh);

  void SetCoordinate2D(const bool b) { bCoordinate2D_ = b; }

  Rc<Mesh> GetMesh() { return mesh_; }

  int GetAnimeFrame() { return time_; }

  String &GetAnimeName() { return anime_; }

  virtual Rc<Program> GetShader() { return shader_; }

  virtual void SetShader(Rc<Program> shader) { shader_ = shader; }

  // Overridden since this class owns several MeshPrimitive3D instances rather than a single
  // mRenderObject (which stays null here) - derives the matrix directly from this object's own
  // D3D9-shaped position_/angle_/scale_ fields instead.
  virtual Option<mat4> GetCurrentTransformMatrix() const {
    Transform t;
    t.position = vec3(position_.x, position_.y, position_.z);
    t.angle = vec3(angle_.x, angle_.y, angle_.z);
    t.scale = vec3(scale_.x, scale_.y, scale_.z);
    return t.toMatrix();
  }
};
} // namespace danmakufu::script
