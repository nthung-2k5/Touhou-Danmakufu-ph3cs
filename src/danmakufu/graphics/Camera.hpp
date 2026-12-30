#pragma once

#include "danmakufu/core/Macros.hpp"
#include "danmakufu/core/Math.hpp"
#include "danmakufu/graphics/Graphics.hpp"

namespace danmakufu {
class Graphics;

class WorldCamera {
  friend class Graphics;

public:
  enum class Mode : uint8_t { NORMAL, LOOKAT };

private:
  Graphics &mGraphics;

  vec3 mFocusPosition{};
  vec3 mCameraPosition{};

  // vec3 laPosEye_;
  vec3 mLookAtPosition{};

  float mRadius{500.f};
  Math::Rad mAzimuth;
  Math::Rad mElevation;

  Math::Rad mYaw;
  Math::Rad mPitch;
  Math::Rad mRoll;

  float mProjectionWidth{384.f};
  float mProjectionHeight{448.f};
  float mNearClip{10.f};
  float mFarClip{2000.f};

  CameraData &mCameraData;

  mat4 mInverseViewMatrix{1.f};
  mat4 mTransposeViewMatrix{1.f};
  mat4 mInverseProjectionMatrix{1.f};

  mat4 mIdentityMatrix{1.f};

  Mode mCameraMode{Mode::NORMAL};

  LinkedList<Pair<mat4>> mMatrixStateList;

  bool mViewMatrixChanged;
  bool mProjectionMatrixChanged;

public:
  explicit WorldCamera(Graphics &graphics);

  void reset();

  GETTER(isViewMatrixChanged, mViewMatrixChanged)
  GETTER(isProjectionMatrixChanged, mProjectionMatrixChanged)

  GETTER(cameraPosition, mCameraPosition)

  PROPERTY(focusPosition, mFocusPosition)
  PROPERTY(focusX, mFocusPosition.x)
  PROPERTY(focusY, mFocusPosition.y)
  PROPERTY(focusZ, mFocusPosition.z)

  PROPERTY(radius, mRadius)

  PROPERTY(azimuth, mAzimuth)
  PROPERTY(elevation, mElevation)

  GETTER(uniform, mCameraData)

  SETTER(lookAtVector, mLookAtPosition)

  // void SetCameraEyeVector(vec3 vec) { laPosEye_ = vec; }

  PROPERTY(yaw, mYaw)
  PROPERTY(pitch, mPitch)
  PROPERTY(roll, mRoll)

  SETTER(perspectiveWidth, mProjectionWidth)
  SETTER(perspectiveHeight, mProjectionHeight)

  void perspectiveClip(const float near, const float far) {
    mNearClip = std::max(near, 1.0f);
    mFarClip = std::max(far, 1.0f);
    mProjectionMatrixChanged = true;
  }

  // Where the camera is now: the focus in LOOKAT mode, otherwise on the sphere of `radius` round the focus.
  [[nodiscard]] vec3 eyePosition() const;

  GETTER(nearClip, mNearClip)
  GETTER(farClip, mFarClip)

  PROPERTY(cameraMode, mCameraMode)

  mat4 lookAtMatrix();
  void updateWorldViewMatrix();
  void updateProjectionMatrix();
  void updateViewProjectionMatrix();

  vec2 worldCoordinateToScreen(vec3 pos) const;

  const mat4 &viewMatrix() const { return mCameraData.viewMatrix; }

  const mat4 &viewProjectionMatrix() const { return mCameraData.viewProjectionMatrix; }

  const mat4 &viewInverseMatrix() const { return mInverseViewMatrix; }

  const mat4 &viewTransposedMatrix() const { return mTransposeViewMatrix; }

  const mat4 &projectionMatrix() const { return mCameraData.projectionMatrix; }

  const mat4 &projectionInverseMatrix() const { return mInverseProjectionMatrix; }

  const mat4 &getIdentity() const { return mIdentityMatrix; }

  void pushMatrixState();
  void popMatrixState();
};

class ScreenCamera {
  Graphics &mGraphics;

  bool mEnabled{false};

  vec2 mFocusPosition{400, 300};

  vec2 mRatio{1.f, 1.f};
  Math::Rad mRotation{0};

  irect mClipRange;

  Option<vec2> mResetPosition;

  mat4 mCameraMatrix{1.f};
  mat4 mIdentityMatrix{1.f};

public:
  explicit ScreenCamera(Graphics &graphics) : mGraphics{graphics} {}

  PROPERTY(isEnabled, mEnabled)
  PROPERTY(focusPosition, mFocusPosition)

  void focusPosition(const float x, const float y) { mFocusPosition = {x, y}; }
  PROPERTY(focusX, mFocusPosition.x)
  PROPERTY(focusY, mFocusPosition.y)

  float ratio() const { return std::min(mRatio.x, mRatio.y); }

  void ratio(const float ratio) {
    mRatio.x = ratio;
    mRatio.y = ratio;
  }

  PROPERTY(ratioX, mRatio.x)
  PROPERTY(ratioY, mRatio.y)
  PROPERTY(rotation, mRotation)
  PROPERTY(clip, mClipRange)

  void resetFocus(const vec2 pos) { mResetPosition = pos; }

  void reset();
  void resetAll();

  inline vec2 topLeft() const;
  inline vec2 topLeft(vec2 focus, float ratio) const;
  inline vec2 topLeft(vec2 focus, vec2 ratio) const;
  inline static vec2 topLeft(vec2 focus, vec2 ratio, irect clip);

  void updateMatrix();

  const mat4 &matrix() const { return mEnabled ? mCameraMatrix : mIdentityMatrix; }

  // The camera's own matrix whether or not it is "enabled" (what the stage's world pass applies; identity while nothing was changed)
  const mat4 &cameraMatrix() const { return mCameraMatrix; }
};
} // namespace danmakufu