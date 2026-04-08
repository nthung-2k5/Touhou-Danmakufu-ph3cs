#include "Camera.hpp"

#include "Graphics.hpp"

#include <glm/gtx/euler_angles.hpp>

using namespace danmakufu;
using namespace Magnum::Math::Literals;

//*******************************************************************
// WorldCamera
//*******************************************************************
WorldCamera::WorldCamera(Graphics &graphics) : mGraphics{graphics}, mCameraData{graphics.mCameraData} { reset(); }

void WorldCamera::reset() {
  mAzimuth = 15.0_degf;
  mElevation = 45.0_degf;

  mViewMatrixChanged = true;
  mProjectionMatrixChanged = true;
}

mat4 WorldCamera::lookAtMatrix() {
  vec3 upVector{0, -1, 0};
  {
    const mat4 matRot = glm::yawPitchRoll(*mYaw, *mPitch, *mRoll);
    upVector = {matRot * vec4{upVector, 1.0f}};
  }

  if (mCameraMode == Mode::LOOKAT) {
    return glm::lookAt(mFocusPosition, mLookAtPosition, upVector);
  }

  // Standard Spherical to Cartesian:
  mCameraPosition = mFocusPosition +
                    mRadius * vec3{cos(mElevation) * cos(mAzimuth), sin(mElevation), cos(mElevation) * sin(mAzimuth)};

  vec3 posTo = mFocusPosition;

  const mat4 matRot = glm::yawPitchRoll(*mYaw, *mPitch, 0.0f);

  const mat4 mat = glm::translate(mat4{1.f}, mCameraPosition) * matRot * glm::translate(mat4{1.f}, -mCameraPosition);
  posTo = vec3(mat * vec4(posTo, 1.0f));

  return glm::lookAt(mCameraPosition, posTo, upVector);
}

void WorldCamera::updateWorldViewMatrix() {
  mCameraData.viewMatrix = lookAtMatrix();
  mInverseViewMatrix = glm::inverse(mCameraData.viewMatrix);

  mTransposeViewMatrix = mat4(glm::transpose(mat3(mCameraData.viewMatrix)));
  mTransposeViewMatrix[3] = vec4(0, 0, 0, 1);

  mViewMatrixChanged = false;

  // updateViewProjectionMatrix();
}

void WorldCamera::updateProjectionMatrix() {
  static constexpr float FOV = glm::radians(45.f);

  const float aspect = mProjectionWidth / mProjectionHeight;
  mCameraData.projectionMatrix = glm::perspective(FOV, aspect, mNearClip, mFarClip);
  mInverseProjectionMatrix = glm::inverse(mCameraData.projectionMatrix);

  mProjectionMatrixChanged = false;

  // updateViewProjectionMatrix();
}

void WorldCamera::updateViewProjectionMatrix() {
  mCameraData.viewProjectionMatrix = mCameraData.projectionMatrix * mCameraData.viewMatrix;
}

vec2 WorldCamera::worldCoordinateToScreen(const vec3 pos) const {
  const ivec2 size = mGraphics.renderSize();
  const vec2 screenPos = glm::project(pos, mCameraData.viewMatrix, mCameraData.projectionMatrix, vec4{0, 0, size});
  return vec2{screenPos.x, static_cast<float>(size.y) - screenPos.y};
}

void WorldCamera::pushMatrixState() {
  mMatrixStateList.emplace_back(mCameraData.viewMatrix, mCameraData.projectionMatrix);
}

void WorldCamera::popMatrixState() {
  if (mMatrixStateList.empty()) return;

  std::tie(mCameraData.viewMatrix, mCameraData.projectionMatrix) = mMatrixStateList.back();
  mCameraData.viewProjectionMatrix = mCameraData.projectionMatrix * mCameraData.viewMatrix;
  mMatrixStateList.pop_back();
}

//*******************************************************************
// ScreenCamera
//*******************************************************************
void ScreenCamera::reset() {
  ivec2 size = mGraphics.renderSize();

  if (!mResetPosition) {
    mFocusPosition = static_cast<vec2>(size) / 2.f;
  } else {
    mFocusPosition = *mResetPosition;
  }
  mRatio = {1.f, 1.f};

  mClipRange = {{0, 0}, size};

  mRotation = 0.0_radf;
}

void ScreenCamera::resetAll() {
  mResetPosition = {};
  reset();
}

vec2 ScreenCamera::topLeft() const { return topLeft(mFocusPosition, mRatio, mClipRange); }

vec2 ScreenCamera::topLeft(const vec2 focus, const float ratio) const { return topLeft(focus, {ratio, ratio}); }

vec2 ScreenCamera::topLeft(const vec2 focus, const vec2 ratio) const {
  const irect clip{{0, 0}, mGraphics.renderSize()};
  return topLeft(focus, ratio, clip);
}

vec2 ScreenCamera::topLeft(const vec2 focus, const vec2 ratio, const irect clip) {
  return static_cast<vec2>(clip.center()) - (focus - static_cast<vec2>(clip.top_left())) * ratio;
}

void ScreenCamera::updateMatrix() {
  const vec2 pos = topLeft();

  mCameraMatrix = mat4{1.f};

  if (*mRotation != 0.0f) {
    const vec3 pivot{mFocusPosition - pos, 0};

    // To rotate around a specific point:
    // 1. Translate pivot to origin
    // 2. Rotate
    // 3. Translate pivot back
    mCameraMatrix = glm::translate(mat4{1.f}, pivot);
    mCameraMatrix = glm::rotate(mCameraMatrix, *mRotation, {0, 0, 1});
    mCameraMatrix = glm::translate(mCameraMatrix, -pivot);
  }

  mCameraMatrix = glm::scale(mCameraMatrix, {mRatio, 1});
  mCameraMatrix = glm::translate(mat4{1.f}, {pos, 0.0f}) * mCameraMatrix;
}