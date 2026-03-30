#pragma once

#include "Core/Math.hpp"
#include "DirectGraphics.hpp"

namespace danmakufu {
//*******************************************************************
// WorldCamera
//*******************************************************************
class WorldCamera {
public:
  enum class Mode : uint8_t { NORMAL, LOOKAT };

private:
  DirectGraphics& mGraphics;

  Vector3 mFocusPosition;
  Vector3 mCameraPosition;

  // Vector3 laPosEye_;
  Vector3 mLookAtPosition;

  float mRadius{500.f};
  Rad mAzimuth;
  Rad mElevation;

  Rad mYaw;
  Rad mPitch;
  Rad mRoll;

  float mProjectionWidth{384.f};
  float mProjectionHeight{448.f};
  float mNearClip{10.f};
  float mFarClip{2000.f};

  Matrix4 mViewMatrix;
  Matrix4 mProjectionMatrix;

  Matrix4 mViewProjectionMatrix;
  Matrix4 mInverseViewMatrix;
  Matrix4 mTransposeViewMatrix;
  Matrix4 mInverseProjectionMatrix;

  Matrix4 mIdentityMatrix;

  Mode mCameraMode{Mode::NORMAL};

  LinkedList<Matrix4> mMatrixStateList;

public:
  bool thisViewChanged_;
  bool thisProjectionChanged_;

  WorldCamera();
  virtual ~WorldCamera();

  void reset();

  Vector3 cameraPosition() const { return mCameraPosition; }

  PROPERTY(focusPosition, mFocusPosition)
  PROPERTY(focusX, mFocusPosition.x())
  PROPERTY(focusY, mFocusPosition.y())
  PROPERTY(focusZ, mFocusPosition.z())

  PROPERTY(radius, mRadius)

  PROPERTY(azimuth, mAzimuth)
  PROPERTY(elevation, mElevation)

  void SetCameraLookAtVector(const Vector3 vec) { mLookAtPosition = vec; }

  // void SetCameraEyeVector(Vector3 vec) { laPosEye_ = vec; }

  PROPERTY(yaw, mYaw)
  PROPERTY(pitch, mPitch)
  PROPERTY(roll, mRoll)

  void perspectiveWidth(const float w) { mProjectionWidth = w; }

  void perspectiveHeight(const float h) { mProjectionHeight = h; }

  void perspectiveClip(const float near, const float far) {
    mNearClip = std::max(near, 1.0f);
    mFarClip = std::max(far, 1.0f);
  }

  float nearClip() const { return mNearClip; }

  float farClip() const { return mFarClip; }

  PROPERTY(cameraMode, mCameraMode)

  Matrix4 getLookAtMatrix();
  void setWorldViewMatrix();
  void setProjectionMatrix();
  void updateViewProjectionMatrix();

  Vector2 worldCoordinateToScreen(Vector3 pos);

  const Matrix4 &GetViewMatrix() const { return mViewMatrix; }

  const Matrix4 &GetViewProjectionMatrix() const { return mViewProjectionMatrix; }

  const Matrix4 &GetViewInverseMatrix() const { return mInverseViewMatrix; }

  const Matrix4 &GetViewTransposedMatrix() const { return mTransposeViewMatrix; }

  const Matrix4 &GetProjectionMatrix() const { return mProjectionMatrix; }

  const Matrix4 &GetProjectionInverseMatrix() const { return mInverseProjectionMatrix; }

  const Matrix4 &GetIdentity() const { return mIdentityMatrix; }

  void pushMatrixState();
  void popMatrixState();
};

//*******************************************************************
// ScreenCamera
//*******************************************************************
class ScreenCamera {
  DirectGraphics& mGraphics;

  bool mEnabled{false};

  Vector2 mFocusPosition{400, 300};

  Vector2 mRatio{1.f, 1.f};
  Rad mRotation{0};

  Range2Di mClipRange;

  Option<Vector2> mResetPosition;

  Matrix4 mCameraMatrix;
  Matrix4 mIdentityMatrix;

public:
  PROPERTY(isEnabled, mEnabled)
  PROPERTY(focusPosition, mFocusPosition)

  void focusPosition(const float x, const float y) { mFocusPosition = {x, y}; }
  PROPERTY(focusX, mFocusPosition.x())
  PROPERTY(focusY, mFocusPosition.y())

  float ratio() const { return mRatio.min(); }

  void ratio(const float ratio) {
    mRatio.x() = ratio;
    mRatio.y() = ratio;
  }

  PROPERTY(ratioX, mRatio.x())
  PROPERTY(ratioY, mRatio.y())
  PROPERTY(rotation, mRotation)
  PROPERTY(clip, mClipRange)

  void resetFocus(const Vector2 &pos) { mResetPosition = pos; }

  void reset();
  void resetAll();

  inline Vector2 getTopLeftPosition() const;
  inline Vector2 getTopLeftPosition(Vector2 focus, float ratio);
  inline Vector2 getTopLeftPosition(Vector2 focus, Vector2 ratio);
  inline static Vector2 getTopLeftPosition(Vector2 focus, Vector2 ratio, Range2Di clip);

  void updateMatrix();

  const Matrix4 &matrix() const { return mEnabled ? mCameraMatrix : mIdentityMatrix; }
};
} // namespace danmakufu