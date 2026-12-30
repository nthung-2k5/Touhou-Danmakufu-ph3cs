#include "danmakufu/graphics/Camera.hpp"

#include "danmakufu/graphics/Graphics.hpp"

#include <glm/gtc/type_ptr.hpp>
#include <glm/gtx/euler_angles.hpp>

using namespace danmakufu;
using namespace Math::Literals;

WorldCamera::WorldCamera(Graphics &graphics) : mGraphics{graphics}, mCameraData{graphics.mCameraData} { reset(); }

void WorldCamera::reset() {
  mAzimuth = 15.0_degf;
  mElevation = 45.0_degf;

  // What a stage's scripts may have changed besides the orbit: the turn of the camera, its mode and look-at point, the clip planes
  mYaw = Math::Rad{};
  mPitch = Math::Rad{};
  mRoll = Math::Rad{};
  mCameraMode = Mode::NORMAL;
  mLookAtPosition = vec3{0.f};
  mNearClip = 10.f;
  mFarClip = 2000.f;

  mViewMatrixChanged = true;
  mProjectionMatrixChanged = true;
}

vec3 WorldCamera::eyePosition() const {
  if (mCameraMode == Mode::LOOKAT) return mFocusPosition;
  return mFocusPosition + mRadius * vec3{cos(mElevation) * cos(mAzimuth), sin(mElevation), cos(mElevation) * sin(mAzimuth)};
}

mat4 WorldCamera::lookAtMatrix() {
  vec3 upVector{0, 1, 0};
  {
    const mat4 matRot = glm::yawPitchRoll(*mYaw, *mPitch, *mRoll);
    upVector = {matRot * vec4{upVector, 1.0f}};
  }

  if (mCameraMode == Mode::LOOKAT) {
    return glm::lookAt(mFocusPosition, mLookAtPosition, upVector);
  }

  // Standard Spherical to Cartesian:
  mCameraPosition = eyePosition();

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
  // Where the clip's top-left corner lands when the clip is scaled by `ratio` about its centre and the focus is brought to the middle
  const vec2 half = static_cast<vec2>(clip.size) / 2.f;
  const vec2 center = static_cast<vec2>(clip.top_left()) + half;
  return center - (focus - center) * ratio - half * ratio;
}

void ScreenCamera::updateMatrix() {
  const vec2 pos = topLeft();

  // The matrix ph3sx builds (its D3DX layout: a point is a row vector, so x' = x * m11 + y * m21 + m41): a turn about the focus, the
  // ratio on the diagonal, then the shift of the top-left corner. (Written element by element because the ratio scales only the
  // diagonal of the turn, which is not the same as scaling the turned picture.)
  float m11 = 1.f, m12 = 0.f, m21 = 0.f, m22 = 1.f, m41 = 0.f, m42 = 0.f;
  if (*mRotation != 0.0f) {
    const float c = std::cos(*mRotation);
    const float s = std::sin(*mRotation);
    const float x = mFocusPosition.x - pos.x;
    const float y = mFocusPosition.y - pos.y;

    m11 = c;
    m12 = -s;
    m21 = s;
    m22 = c;
    m41 = -(x * c) - (y * s) + x;
    m42 = x * s - y * c + y;
  }
  m11 *= mRatio.x;
  m22 *= mRatio.y;
  m41 += pos.x;
  m42 += pos.y;

  // glm is column-major with column vectors: the same numbers, transposed into place
  mCameraMatrix = mat4{1.f};
  mCameraMatrix[0][0] = m11;
  mCameraMatrix[0][1] = m12;
  mCameraMatrix[1][0] = m21;
  mCameraMatrix[1][1] = m22;
  mCameraMatrix[3][0] = m41;
  mCameraMatrix[3][1] = m42;
}